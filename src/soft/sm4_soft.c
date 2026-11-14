/*
 * sm4_soft.c -- portable SM4 (GB/T 32907-2016), 128-bit block, 32 rounds.
 *
 * The round function uses the standard 256-byte S-box.  It is a shared
 * read-only table, so a cache-timing attacker who can observe the cache lines
 * touched learns something about the data being encrypted.  That is recorded
 * here rather than glossed over: the constant-time SM4 path is the GFNI/NEON
 * one, and this file is the correctness fallback.  It contains no secret-
 * dependent branch and no secret-dependent memory index beyond the S-box.
 *
 * SCOPE OF M73: M73 requires the PORTABLE AES path to be table-free.  It does
 * not cover SM4 -- the decision text says "Portable AES table-freeness ...
 * bitsliced or composite-field, table-driven forbidden".  This S-box is
 * therefore permitted here, and the architecture owner has confirmed that
 * ruling (see .opencode/wave2/soft/CONTRACT_ISSUES.md section 6).  The
 * constant-time guarantee for SM4 is delivered by the GFNI and NEON backends,
 * not by this file.
 *
 * FUTURE WORK (Phase 5, deliberately NOT implemented here):
 *   If a constant-time portable SM4 ever becomes necessary, the replacement is
 *   a bitsliced round function -- the S-box computed as a boolean circuit over
 *   8 bit-sliced planes, so no memory is indexed by secret data at all.  That
 *   is a substantial rewrite with its own KAT and timing evidence, and it must
 *   not be attempted as a drive-by change to this file.  The switch below is a
 *   placeholder so the intent is recorded in the code, not only in a document.
 */
/*
 * AEAD_SM4_SOFT_BITSLICED (default OFF, placeholder):
 *   0  table-driven S-box, the current correctness fallback (NOT constant time)
 *   1  reserved for a bit-sliced constant-time round function; NOT implemented.
 * Compiling with -DAEAD_SM4_SOFT_BITSLICED=1 must fail loudly rather than
 * silently produce the table-driven path under a name that claims otherwise.
 */
#if defined(AEAD_SM4_SOFT_BITSLICED) && (AEAD_SM4_SOFT_BITSLICED != 0)
#  error "AEAD_SM4_SOFT_BITSLICED=1 is reserved for the Phase 5 bit-sliced SM4; this file is table-driven."
#endif

/*
 * Round keys are stored as 32 big-endian 32-bit words in the first
 * AEAD_SM4_RK_BYTES bytes of the AES round-key area.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

static const uint8_t aead_sm4_sbox[256] = {
    0xd6, 0x90, 0xe9, 0xfe, 0xcc, 0xe1, 0x3d, 0xb7, 0x16, 0xb6, 0x14, 0xc2,
    0x28, 0xfb, 0x2c, 0x05, 0x2b, 0x67, 0x9a, 0x76, 0x2a, 0xbe, 0x04, 0xc3,
    0xaa, 0x44, 0x13, 0x26, 0x49, 0x86, 0x06, 0x99, 0x9c, 0x42, 0x50, 0xf4,
    0x91, 0xef, 0x98, 0x7a, 0x33, 0x54, 0x0b, 0x43, 0xed, 0xcf, 0xac, 0x62,
    0xe4, 0xb3, 0x1c, 0xa9, 0xc9, 0x08, 0xe8, 0x95, 0x80, 0xdf, 0x94, 0xfa,
    0x75, 0x8f, 0x3f, 0xa6, 0x47, 0x07, 0xa7, 0xfc, 0xf3, 0x73, 0x17, 0xba,
    0x83, 0x59, 0x3c, 0x19, 0xe6, 0x85, 0x4f, 0xa8, 0x68, 0x6b, 0x81, 0xb2,
    0x71, 0x64, 0xda, 0x8b, 0xf8, 0xeb, 0x0f, 0x4b, 0x70, 0x56, 0x9d, 0x35,
    0x1e, 0x24, 0x0e, 0x5e, 0x63, 0x58, 0xd1, 0xa2, 0x25, 0x22, 0x7c, 0x3b,
    0x01, 0x21, 0x78, 0x87, 0xd4, 0x00, 0x46, 0x57, 0x9f, 0xd3, 0x27, 0x52,
    0x4c, 0x36, 0x02, 0xe7, 0xa0, 0xc4, 0xc8, 0x9e, 0xea, 0xbf, 0x8a, 0xd2,
    0x40, 0xc7, 0x38, 0xb5, 0xa3, 0xf7, 0xf2, 0xce, 0xf9, 0x61, 0x15, 0xa1,
    0xe0, 0xae, 0x5d, 0xa4, 0x9b, 0x34, 0x1a, 0x55, 0xad, 0x93, 0x32, 0x30,
    0xf5, 0x8c, 0xb1, 0xe3, 0x1d, 0xf6, 0xe2, 0x2e, 0x82, 0x66, 0xca, 0x60,
    0xc0, 0x29, 0x23, 0xab, 0x0d, 0x53, 0x4e, 0x6f, 0xd5, 0xdb, 0x37, 0x45,
    0xde, 0xfd, 0x8e, 0x2f, 0x03, 0xff, 0x6a, 0x72, 0x6d, 0x6c, 0x5b, 0x51,
    0x8d, 0x1b, 0xaf, 0x92, 0xbb, 0xdd, 0xbc, 0x7f, 0x11, 0xd9, 0x5c, 0x41,
    0x1f, 0x10, 0x5a, 0xd8, 0x0a, 0xc1, 0x31, 0x88, 0xa5, 0xcd, 0x7b, 0xbd,
    0x2d, 0x74, 0xd0, 0x12, 0xb8, 0xe5, 0xb4, 0xb0, 0x89, 0x69, 0x97, 0x4a,
    0x0c, 0x96, 0x77, 0x7e, 0x65, 0xb9, 0xf1, 0x09, 0xc5, 0x6e, 0xc6, 0x84,
    0x18, 0xf0, 0x7d, 0xec, 0x3a, 0xdc, 0x4d, 0x20, 0x79, 0xee, 0x5f, 0x3e,
    0xd7, 0xcb, 0x39, 0x48
};

static uint32_t aead_sm4_rotl(uint32_t x, unsigned n)
{
    return (x << n) | (x >> (32u - n));
}

/* tau: the S-box applied to each byte, most significant byte first. */
static uint32_t aead_sm4_tau(uint32_t x)
{
    return ((uint32_t)aead_sm4_sbox[(x >> 24) & 0xffu] << 24) |
           ((uint32_t)aead_sm4_sbox[(x >> 16) & 0xffu] << 16) |
           ((uint32_t)aead_sm4_sbox[(x >> 8) & 0xffu] << 8) |
           ((uint32_t)aead_sm4_sbox[x & 0xffu]);
}

/* L for the round function. */
static uint32_t aead_sm4_l(uint32_t x)
{
    return x ^ aead_sm4_rotl(x, 2u) ^ aead_sm4_rotl(x, 10u) ^
           aead_sm4_rotl(x, 18u) ^ aead_sm4_rotl(x, 24u);
}

/* L' for the key schedule. */
static uint32_t aead_sm4_l_key(uint32_t x)
{
    return x ^ aead_sm4_rotl(x, 13u) ^ aead_sm4_rotl(x, 23u);
}

/* CK[i] is defined by ck_{i,j} = (4i + j) * 7 mod 256, concatenated. */
static uint32_t aead_sm4_ck(unsigned i)
{
    uint32_t v = 0u;
    unsigned j;

    for (j = 0u; j < 4u; j++) {
        v = (v << 8) | (uint32_t)(((4u * i + j) * 7u) & 0xffu);
    }
    return v;
}

void aead_sm4_expand_key(uint8_t *rk, const uint8_t key[16])
{
    static const uint32_t fk[4] = {
        0xa3b1bac6u, 0x56aa3350u, 0x677d9197u, 0xb27022dcu
    };
    uint32_t k[4];
    unsigned i;

    for (i = 0u; i < 4u; i++) {
        k[i] = aead_load_be32(key + 4u * i) ^ fk[i];
    }
    for (i = 0u; i < 32u; i++) {
        uint32_t t = k[1] ^ k[2] ^ k[3] ^ aead_sm4_ck(i);
        uint32_t next = k[0] ^ aead_sm4_l_key(aead_sm4_tau(t));

        aead_store_be32(rk + 4u * i, next);
        k[0] = k[1];
        k[1] = k[2];
        k[2] = k[3];
        k[3] = next;
    }
    aead_secure_zero(k, sizeof(k));
}

/* ------------------------------------------------------------------ */
/* Block operations                                                    */
/* ------------------------------------------------------------------ */

static void aead_sm4_crypt(uint8_t out[16], const uint8_t in[16],
                           const uint32_t rk[32])
{
    uint32_t x[4];
    unsigned i;

    for (i = 0u; i < 4u; i++) {
        x[i] = aead_load_be32(in + 4u * i);
    }
    for (i = 0u; i < 32u; i++) {
        uint32_t t = x[1] ^ x[2] ^ x[3] ^ rk[i];
        uint32_t next = x[0] ^ aead_sm4_l(aead_sm4_tau(t));

        x[0] = x[1];
        x[1] = x[2];
        x[2] = x[3];
        x[3] = next;
    }
    /* The output is the last four words in reverse order. */
    aead_store_be32(out + 0u, x[3]);
    aead_store_be32(out + 4u, x[2]);
    aead_store_be32(out + 8u, x[1]);
    aead_store_be32(out + 12u, x[0]);
}

static void aead_sm4_load_rk(uint32_t rk[32], const uint8_t *src)
{
    unsigned i;

    for (i = 0u; i < 32u; i++) {
        rk[i] = aead_load_be32(src + 4u * i);
    }
}

void aead_sm4_encrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk)
{
    uint32_t w[32];

    aead_sm4_load_rk(w, rk);
    aead_sm4_crypt(out, in, w);
    aead_secure_zero(w, sizeof(w));
}

void aead_sm4_decrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk)
{
    uint32_t w[32];
    unsigned i;

    aead_sm4_load_rk(w, rk);
    /* Decryption is encryption with the round keys in reverse order. */
    for (i = 0u; i < 16u; i++) {
        uint32_t t = w[i];

        w[i] = w[31u - i];
        w[31u - i] = t;
    }
    aead_sm4_crypt(out, in, w);
    aead_secure_zero(w, sizeof(w));
}

void aead_sm4_ctr_soft(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk)
{
    uint8_t ks[16];
    uint32_t w[32];
    size_t off = 0u;

    aead_sm4_load_rk(w, rk);
    while (off < len) {
        size_t n = len - off;
        size_t i;

        if (n > 16u) {
            n = 16u;
        }
        aead_sm4_crypt(ks, ctr, w);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        aead_aes_inc_ctr(ctr);
        off += n;
    }
    aead_secure_zero(ks, sizeof(ks));
    aead_secure_zero(w, sizeof(w));
}
