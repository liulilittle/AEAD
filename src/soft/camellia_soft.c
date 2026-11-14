/*
 * camellia_soft.c -- portable Camellia (RFC 3713), 128-bit block.
 *
 * 128-bit key: 18 rounds, FL/FL^-1 layers after rounds 6 and 12.
 * 192/256-bit key: 24 rounds, FL/FL^-1 layers after rounds 6, 12 and 18.
 *
 * SCOPE / STATUS: Camellia is not widely deployed.  It exists in TLS as the
 * optional cipher suites of RFC 5932, extended by RFC 6367 with the 192/256-bit
 * key sizes and the GCM/CCM suites, and in a few legacy formats.  This file
 * exists so those suites and the known-answer tests can be served from this
 * library; nothing selects Camellia automatically and it is not a recommended
 * default.
 *
 * TABLE AND TIMING NOTE: the round function uses the RFC's 256-byte SBOX1.
 * SBOX2, SBOX3 and SBOX4 are derived from it exactly as RFC 3713 section 2.4.1
 * defines them -- SBOX2[x] = SBOX1[x] <<< 1, SBOX3[x] = SBOX1[x] <<< 7 and
 * SBOX4[x] = SBOX1[x <<< 1] -- rather than being stored as three more tables,
 * so there is a single read-only table to audit.  As with the portable SM4
 * path, a cache-timing attacker who can observe which cache lines are touched
 * learns something about the data.  That is recorded rather than glossed over:
 * this file is the correctness fallback.  It contains no secret-dependent
 * branch and no secret-dependent memory index beyond the S-box.
 *
 * Every constant below is transcribed from RFC 3713 (rfc-editor.org text):
 * the S-box from section 2.4.1, the six key-schedule constants Sigma1..Sigma6
 * from section 2.2, the subkey generation tables from section 2.2, and the data
 * path from section 2.3.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <aead/aead_camellia.h>

#if defined(AEAD_ARCH_X86_64)
#  include "../x86/aead_x86_internal.h"
#endif

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* S-boxes (RFC 3713 section 2.4.1)                                    */
/* ------------------------------------------------------------------ */

/*
 * SBOX1 is the affine transform of the multiplicative inverse in GF(2^8) with
 * the polynomial x^8 + x^6 + x^5 + x^3 + 1.  The table is the RFC's, verbatim.
 */
static const uint8_t aead_camellia_sbox1[256] = {
    0x70, 0x82, 0x2c, 0xec, 0xb3, 0x27, 0xc0, 0xe5, 0xe4, 0x85, 0x57, 0x35, 0xea, 0x0c, 0xae, 0x41,
    0x23, 0xef, 0x6b, 0x93, 0x45, 0x19, 0xa5, 0x21, 0xed, 0x0e, 0x4f, 0x4e, 0x1d, 0x65, 0x92, 0xbd,
    0x86, 0xb8, 0xaf, 0x8f, 0x7c, 0xeb, 0x1f, 0xce, 0x3e, 0x30, 0xdc, 0x5f, 0x5e, 0xc5, 0x0b, 0x1a,
    0xa6, 0xe1, 0x39, 0xca, 0xd5, 0x47, 0x5d, 0x3d, 0xd9, 0x01, 0x5a, 0xd6, 0x51, 0x56, 0x6c, 0x4d,
    0x8b, 0x0d, 0x9a, 0x66, 0xfb, 0xcc, 0xb0, 0x2d, 0x74, 0x12, 0x2b, 0x20, 0xf0, 0xb1, 0x84, 0x99,
    0xdf, 0x4c, 0xcb, 0xc2, 0x34, 0x7e, 0x76, 0x05, 0x6d, 0xb7, 0xa9, 0x31, 0xd1, 0x17, 0x04, 0xd7,
    0x14, 0x58, 0x3a, 0x61, 0xde, 0x1b, 0x11, 0x1c, 0x32, 0x0f, 0x9c, 0x16, 0x53, 0x18, 0xf2, 0x22,
    0xfe, 0x44, 0xcf, 0xb2, 0xc3, 0xb5, 0x7a, 0x91, 0x24, 0x08, 0xe8, 0xa8, 0x60, 0xfc, 0x69, 0x50,
    0xaa, 0xd0, 0xa0, 0x7d, 0xa1, 0x89, 0x62, 0x97, 0x54, 0x5b, 0x1e, 0x95, 0xe0, 0xff, 0x64, 0xd2,
    0x10, 0xc4, 0x00, 0x48, 0xa3, 0xf7, 0x75, 0xdb, 0x8a, 0x03, 0xe6, 0xda, 0x09, 0x3f, 0xdd, 0x94,
    0x87, 0x5c, 0x83, 0x02, 0xcd, 0x4a, 0x90, 0x33, 0x73, 0x67, 0xf6, 0xf3, 0x9d, 0x7f, 0xbf, 0xe2,
    0x52, 0x9b, 0xd8, 0x26, 0xc8, 0x37, 0xc6, 0x3b, 0x81, 0x96, 0x6f, 0x4b, 0x13, 0xbe, 0x63, 0x2e,
    0xe9, 0x79, 0xa7, 0x8c, 0x9f, 0x6e, 0xbc, 0x8e, 0x29, 0xf5, 0xf9, 0xb6, 0x2f, 0xfd, 0xb4, 0x59,
    0x78, 0x98, 0x06, 0x6a, 0xe7, 0x46, 0x71, 0xba, 0xd4, 0x25, 0xab, 0x42, 0x88, 0xa2, 0x8d, 0xfa,
    0x72, 0x07, 0xb9, 0x55, 0xf8, 0xee, 0xac, 0x0a, 0x36, 0x49, 0x2a, 0x68, 0x3c, 0x38, 0xf1, 0xa4,
    0x40, 0x28, 0xd3, 0x7b, 0xbb, 0xc9, 0x43, 0xc1, 0x15, 0xe3, 0xad, 0xf4, 0x77, 0xc7, 0x80, 0x9e
};

static uint8_t aead_camellia_rotl8(uint8_t v, unsigned n)
{
    return (uint8_t)((uint8_t)(v << n) | (uint8_t)(v >> (8u - n)));
}

/* SBOX2[x] = SBOX1[x] <<< 1 (RFC 3713 section 2.4.1). */
static uint8_t aead_camellia_sbox2(uint8_t x)
{
    return aead_camellia_rotl8(aead_camellia_sbox1[x], 1u);
}

/* SBOX3[x] = SBOX1[x] <<< 7 (RFC 3713 section 2.4.1). */
static uint8_t aead_camellia_sbox3(uint8_t x)
{
    return aead_camellia_rotl8(aead_camellia_sbox1[x], 7u);
}

/* SBOX4[x] = SBOX1[x <<< 1] (RFC 3713 section 2.4.1). */
static uint8_t aead_camellia_sbox4(uint8_t x)
{
    return aead_camellia_sbox1[aead_camellia_rotl8(x, 1u)];
}

/* ------------------------------------------------------------------ */
/* Primitives                                                          */
/* ------------------------------------------------------------------ */

static uint32_t aead_camellia_rotl32(uint32_t x, unsigned n)
{
    return (x << n) | (x >> (32u - n));
}

/* F-function, RFC 3713 section 2.4.1, transcribed statement by statement. */
static uint64_t aead_camellia_f(uint64_t in, uint64_t ke)
{
    uint64_t x = in ^ ke;
    uint8_t t1 = aead_camellia_sbox1[(uint8_t)(x >> 56)];
    uint8_t t2 = aead_camellia_sbox2((uint8_t)(x >> 48));
    uint8_t t3 = aead_camellia_sbox3((uint8_t)(x >> 40));
    uint8_t t4 = aead_camellia_sbox4((uint8_t)(x >> 32));
    uint8_t t5 = aead_camellia_sbox2((uint8_t)(x >> 24));
    uint8_t t6 = aead_camellia_sbox3((uint8_t)(x >> 16));
    uint8_t t7 = aead_camellia_sbox4((uint8_t)(x >> 8));
    uint8_t t8 = aead_camellia_sbox1[(uint8_t)x];
    uint8_t y1 = (uint8_t)(t1 ^ t3 ^ t4 ^ t6 ^ t7 ^ t8);
    uint8_t y2 = (uint8_t)(t1 ^ t2 ^ t4 ^ t5 ^ t7 ^ t8);
    uint8_t y3 = (uint8_t)(t1 ^ t2 ^ t3 ^ t5 ^ t6 ^ t8);
    uint8_t y4 = (uint8_t)(t2 ^ t3 ^ t4 ^ t5 ^ t6 ^ t7);
    uint8_t y5 = (uint8_t)(t1 ^ t2 ^ t6 ^ t7 ^ t8);
    uint8_t y6 = (uint8_t)(t2 ^ t3 ^ t5 ^ t7 ^ t8);
    uint8_t y7 = (uint8_t)(t3 ^ t4 ^ t5 ^ t6 ^ t8);
    uint8_t y8 = (uint8_t)(t1 ^ t4 ^ t5 ^ t6 ^ t7);

    return ((uint64_t)y1 << 56) | ((uint64_t)y2 << 48) |
           ((uint64_t)y3 << 40) | ((uint64_t)y4 << 32) |
           ((uint64_t)y5 << 24) | ((uint64_t)y6 << 16) |
           ((uint64_t)y7 << 8) | (uint64_t)y8;
}

/* FL-function, RFC 3713 section 2.4.2. */
static uint64_t aead_camellia_fl(uint64_t in, uint64_t ke)
{
    uint32_t x1 = (uint32_t)(in >> 32);
    uint32_t x2 = (uint32_t)in;
    uint32_t k1 = (uint32_t)(ke >> 32);
    uint32_t k2 = (uint32_t)ke;

    x2 ^= aead_camellia_rotl32(x1 & k1, 1u);
    x1 ^= (x2 | k2);
    return ((uint64_t)x1 << 32) | (uint64_t)x2;
}

/* FLINV-function, RFC 3713 section 2.4.2. */
static uint64_t aead_camellia_flinv(uint64_t in, uint64_t ke)
{
    uint32_t y1 = (uint32_t)(in >> 32);
    uint32_t y2 = (uint32_t)in;
    uint32_t k1 = (uint32_t)(ke >> 32);
    uint32_t k2 = (uint32_t)ke;

    y1 ^= (y2 | k2);
    y2 ^= aead_camellia_rotl32(y1 & k1, 1u);
    return ((uint64_t)y1 << 32) | (uint64_t)y2;
}

/* ------------------------------------------------------------------ */
/* Key schedule (RFC 3713 section 2.2)                                 */
/* ------------------------------------------------------------------ */

typedef struct aead_camellia_u128 {
    uint64_t hi;
    uint64_t lo;
} aead_camellia_u128;

/* 128-bit left rotation, RFC 3713's "<<<" on the 128-bit KL/KR/KA/KB. */
static aead_camellia_u128 aead_camellia_rotl128(aead_camellia_u128 v,
                                                unsigned n)
{
    aead_camellia_u128 r;

    n &= 127u;
    if (n == 0u) {
        r = v;
    } else if (n < 64u) {
        r.hi = (v.hi << n) | (v.lo >> (64u - n));
        r.lo = (v.lo << n) | (v.hi >> (64u - n));
    } else {
        unsigned m = n - 64u;

        if (m == 0u) {
            r.hi = v.lo;
            r.lo = v.hi;
        } else {
            r.hi = (v.lo << m) | (v.hi >> (64u - m));
            r.lo = (v.hi << m) | (v.lo >> (64u - m));
        }
    }
    return r;
}

/* Named 64-bit subkeys in RFC 3713 order.  Unused slots stay zero. */
typedef struct aead_camellia_subkeys {
    uint64_t kw[4];   /* kw1..kw4 */
    uint64_t k[24];   /* k1..k24  */
    uint64_t ke[6];   /* ke1..ke6 */
} aead_camellia_subkeys;

/*
 * Subkey generation for 128-bit keys: RFC 3713 section 2.2, the first table.
 * Note the deliberate asymmetry at k9/k10: only the high half of KA <<< 45 and
 * only the low half of KL <<< 60 are used.
 */
static void aead_camellia_keys_128(aead_camellia_subkeys *s,
                                   aead_camellia_u128 kl,
                                   aead_camellia_u128 ka)
{
    aead_camellia_u128 t;

    t = aead_camellia_rotl128(kl, 0u);
    s->kw[0] = t.hi; s->kw[1] = t.lo;
    t = aead_camellia_rotl128(ka, 0u);
    s->k[0] = t.hi; s->k[1] = t.lo;
    t = aead_camellia_rotl128(kl, 15u);
    s->k[2] = t.hi; s->k[3] = t.lo;
    t = aead_camellia_rotl128(ka, 15u);
    s->k[4] = t.hi; s->k[5] = t.lo;
    t = aead_camellia_rotl128(ka, 30u);
    s->ke[0] = t.hi; s->ke[1] = t.lo;
    t = aead_camellia_rotl128(kl, 45u);
    s->k[6] = t.hi; s->k[7] = t.lo;
    t = aead_camellia_rotl128(ka, 45u);
    s->k[8] = t.hi;
    t = aead_camellia_rotl128(kl, 60u);
    s->k[9] = t.lo;
    t = aead_camellia_rotl128(ka, 60u);
    s->k[10] = t.hi; s->k[11] = t.lo;
    t = aead_camellia_rotl128(kl, 77u);
    s->ke[2] = t.hi; s->ke[3] = t.lo;
    t = aead_camellia_rotl128(kl, 94u);
    s->k[12] = t.hi; s->k[13] = t.lo;
    t = aead_camellia_rotl128(ka, 94u);
    s->k[14] = t.hi; s->k[15] = t.lo;
    t = aead_camellia_rotl128(kl, 111u);
    s->k[16] = t.hi; s->k[17] = t.lo;
    t = aead_camellia_rotl128(ka, 111u);
    s->kw[2] = t.hi; s->kw[3] = t.lo;
}

/* Subkey generation for 192/256-bit keys: RFC 3713 section 2.2, second table. */
static void aead_camellia_keys_256(aead_camellia_subkeys *s,
                                   aead_camellia_u128 kl,
                                   aead_camellia_u128 kr,
                                   aead_camellia_u128 ka,
                                   aead_camellia_u128 kb)
{
    aead_camellia_u128 t;

    t = aead_camellia_rotl128(kl, 0u);
    s->kw[0] = t.hi; s->kw[1] = t.lo;
    t = aead_camellia_rotl128(kb, 0u);
    s->k[0] = t.hi; s->k[1] = t.lo;
    t = aead_camellia_rotl128(kr, 15u);
    s->k[2] = t.hi; s->k[3] = t.lo;
    t = aead_camellia_rotl128(ka, 15u);
    s->k[4] = t.hi; s->k[5] = t.lo;
    t = aead_camellia_rotl128(kr, 30u);
    s->ke[0] = t.hi; s->ke[1] = t.lo;
    t = aead_camellia_rotl128(kb, 30u);
    s->k[6] = t.hi; s->k[7] = t.lo;
    t = aead_camellia_rotl128(kl, 45u);
    s->k[8] = t.hi; s->k[9] = t.lo;
    t = aead_camellia_rotl128(ka, 45u);
    s->k[10] = t.hi; s->k[11] = t.lo;
    t = aead_camellia_rotl128(kl, 60u);
    s->ke[2] = t.hi; s->ke[3] = t.lo;
    t = aead_camellia_rotl128(kr, 60u);
    s->k[12] = t.hi; s->k[13] = t.lo;
    t = aead_camellia_rotl128(kb, 60u);
    s->k[14] = t.hi; s->k[15] = t.lo;
    t = aead_camellia_rotl128(kl, 77u);
    s->k[16] = t.hi; s->k[17] = t.lo;
    t = aead_camellia_rotl128(ka, 77u);
    s->ke[4] = t.hi; s->ke[5] = t.lo;
    t = aead_camellia_rotl128(kr, 94u);
    s->k[18] = t.hi; s->k[19] = t.lo;
    t = aead_camellia_rotl128(ka, 94u);
    s->k[20] = t.hi; s->k[21] = t.lo;
    t = aead_camellia_rotl128(kl, 111u);
    s->k[22] = t.hi; s->k[23] = t.lo;
    t = aead_camellia_rotl128(kb, 111u);
    s->kw[2] = t.hi; s->kw[3] = t.lo;
}

/*
 * Linear execution order used by aead_camellia_run():
 *
 *   [0] kw1  [1] kw2
 *   group g (0 <= g < G), base = 2 + 8g:
 *       base+0 .. base+5  round keys k(6g+1) .. k(6g+6)
 *       base+6, base+7    FL key, FLINV key  (only when g < G-1)
 *   [8G] kw3  [8G+1] kw4
 *
 * G = rounds / 6 (3 for a 128-bit key, 4 for 192/256-bit keys).
 */
static void aead_camellia_layout_enc(uint64_t *ks,
                                     const aead_camellia_subkeys *s,
                                     unsigned gcount)
{
    unsigned g;
    unsigned i;

    ks[0] = s->kw[0];
    ks[1] = s->kw[1];
    for (g = 0u; g < gcount; g++) {
        unsigned base = 2u + 8u * g;

        for (i = 0u; i < 6u; i++) {
            ks[base + i] = s->k[6u * g + i];
        }
        if (g + 1u < gcount) {
            ks[base + 6u] = s->ke[2u * g];
            ks[base + 7u] = s->ke[2u * g + 1u];
        }
    }
    ks[8u * gcount] = s->kw[2];
    ks[8u * gcount + 1u] = s->kw[3];
}

/*
 * Decryption schedule (RFC 3713 section 2.3.3).
 *
 * Reverse the group order, reverse the six round keys inside each group, swap
 * kw1<->kw3 and kw2<->kw4, and exchange the two keys of every FL layer
 * (ke1<->ke4, ke2<->ke3, ...).  aead_camellia_run() then drives the same loop
 * that encryption uses.
 *
 * One indexing subtlety, which a first attempt got wrong: a group in this
 * layout carries its FL layer *after* its six rounds, so the layer that
 * decryption group g must undo is the one that followed encryption group
 * (gcount-2-g), not (gcount-1-g).  Encryption's last group has no FL layer, so
 * reading from group (gcount-1-g) reads the zero padding instead.  That mistake
 * leaves every encryption KAT green and breaks every round trip; the round-trip
 * test is what caught it.
 */
static void aead_camellia_layout_dec(uint64_t *ks, const uint64_t *enc,
                                     unsigned gcount)
{
    unsigned g;
    unsigned i;

    ks[0] = enc[8u * gcount];
    ks[1] = enc[8u * gcount + 1u];
    for (g = 0u; g < gcount; g++) {
        unsigned src = gcount - 1u - g;
        unsigned base = 2u + 8u * g;

        for (i = 0u; i < 6u; i++) {
            ks[base + i] = enc[2u + 8u * src + (5u - i)];
        }
        if (g + 1u < gcount) {
            unsigned fl = 2u + 8u * (gcount - 2u - g);

            ks[base + 6u] = enc[fl + 7u];
            ks[base + 7u] = enc[fl + 6u];
        }
    }
    ks[8u * gcount] = enc[0];
    ks[8u * gcount + 1u] = enc[1];
}

/* ------------------------------------------------------------------ */
/* Key expansion (internal entry point)                                */
/* ------------------------------------------------------------------ */

void aead_camellia_expand_key(uint8_t *rk, const uint8_t *key, size_t key_len,
                              unsigned *rounds)
{
    /* Sigma1..Sigma6, RFC 3713 section 2.2, copied from the RFC text. */
    static const uint64_t sigma[6] = {
        0xA09E667F3BCC908Bull,
        0xB67AE8584CAA73B2ull,
        0xC6EF372FE94F82BEull,
        0x54FF53A5F1D36F1Cull,
        0x10E527FADE682D1Dull,
        0xB05688C2B3E6C1FDull
    };
    aead_camellia_u128 kl;
    aead_camellia_u128 kr;
    aead_camellia_u128 ka;
    aead_camellia_u128 kb;
    aead_camellia_subkeys s;
    uint64_t ks[34];
    uint64_t d1;
    uint64_t d2;
    unsigned gcount;
    unsigned i;
    unsigned nwords;

    if (rk == NULL || rounds == NULL) {
        return;
    }
    memset(&s, 0, sizeof(s));
    memset(ks, 0, sizeof(ks));

    if (key == NULL || (key_len != 16u && key_len != 24u && key_len != 32u)) {
        memset(rk, 0, AEAD_CAMELLIA_RK_BYTES);
        *rounds = 0u;
        return;
    }

    /* KL / KR, RFC 3713 section 2.2. */
    kl.hi = aead_load_be64(key);
    kl.lo = aead_load_be64(key + 8u);
    if (key_len == 16u) {
        kr.hi = 0u;
        kr.lo = 0u;
    } else if (key_len == 24u) {
        kr.hi = aead_load_be64(key + 16u);
        kr.lo = ~kr.hi;                    /* complement of the last 64 bits */
    } else {
        kr.hi = aead_load_be64(key + 16u);
        kr.lo = aead_load_be64(key + 24u);
    }

    /* KA, then KB, RFC 3713 section 2.2. */
    d1 = kl.hi ^ kr.hi;
    d2 = kl.lo ^ kr.lo;
    d2 ^= aead_camellia_f(d1, sigma[0]);
    d1 ^= aead_camellia_f(d2, sigma[1]);
    d1 ^= kl.hi;
    d2 ^= kl.lo;
    d2 ^= aead_camellia_f(d1, sigma[2]);
    d1 ^= aead_camellia_f(d2, sigma[3]);
    ka.hi = d1;
    ka.lo = d2;

    d1 = ka.hi ^ kr.hi;
    d2 = ka.lo ^ kr.lo;
    d2 ^= aead_camellia_f(d1, sigma[4]);
    d1 ^= aead_camellia_f(d2, sigma[5]);
    kb.hi = d1;
    kb.lo = d2;

    if (key_len == 16u) {
        aead_camellia_keys_128(&s, kl, ka);
        gcount = 3u;
        *rounds = 18u;
    } else {
        aead_camellia_keys_256(&s, kl, kr, ka, kb);
        gcount = 4u;
        *rounds = 24u;
    }

    aead_camellia_layout_enc(ks, &s, gcount);
    nwords = 8u * gcount + 2u;
    for (i = 0u; i < nwords; i++) {
        aead_store_be64(rk + 8u * i, ks[i]);
    }
    /* The tail beyond nwords stays zero so the context is deterministic. */
    if (nwords < 34u) {
        memset(rk + 8u * nwords, 0, (34u - nwords) * 8u);
    }

    aead_secure_zero(&s, sizeof(s));
    aead_secure_zero(ks, sizeof(ks));
    aead_secure_zero(&kl, sizeof(kl));
    aead_secure_zero(&kr, sizeof(kr));
    aead_secure_zero(&ka, sizeof(ka));
    aead_secure_zero(&kb, sizeof(kb));
    aead_secure_zero(&d1, sizeof(d1));
    aead_secure_zero(&d2, sizeof(d2));
}

/* ------------------------------------------------------------------ */
/* Data randomising part (RFC 3713 section 2.3)                        */
/* ------------------------------------------------------------------ */

/*
 * One loop serves both directions; only the key schedule differs (see
 * aead_camellia_layout_dec).
 *
 * Why the identical load/store is correct: RFC 3713 writes the ciphertext as
 * C = (D2 << 64) | D1, so d1 holds the encryption state's D2 and d2 holds
 * its D1.  That relabelling is exactly what the reversed round keys need: the
 * first decryption round must undo round n, i.e. it must XOR F(D1, k_n) into
 * D2, and the loop's first step does d2 ^= F(d1, ks[...]) with ks[...] = k_n.
 * After the last round and the reversed whitening, d1 holds the plaintext's
 * low half and d2 its high half, so the same store expression that produced C
 * from (D1, D2) produces M from them.
 *
 * FL is not its own inverse, so the relabelling matters there too: undoing an
 * FL layer means d1 = FL(d1, ke_even) and d2 = FLINV(d2, ke_odd), which is the
 * order layout_dec writes those two keys in.
 */
static void aead_camellia_run(uint8_t out[16], const uint8_t in[16],
                              const uint64_t *ks, unsigned gcount)
{
    uint64_t d1;
    uint64_t d2;
    unsigned g;
    unsigned i;

    d1 = aead_load_be64(in);
    d2 = aead_load_be64(in + 8u);

    d1 ^= ks[0];
    d2 ^= ks[1];
    for (g = 0u; g < gcount; g++) {
        unsigned base = 2u + 8u * g;

        for (i = 0u; i < 6u; i++) {
            if ((i & 1u) == 0u) {
                d2 ^= aead_camellia_f(d1, ks[base + i]);
            } else {
                d1 ^= aead_camellia_f(d2, ks[base + i]);
            }
        }
        if (g + 1u < gcount) {
            d1 = aead_camellia_fl(d1, ks[base + 6u]);
            d2 = aead_camellia_flinv(d2, ks[base + 7u]);
        }
    }
    d2 ^= ks[8u * gcount];
    d1 ^= ks[8u * gcount + 1u];

    aead_store_be64(out, d2);
    aead_store_be64(out + 8u, d1);
    aead_secure_zero(&d1, sizeof(d1));
    aead_secure_zero(&d2, sizeof(d2));
}

static void aead_camellia_load_rk(uint64_t *dst, const uint8_t *rk,
                                  unsigned nwords)
{
    unsigned i;

    for (i = 0u; i < nwords; i++) {
        dst[i] = aead_load_be64(rk + 8u * i);
    }
}

void aead_camellia_encrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                      const uint8_t *rk, unsigned rounds)
{
    uint64_t ks[34];
    unsigned gcount;

    if (rounds != 18u && rounds != 24u) {
        memset(out, 0, 16u);
        return;
    }
    gcount = rounds / 6u;
    aead_camellia_load_rk(ks, rk, 8u * gcount + 2u);
    aead_camellia_run(out, in, ks, gcount);
    aead_secure_zero(ks, sizeof(ks));
}

void aead_camellia_decrypt_block_soft(uint8_t out[16], const uint8_t in[16],
                                      const uint8_t *rk, unsigned rounds)
{
    uint64_t enc[34];
    uint64_t dec[34];
    unsigned gcount;

    if (rounds != 18u && rounds != 24u) {
        memset(out, 0, 16u);
        return;
    }
    gcount = rounds / 6u;
    aead_camellia_load_rk(enc, rk, 8u * gcount + 2u);
    aead_camellia_layout_dec(dec, enc, gcount);
    aead_camellia_run(out, in, dec, gcount);
    aead_secure_zero(enc, sizeof(enc));
    aead_secure_zero(dec, sizeof(dec));
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

static int aead_camellia_ctx_valid(const aead_camellia_key *ctx)
{
    if (ctx == NULL) {
        return 0;
    }
    if (ctx->key_len == 16u) {
        return ctx->rounds == 18u;
    }
    if (ctx->key_len == 24u || ctx->key_len == 32u) {
        return ctx->rounds == 24u;
    }
    return 0;
}

aead_status aead_camellia_init(aead_camellia_key *ctx, const uint8_t *key,
                               size_t key_len)
{
    unsigned rounds = 0u;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(ctx, 0, sizeof(*ctx));
    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key_len != AEAD_CAMELLIA_KEY_SIZE_128 &&
        key_len != AEAD_CAMELLIA_KEY_SIZE_192 &&
        key_len != AEAD_CAMELLIA_KEY_SIZE_256) {
        return AEAD_ERR_KEY_LEN;
    }
    aead_camellia_expand_key(ctx->rk, key, key_len, &rounds);
    ctx->rounds = (uint8_t)rounds;
    ctx->key_len = (uint8_t)key_len;
    return AEAD_OK;
}

void aead_camellia_clear(aead_camellia_key *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

static aead_status aead_camellia_one(const aead_camellia_key *ctx, int decrypt,
                                     const uint8_t *in, uint8_t *out)
{
    uint8_t tmp[16];

    if (ctx == NULL || in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_camellia_ctx_valid(ctx)) {
        return AEAD_ERR_STATE;
    }
    if (in != out && aead_ranges_overlap(in, 16u, out, 16u) != 0) {
        return AEAD_ERR_OVERLAP;
    }
    if (decrypt != 0) {
        aead_camellia_decrypt_block_soft(tmp, in, ctx->rk, (unsigned)ctx->rounds);
    } else {
        aead_camellia_encrypt_block_soft(tmp, in, ctx->rk, (unsigned)ctx->rounds);
    }
    memcpy(out, tmp, 16u);
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

aead_status aead_camellia_encrypt_block(const aead_camellia_key *ctx,
                                        const uint8_t *in, uint8_t *out)
{
    return aead_camellia_one(ctx, 0, in, out);
}

aead_status aead_camellia_decrypt_block(const aead_camellia_key *ctx,
                                        const uint8_t *in, uint8_t *out)
{
    return aead_camellia_one(ctx, 1, in, out);
}

static aead_status aead_camellia_many(const aead_camellia_key *ctx, int decrypt,
                                      const uint8_t *in, uint8_t *out,
                                      size_t nblocks)
{
    uint8_t tmp[16];
    size_t i;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_camellia_ctx_valid(ctx)) {
        return AEAD_ERR_STATE;
    }
    if (nblocks == 0u) {
        return AEAD_OK;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nblocks > ((size_t)-1) / 16u) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (in != out &&
        aead_ranges_overlap(in, nblocks * 16u, out, nblocks * 16u) != 0) {
        return AEAD_ERR_OVERLAP;
    }
#if defined(AEAD_ARCH_X86_64) || defined(AEAD_ARCH_ARM64)
    /*
     * Accelerated path: the latched backend's Camellia kernel, when the CPU can
     * run it and the call has at least one whole 16-block group.  The kernel
     * consumes only whole groups and returns how many it took, so the loop
     * below finishes the remainder with the portable kernel.  Camellia carries
     * its own key context rather than an aead_key, so there is no backend in
     * the header to latch, so the backend is resolved each call: a forced
     * backend wins (aead_cpu.h "forces every context created afterwards"),
     * otherwise the CPU's best table is used (the table is read-only after
     * init, so this is a load and an indirect call).
     *
     * Decryption needs the reversed schedule, which the portable layer derives
     * from the stored encryption schedule; that permutation is rebuilt here so
     * the kernel can run the identical round loop on it.
     */
    {
        aead_backend chosen = aead_backend_forced();
        const aead_backend_ops *ops;

        if (chosen == AEAD_BACKEND_AUTO) {
            chosen = aead_backend_best();
        }
        ops = aead_ops_for(chosen);
        if (nblocks >= 16u && ops->camellia_blocks != NULL) {
            const uint8_t *rk = ctx->rk;
            uint8_t dec_rk[AEAD_CAMELLIA_RK_BYTES];
            uint64_t enc[34];
            uint64_t dec[34];
            unsigned gcount;
            unsigned nwords;
            unsigned k;

            if (decrypt != 0) {
                gcount = (unsigned)ctx->rounds / 6u;
                nwords = 8u * gcount + 2u;
                aead_camellia_load_rk(enc, ctx->rk, nwords);
                aead_camellia_layout_dec(dec, enc, gcount);
                for (k = 0; k < nwords; k++) {
                    aead_store_be64(dec_rk + 8u * k, dec[k]);
                }
                rk = dec_rk;
            }
            {
                size_t done = ops->camellia_blocks(out, in, nblocks, rk,
                                                   (unsigned)ctx->rounds);
                in += 16u * done;
                out += 16u * done;
                nblocks -= done;
            }
            aead_secure_zero(enc, sizeof(enc));
            aead_secure_zero(dec, sizeof(dec));
            aead_secure_zero(dec_rk, sizeof(dec_rk));
        }
    }
#endif
    for (i = 0u; i < nblocks; i++) {
        const uint8_t *src = in + i * 16u;

        if (decrypt != 0) {
            aead_camellia_decrypt_block_soft(tmp, src, ctx->rk,
                                             (unsigned)ctx->rounds);
        } else {
            aead_camellia_encrypt_block_soft(tmp, src, ctx->rk,
                                             (unsigned)ctx->rounds);
        }
        memcpy(out + i * 16u, tmp, 16u);
    }
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

aead_status aead_camellia_encrypt_blocks(const aead_camellia_key *ctx,
                                         const uint8_t *in, uint8_t *out,
                                         size_t nblocks)
{
    return aead_camellia_many(ctx, 0, in, out, nblocks);
}

aead_status aead_camellia_decrypt_blocks(const aead_camellia_key *ctx,
                                         const uint8_t *in, uint8_t *out,
                                         size_t nblocks)
{
    return aead_camellia_many(ctx, 1, in, out, nblocks);
}

static aead_status aead_camellia_ecb(const aead_camellia_key *ctx, int decrypt,
                                     const uint8_t *in, size_t len,
                                     uint8_t *out, size_t out_cap)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if ((len % AEAD_CAMELLIA_BLOCK_SIZE) != 0u) {
        return AEAD_ERR_INCOMPLETE_BLOCK;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    return aead_camellia_many(ctx, decrypt, in, out,
                              len / AEAD_CAMELLIA_BLOCK_SIZE);
}

aead_status aead_camellia_ecb_encrypt(const aead_camellia_key *ctx,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap)
{
    return aead_camellia_ecb(ctx, 0, in, len, out, out_cap);
}

aead_status aead_camellia_ecb_decrypt(const aead_camellia_key *ctx,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap)
{
    return aead_camellia_ecb(ctx, 1, in, len, out, out_cap);
}
