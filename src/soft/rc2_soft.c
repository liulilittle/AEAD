/*
 * rc2_soft.c -- portable RC2 (RFC 2268), 64-bit block.
 *
 * The implementation follows RFC 2268 literally, including the wording of
 * sections 2 (key expansion), 3 (encryption) and 4 (decryption):
 *
 *   - the 128-byte L buffer is filled with the key, extended with
 *     L[i] = PITABLE[L[i-1] + L[i-T]] (mod 256), masked at L[128-T8] with
 *     TM = 255 mod 2^(8 + T1 - 8*T8), and then diffused backwards with
 *     L[i] = PITABLE[L[i+1] XOR L[i+T8]];
 *   - encryption is 5 mixing rounds, one mashing round, 6 mixing rounds,
 *     one mashing round and 5 mixing rounds (16 mixing rounds in total);
 *   - decryption is the exact inverse walk with j starting at 63.
 *
 * A note on the key schedule: some descriptions of RC2 circulating on the
 * web show a three-pass "shuffle" (j = j + L[i] + T[j]; swap L[i], L[j]).
 * That is not RFC 2268's key expansion, and implementing it produces the
 * wrong ciphertext.  The loops above are the RFC's, and they reproduce all
 * eight RFC 2268 section 5 vectors, including the 63-effective-bit one that
 * is the only published vector exercising the TM mask.
 *
 * SECURITY: RC2 is obsolete and only present for the TLS 1.0 export suites
 * and known-answer-test compliance.  The encryption path has a data-
 * dependent table index into the expanded key (the mashing rounds index
 * K[R[i-1] & 63]), so it is not constant-time against a cache observer.
 * That is recorded rather than glossed over; no secret-dependent branch is
 * taken.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <aead/aead_rc2.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

AEAD_STATIC_ASSERT(sizeof(aead_rc2_key) == AEAD_RC2_KEY_BYTES,
                   rc2_key_bytes);
AEAD_STATIC_ASSERT(AEAD_RC2_RK_WORDS == 64u, rc2_round_keys);

/* ------------------------------------------------------------------ */
/* PITABLE (RFC 2268 section 2), verbatim.                             */
/* ------------------------------------------------------------------ */
/*
 * A fixed permutation of 0..255 derived from the digits of pi.  This is the
 * only table in the file; both the forward key expansion and the backwards
 * diffusion step index it.
 */
static const uint8_t aead_rc2_pitable[256] = {
    0xd9, 0x78, 0xf9, 0xc4, 0x19, 0xdd, 0xb5, 0xed,
    0x28, 0xe9, 0xfd, 0x79, 0x4a, 0xa0, 0xd8, 0x9d,
    0xc6, 0x7e, 0x37, 0x83, 0x2b, 0x76, 0x53, 0x8e,
    0x62, 0x4c, 0x64, 0x88, 0x44, 0x8b, 0xfb, 0xa2,
    0x17, 0x9a, 0x59, 0xf5, 0x87, 0xb3, 0x4f, 0x13,
    0x61, 0x45, 0x6d, 0x8d, 0x09, 0x81, 0x7d, 0x32,
    0xbd, 0x8f, 0x40, 0xeb, 0x86, 0xb7, 0x7b, 0x0b,
    0xf0, 0x95, 0x21, 0x22, 0x5c, 0x6b, 0x4e, 0x82,
    0x54, 0xd6, 0x65, 0x93, 0xce, 0x60, 0xb2, 0x1c,
    0x73, 0x56, 0xc0, 0x14, 0xa7, 0x8c, 0xf1, 0xdc,
    0x12, 0x75, 0xca, 0x1f, 0x3b, 0xbe, 0xe4, 0xd1,
    0x42, 0x3d, 0xd4, 0x30, 0xa3, 0x3c, 0xb6, 0x26,
    0x6f, 0xbf, 0x0e, 0xda, 0x46, 0x69, 0x07, 0x57,
    0x27, 0xf2, 0x1d, 0x9b, 0xbc, 0x94, 0x43, 0x03,
    0xf8, 0x11, 0xc7, 0xf6, 0x90, 0xef, 0x3e, 0xe7,
    0x06, 0xc3, 0xd5, 0x2f, 0xc8, 0x66, 0x1e, 0xd7,
    0x08, 0xe8, 0xea, 0xde, 0x80, 0x52, 0xee, 0xf7,
    0x84, 0xaa, 0x72, 0xac, 0x35, 0x4d, 0x6a, 0x2a,
    0x96, 0x1a, 0xd2, 0x71, 0x5a, 0x15, 0x49, 0x74,
    0x4b, 0x9f, 0xd0, 0x5e, 0x04, 0x18, 0xa4, 0xec,
    0xc2, 0xe0, 0x41, 0x6e, 0x0f, 0x51, 0xcb, 0xcc,
    0x24, 0x91, 0xaf, 0x50, 0xa1, 0xf4, 0x70, 0x39,
    0x99, 0x7c, 0x3a, 0x85, 0x23, 0xb8, 0xb4, 0x7a,
    0xfc, 0x02, 0x36, 0x5b, 0x25, 0x55, 0x97, 0x31,
    0x2d, 0x5d, 0xfa, 0x98, 0xe3, 0x8a, 0x92, 0xae,
    0x05, 0xdf, 0x29, 0x10, 0x67, 0x6c, 0xba, 0xc9,
    0xd3, 0x00, 0xe6, 0xcf, 0xe1, 0x9e, 0xa8, 0x2c,
    0x63, 0x16, 0x01, 0x3f, 0x58, 0xe2, 0x89, 0xa9,
    0x0d, 0x38, 0x34, 0x1b, 0xab, 0x33, 0xff, 0xb0,
    0xbb, 0x48, 0x0c, 0x5f, 0xb9, 0xb1, 0xcd, 0x2e,
    0xc5, 0xf3, 0xdb, 0x47, 0xe5, 0xa5, 0x9c, 0x77,
    0x0a, 0xa6, 0x20, 0x68, 0xfe, 0x7f, 0xc1, 0xad
};

/* RFC 2268 section 3.1: s[0]=1, s[1]=2, s[2]=3, s[3]=5. */
static const unsigned aead_rc2_shifts[4] = { 1u, 2u, 3u, 5u };

static uint16_t aead_rc2_rotl16(uint16_t x, unsigned n)
{
    return (uint16_t)((uint16_t)(x << n) | (uint16_t)(x >> (16u - n)));
}

static uint16_t aead_rc2_rotr16(uint16_t x, unsigned n)
{
    return (uint16_t)((uint16_t)(x >> n) | (uint16_t)(x << (16u - n)));
}

static int aead_rc2_ctx_ok(const aead_rc2_key *ctx)
{
    return ctx->magic == AEAD_RC2_KEY_MAGIC &&
           (unsigned)ctx->key_len >= AEAD_RC2_MIN_KEY_SIZE &&
           (unsigned)ctx->key_len <= AEAD_RC2_MAX_KEY_SIZE &&
           (unsigned)ctx->effective_bits >= AEAD_RC2_MIN_EFFECTIVE_BITS &&
           (unsigned)ctx->effective_bits <= AEAD_RC2_MAX_EFFECTIVE_BITS;
}

/* ------------------------------------------------------------------ */
/* Key expansion (RFC 2268 section 2)                                  */
/* ------------------------------------------------------------------ */

static void aead_rc2_expand(aead_rc2_key *ctx, const uint8_t *key,
                            size_t key_len, unsigned effective_bits)
{
    uint8_t l[128];
    unsigned t8 = (effective_bits + 7u) / 8u;
    uint8_t tm = (uint8_t)(0xFFu >> (8u * t8 - effective_bits));
    size_t i;
    unsigned j;

    memset(l, 0, sizeof(l));
    memcpy(l, key, key_len);

    /* L[i] = PITABLE[L[i-1] + L[i-T]] for i = T..127 (mod 256 addition). */
    for (i = key_len; i < 128u; i++) {
        l[i] = aead_rc2_pitable[(uint8_t)(l[i - 1u] + l[i - key_len])];
    }

    /* Reduce the effective key to T1 bits; TM has its 8*T8-T1 low bits set. */
    l[128u - t8] = aead_rc2_pitable[(uint8_t)(l[128u - t8] & tm)];

    /* Backwards diffusion: L[i] = PITABLE[L[i+1] XOR L[i+T8]]. */
    for (i = 128u - t8; i-- > 0u; ) {
        l[i] = aead_rc2_pitable[(uint8_t)(l[i + 1u] ^ l[i + t8])];
    }

    /* K[i] = L[2i] | L[2i+1] << 8 (low byte first, RFC 2268 section 2). */
    for (j = 0u; j < AEAD_RC2_RK_WORDS; j++) {
        ctx->rk[j] = (uint16_t)((uint16_t)l[2u * j] |
                                (uint16_t)((uint16_t)l[2u * j + 1u] << 8));
    }
    aead_secure_zero(l, sizeof(l));
}

/* ------------------------------------------------------------------ */
/* Round primitives (RFC 2268 sections 3.1 / 3.3 / 4.1 / 4.3)          */
/* ------------------------------------------------------------------ */

/* Mix up R[i]: add K[j] and the composite of R[i-1], R[i-2], R[i-3]. */
static void aead_rc2_mix_up(uint16_t r[4], unsigned i, unsigned *j,
                            const uint16_t k[AEAD_RC2_RK_WORDS])
{
    unsigned i1 = (i + 3u) & 3u;
    unsigned i2 = (i + 2u) & 3u;
    unsigned i3 = (i + 1u) & 3u;
    uint16_t composite = (uint16_t)((uint16_t)(~r[i1]) & r[i3]);

    r[i] = (uint16_t)(r[i] + k[*j] + (uint16_t)(r[i1] & r[i2]) + composite);
    *j += 1u;
    r[i] = aead_rc2_rotl16(r[i], aead_rc2_shifts[i]);
}

/* Mash R[i]: add K[R[i-1] & 63]. */
static void aead_rc2_mash(uint16_t r[4], unsigned i,
                          const uint16_t k[AEAD_RC2_RK_WORDS])
{
    r[i] = (uint16_t)(r[i] + k[(unsigned)(r[(i + 3u) & 3u] & 63u)]);
}

/* R-Mix up R[i]: undo a mix, consuming key words backwards from j. */
static void aead_rc2_rmix_up(uint16_t r[4], unsigned i, unsigned *j,
                             const uint16_t k[AEAD_RC2_RK_WORDS])
{
    unsigned i1 = (i + 3u) & 3u;
    unsigned i2 = (i + 2u) & 3u;
    unsigned i3 = (i + 1u) & 3u;

    r[i] = aead_rc2_rotr16(r[i], aead_rc2_shifts[i]);
    r[i] = (uint16_t)(r[i] - k[*j] - (uint16_t)(r[i1] & r[i2]) -
                      (uint16_t)((uint16_t)(~r[i1]) & r[i3]));
    *j -= 1u;
}

/* R-Mash R[i]: subtract K[R[i-1] & 63]. */
static void aead_rc2_rmash(uint16_t r[4], unsigned i,
                           const uint16_t k[AEAD_RC2_RK_WORDS])
{
    r[i] = (uint16_t)(r[i] - k[(unsigned)(r[(i + 3u) & 3u] & 63u)]);
}

/* ------------------------------------------------------------------ */
/* Block encryption / decryption (RFC 2268 sections 3.5 / 4.5)         */
/* ------------------------------------------------------------------ */

static void aead_rc2_crypt(const aead_rc2_key *ctx, int decrypt,
                           const uint8_t in[AEAD_RC2_BLOCK_SIZE],
                           uint8_t out[AEAD_RC2_BLOCK_SIZE])
{
    uint16_t r[4];
    unsigned j;
    unsigned round;
    unsigned i;

    for (i = 0u; i < 4u; i++) {
        r[i] = (uint16_t)((uint16_t)in[2u * i] |
                          (uint16_t)((uint16_t)in[2u * i + 1u] << 8));
    }

    if (decrypt == 0) {
        j = 0u;
        for (round = 0u; round < 5u; round++) {
            for (i = 0u; i < 4u; i++) {
                aead_rc2_mix_up(r, i, &j, ctx->rk);
            }
        }
        for (i = 0u; i < 4u; i++) {
            aead_rc2_mash(r, i, ctx->rk);
        }
        for (round = 0u; round < 6u; round++) {
            for (i = 0u; i < 4u; i++) {
                aead_rc2_mix_up(r, i, &j, ctx->rk);
            }
        }
        for (i = 0u; i < 4u; i++) {
            aead_rc2_mash(r, i, ctx->rk);
        }
        for (round = 0u; round < 5u; round++) {
            for (i = 0u; i < 4u; i++) {
                aead_rc2_mix_up(r, i, &j, ctx->rk);
            }
        }
    } else {
        j = 63u;
        for (round = 0u; round < 5u; round++) {
            for (i = 4u; i-- > 0u; ) {
                aead_rc2_rmix_up(r, i, &j, ctx->rk);
            }
        }
        for (i = 4u; i-- > 0u; ) {
            aead_rc2_rmash(r, i, ctx->rk);
        }
        for (round = 0u; round < 6u; round++) {
            for (i = 4u; i-- > 0u; ) {
                aead_rc2_rmix_up(r, i, &j, ctx->rk);
            }
        }
        for (i = 4u; i-- > 0u; ) {
            aead_rc2_rmash(r, i, ctx->rk);
        }
        for (round = 0u; round < 5u; round++) {
            for (i = 4u; i-- > 0u; ) {
                aead_rc2_rmix_up(r, i, &j, ctx->rk);
            }
        }
    }

    for (i = 0u; i < 4u; i++) {
        out[2u * i] = (uint8_t)(r[i] & 0xFFu);
        out[2u * i + 1u] = (uint8_t)(r[i] >> 8);
    }
    aead_secure_zero(r, sizeof(r));
}

/* ------------------------------------------------------------------ */
/* Public entry points                                                 */
/* ------------------------------------------------------------------ */

aead_status aead_rc2_init(aead_rc2_key *ctx, const uint8_t *key,
                          size_t key_len, unsigned effective_bits)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(ctx, 0, sizeof(*ctx));
    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key_len < (size_t)AEAD_RC2_MIN_KEY_SIZE ||
        key_len > (size_t)AEAD_RC2_MAX_KEY_SIZE ||
        effective_bits < AEAD_RC2_MIN_EFFECTIVE_BITS ||
        effective_bits > AEAD_RC2_MAX_EFFECTIVE_BITS) {
        return AEAD_ERR_KEY_LEN;
    }

    aead_rc2_expand(ctx, key, key_len, effective_bits);
    ctx->effective_bits = (uint16_t)effective_bits;
    ctx->key_len = (uint8_t)key_len;
    ctx->reserved = 0u;
    ctx->magic = AEAD_RC2_KEY_MAGIC;
    return AEAD_OK;
}

void aead_rc2_clear(aead_rc2_key *ctx)
{
    if (ctx != NULL) {
        aead_secure_zero(ctx, sizeof(*ctx));
    }
}

static aead_status aead_rc2_block_check(const aead_rc2_key *ctx,
                                        const uint8_t *in, const uint8_t *out)
{
    if (ctx == NULL || in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_rc2_ctx_ok(ctx)) {
        return AEAD_ERR_STATE;
    }
    if (in != out && aead_ranges_overlap(in, AEAD_RC2_BLOCK_SIZE, out,
                                        AEAD_RC2_BLOCK_SIZE) != 0) {
        return AEAD_ERR_OVERLAP;
    }
    return AEAD_OK;
}

static aead_status aead_rc2_one(const aead_rc2_key *ctx, int decrypt,
                                const uint8_t *in, uint8_t *out)
{
    uint8_t tmp[AEAD_RC2_BLOCK_SIZE];
    aead_status st;

    st = aead_rc2_block_check(ctx, in, out);
    if (st != AEAD_OK) {
        return st;
    }
    aead_rc2_crypt(ctx, decrypt, in, tmp);
    memcpy(out, tmp, sizeof(tmp));
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

aead_status aead_rc2_encrypt_block(const aead_rc2_key *ctx, const uint8_t *in,
                                   uint8_t *out)
{
    return aead_rc2_one(ctx, 0, in, out);
}

aead_status aead_rc2_decrypt_block(const aead_rc2_key *ctx, const uint8_t *in,
                                   uint8_t *out)
{
    return aead_rc2_one(ctx, 1, in, out);
}

static aead_status aead_rc2_many(const aead_rc2_key *ctx, int decrypt,
                                 const uint8_t *in, uint8_t *out,
                                 size_t nblocks)
{
    size_t i;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_rc2_ctx_ok(ctx)) {
        return AEAD_ERR_STATE;
    }
    if (nblocks == 0u) {
        return AEAD_OK;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nblocks > ((size_t)-1) / (size_t)AEAD_RC2_BLOCK_SIZE) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (in != out && aead_ranges_overlap(in,
                                        nblocks * (size_t)AEAD_RC2_BLOCK_SIZE,
                                        out,
                                        nblocks * (size_t)AEAD_RC2_BLOCK_SIZE)
                            != 0) {
        return AEAD_ERR_OVERLAP;
    }
    for (i = 0u; i < nblocks; i++) {
        uint8_t tmp[AEAD_RC2_BLOCK_SIZE];
        size_t off = i * (size_t)AEAD_RC2_BLOCK_SIZE;

        aead_rc2_crypt(ctx, decrypt, in + off, tmp);
        memcpy(out + off, tmp, sizeof(tmp));
        aead_secure_zero(tmp, sizeof(tmp));
    }
    return AEAD_OK;
}

aead_status aead_rc2_encrypt_blocks(const aead_rc2_key *ctx, const uint8_t *in,
                                    uint8_t *out, size_t nblocks)
{
    return aead_rc2_many(ctx, 0, in, out, nblocks);
}

aead_status aead_rc2_decrypt_blocks(const aead_rc2_key *ctx, const uint8_t *in,
                                    uint8_t *out, size_t nblocks)
{
    return aead_rc2_many(ctx, 1, in, out, nblocks);
}

static aead_status aead_rc2_ecb(const aead_rc2_key *ctx, int decrypt,
                                const uint8_t *in, size_t len, uint8_t *out,
                                size_t out_cap)
{
    if (len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if ((len % (size_t)AEAD_RC2_BLOCK_SIZE) != 0u) {
        return AEAD_ERR_INCOMPLETE_BLOCK;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    return aead_rc2_many(ctx, decrypt, in, out,
                         len / (size_t)AEAD_RC2_BLOCK_SIZE);
}

aead_status aead_rc2_ecb_encrypt(const aead_rc2_key *ctx, const uint8_t *in,
                                 size_t len, uint8_t *out, size_t out_cap)
{
    return aead_rc2_ecb(ctx, 0, in, len, out, out_cap);
}

aead_status aead_rc2_ecb_decrypt(const aead_rc2_key *ctx, const uint8_t *in,
                                 size_t len, uint8_t *out, size_t out_cap)
{
    return aead_rc2_ecb(ctx, 1, in, len, out, out_cap);
}
