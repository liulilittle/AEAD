/*
 * seed_soft.c -- portable SEED (RFC 4269, KISA TTAS.KO-12.0004).
 *
 * 128-bit block, 128-bit key, 16-round Feistel.  SEED is the national block
 * cipher of the Republic of Korea; RFC 4162 defines the TLS cipher suites
 * built on it (SEED-SHA and the ECDHE variants), and RFC 4269 is the
 * specification this file follows.
 *
 * STRUCTURE (RFC 4269 sections 2.1 - 2.3)
 *
 *   F(Ki, R) splits R into R0 (most significant 32 bits) and R1:
 *     a = R0 ^ Ki0,  b = R1 ^ Ki1,  d = G(a ^ b)
 *     e = G(a + d),  R1' = G(d + e), R0' = e + R1'
 *
 *   G maps four bytes X3||X2||X1||X0 to Z3||Z2||Z1||Z0 with two 8x8 S-boxes
 *   and the byte masks m0 = 0xFC, m1 = 0xF3, m2 = 0xCF, m3 = 0x3F:
 *     Z0 = (S0(X0)&m0) ^ (S1(X1)&m1) ^ (S0(X2)&m2) ^ (S1(X3)&m3)
 *     Z1 = (S0(X0)&m1) ^ (S1(X1)&m2) ^ (S0(X2)&m3) ^ (S1(X3)&m0)
 *     Z2 = (S0(X0)&m2) ^ (S1(X1)&m3) ^ (S0(X2)&m0) ^ (S1(X3)&m1)
 *     Z3 = (S0(X0)&m3) ^ (S1(X1)&m0) ^ (S0(X2)&m1) ^ (S1(X3)&m2)
 *
 * NOTE ON THE CONSTANTS: those four masks are the ones printed in RFC 4269
 * section 2.2.  The pairs 0x01010101 / 0x01020408 that circulate in some
 * secondary descriptions of SEED are not part of RFC 4269 and do not produce
 * the Appendix B vectors; the values above do (checked against all four
 * vectors and against the full B.1 round-key table).
 *
 * RFC 4269 Appendix A.2 also defines four extended tables SS0..SS3, with
 * Z = SS0(X0) ^ SS1(X1) ^ SS2(X2) ^ SS3(X3).  They are an optimisation, not
 * a different function: they are four 32-bit tables built from the same two
 * S-boxes, and they come in two rotation pairs,
 *     SS2(x) = ROR32(SS0(x), 16)   and   SS3(x) = ROR32(SS1(x), 16).
 * This file therefore stores only the two 256-byte S-boxes and computes G
 * from the masks; aead_seed_g_ssbox_soft() implements the SS-box form as an
 * independent expression of the same function so the unit test can prove the
 * two agree.  Because G is XOR-separable into a low-half term and a
 * high-half term, the test's two exhaustive 2^16 sweeps (low half, then high
 * half) plus one all-bytes-non-zero probe cover the whole 32-bit domain.
 *
 * TABLE LOOKUPS AND TIMING: the S-boxes are indexed by secret data, so this
 * portable path is not constant time against a cache-timing attacker, exactly
 * as the portable SM4 and AES paths are not.  It contains no secret-dependent
 * branch.  A constant-time SEED would need a bitsliced or vector-permute
 * round function and its own timing evidence; that is out of scope here.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#if defined(AEAD_ARCH_X86_64)
#  include "../x86/aead_x86_internal.h"
#endif

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Magic for aead_seed_key.magic: "SEED" in ASCII, chosen so a zeroed or
 * uninitialised context never matches. */
#define AEAD_SEED_KEY_MAGIC 0x53454544u

/* ------------------------------------------------------------------ */
/* S-boxes (RFC 4269 Appendix A.1)                                     */
/* ------------------------------------------------------------------ */

static const uint8_t aead_seed_s0[256] = {
    0xa9, 0x85, 0xd6, 0xd3, 0x54, 0x1d, 0xac, 0x25, 0x5d, 0x43, 0x18, 0x1e,
    0x51, 0xfc, 0xca, 0x63, 0x28, 0x44, 0x20, 0x9d, 0xe0, 0xe2, 0xc8, 0x17,
    0xa5, 0x8f, 0x03, 0x7b, 0xbb, 0x13, 0xd2, 0xee, 0x70, 0x8c, 0x3f, 0xa8,
    0x32, 0xdd, 0xf6, 0x74, 0xec, 0x95, 0x0b, 0x57, 0x5c, 0x5b, 0xbd, 0x01,
    0x24, 0x1c, 0x73, 0x98, 0x10, 0xcc, 0xf2, 0xd9, 0x2c, 0xe7, 0x72, 0x83,
    0x9b, 0xd1, 0x86, 0xc9, 0x60, 0x50, 0xa3, 0xeb, 0x0d, 0xb6, 0x9e, 0x4f,
    0xb7, 0x5a, 0xc6, 0x78, 0xa6, 0x12, 0xaf, 0xd5, 0x61, 0xc3, 0xb4, 0x41,
    0x52, 0x7d, 0x8d, 0x08, 0x1f, 0x99, 0x00, 0x19, 0x04, 0x53, 0xf7, 0xe1,
    0xfd, 0x76, 0x2f, 0x27, 0xb0, 0x8b, 0x0e, 0xab, 0xa2, 0x6e, 0x93, 0x4d,
    0x69, 0x7c, 0x09, 0x0a, 0xbf, 0xef, 0xf3, 0xc5, 0x87, 0x14, 0xfe, 0x64,
    0xde, 0x2e, 0x4b, 0x1a, 0x06, 0x21, 0x6b, 0x66, 0x02, 0xf5, 0x92, 0x8a,
    0x0c, 0xb3, 0x7e, 0xd0, 0x7a, 0x47, 0x96, 0xe5, 0x26, 0x80, 0xad, 0xdf,
    0xa1, 0x30, 0x37, 0xae, 0x36, 0x15, 0x22, 0x38, 0xf4, 0xa7, 0x45, 0x4c,
    0x81, 0xe9, 0x84, 0x97, 0x35, 0xcb, 0xce, 0x3c, 0x71, 0x11, 0xc7, 0x89,
    0x75, 0xfb, 0xda, 0xf8, 0x94, 0x59, 0x82, 0xc4, 0xff, 0x49, 0x39, 0x67,
    0xc0, 0xcf, 0xd7, 0xb8, 0x0f, 0x8e, 0x42, 0x23, 0x91, 0x6c, 0xdb, 0xa4,
    0x34, 0xf1, 0x48, 0xc2, 0x6f, 0x3d, 0x2d, 0x40, 0xbe, 0x3e, 0xbc, 0xc1,
    0xaa, 0xba, 0x4e, 0x55, 0x3b, 0xdc, 0x68, 0x7f, 0x9c, 0xd8, 0x4a, 0x56,
    0x77, 0xa0, 0xed, 0x46, 0xb5, 0x2b, 0x65, 0xfa, 0xe3, 0xb9, 0xb1, 0x9f,
    0x5e, 0xf9, 0xe6, 0xb2, 0x31, 0xea, 0x6d, 0x5f, 0xe4, 0xf0, 0xcd, 0x88,
    0x16, 0x3a, 0x58, 0xd4, 0x62, 0x29, 0x07, 0x33, 0xe8, 0x1b, 0x05, 0x79,
    0x90, 0x6a, 0x2a, 0x9a
};

static const uint8_t aead_seed_s1[256] = {
    0x38, 0xe8, 0x2d, 0xa6, 0xcf, 0xde, 0xb3, 0xb8, 0xaf, 0x60, 0x55, 0xc7,
    0x44, 0x6f, 0x6b, 0x5b, 0xc3, 0x62, 0x33, 0xb5, 0x29, 0xa0, 0xe2, 0xa7,
    0xd3, 0x91, 0x11, 0x06, 0x1c, 0xbc, 0x36, 0x4b, 0xef, 0x88, 0x6c, 0xa8,
    0x17, 0xc4, 0x16, 0xf4, 0xc2, 0x45, 0xe1, 0xd6, 0x3f, 0x3d, 0x8e, 0x98,
    0x28, 0x4e, 0xf6, 0x3e, 0xa5, 0xf9, 0x0d, 0xdf, 0xd8, 0x2b, 0x66, 0x7a,
    0x27, 0x2f, 0xf1, 0x72, 0x42, 0xd4, 0x41, 0xc0, 0x73, 0x67, 0xac, 0x8b,
    0xf7, 0xad, 0x80, 0x1f, 0xca, 0x2c, 0xaa, 0x34, 0xd2, 0x0b, 0xee, 0xe9,
    0x5d, 0x94, 0x18, 0xf8, 0x57, 0xae, 0x08, 0xc5, 0x13, 0xcd, 0x86, 0xb9,
    0xff, 0x7d, 0xc1, 0x31, 0xf5, 0x8a, 0x6a, 0xb1, 0xd1, 0x20, 0xd7, 0x02,
    0x22, 0x04, 0x68, 0x71, 0x07, 0xdb, 0x9d, 0x99, 0x61, 0xbe, 0xe6, 0x59,
    0xdd, 0x51, 0x90, 0xdc, 0x9a, 0xa3, 0xab, 0xd0, 0x81, 0x0f, 0x47, 0x1a,
    0xe3, 0xec, 0x8d, 0xbf, 0x96, 0x7b, 0x5c, 0xa2, 0xa1, 0x63, 0x23, 0x4d,
    0xc8, 0x9e, 0x9c, 0x3a, 0x0c, 0x2e, 0xba, 0x6e, 0x9f, 0x5a, 0xf2, 0x92,
    0xf3, 0x49, 0x78, 0xcc, 0x15, 0xfb, 0x70, 0x75, 0x7f, 0x35, 0x10, 0x03,
    0x64, 0x6d, 0xc6, 0x74, 0xd5, 0xb4, 0xea, 0x09, 0x76, 0x19, 0xfe, 0x40,
    0x12, 0xe0, 0xbd, 0x05, 0xfa, 0x01, 0xf0, 0x2a, 0x5e, 0xa9, 0x56, 0x43,
    0x85, 0x14, 0x89, 0x9b, 0xb0, 0xe5, 0x48, 0x79, 0x97, 0xfc, 0x1e, 0x82,
    0x21, 0x8c, 0x1b, 0x5f, 0x77, 0x54, 0xb2, 0x1d, 0x25, 0x4f, 0x00, 0x46,
    0xed, 0x58, 0x52, 0xeb, 0x7e, 0xda, 0xc9, 0xfd, 0x30, 0x95, 0x65, 0x3c,
    0xb6, 0xe4, 0xbb, 0x7c, 0x0e, 0x50, 0x39, 0x26, 0x32, 0x84, 0x69, 0x93,
    0x37, 0xe7, 0x24, 0xa4, 0xcb, 0x53, 0x0a, 0x87, 0xd9, 0x4c, 0x83, 0x8f,
    0xce, 0x3b, 0x4a, 0xb7
};

/* Byte masks of RFC 4269 section 2.2. */
#define AEAD_SEED_M0 0xfcu
#define AEAD_SEED_M1 0xf3u
#define AEAD_SEED_M2 0xcfu
#define AEAD_SEED_M3 0x3fu

/* Key schedule constants KC1..KC16 (RFC 4269 section 2.3).  They are the
 * 32-bit truncations of the golden-ratio constant 2^32 * (sqrt(5)-1)/2
 * rotated left by 32 bits per step; the literal values are copied from the
 * RFC table rather than regenerated, so a change in the rotation rule cannot
 * silently change them. */
static const uint32_t aead_seed_kc[AEAD_SEED_ROUNDS] = {
    0x9e3779b9u, 0x3c6ef373u, 0x78dde6e6u, 0xf1bbcdccu,
    0xe3779b99u, 0xc6ef3733u, 0x8dde6e67u, 0x1bbcdccfu,
    0x3779b99eu, 0x6ef3733cu, 0xdde6e678u, 0xbbcdccf1u,
    0x779b99e3u, 0xef3733c6u, 0xde6e678du, 0xbcdccf1bu
};

/* ------------------------------------------------------------------ */
/* G (RFC 4269 section 2.2)                                            */
/* ------------------------------------------------------------------ */

uint32_t aead_seed_g_soft(uint32_t x)
{
    uint32_t s0 = (uint32_t)aead_seed_s0[x & 0xffu];
    uint32_t s1 = (uint32_t)aead_seed_s1[(x >> 8) & 0xffu];
    uint32_t s2 = (uint32_t)aead_seed_s0[(x >> 16) & 0xffu];
    uint32_t s3 = (uint32_t)aead_seed_s1[(x >> 24) & 0xffu];
    uint32_t z0 = (s0 & AEAD_SEED_M0) ^ (s1 & AEAD_SEED_M1) ^
                  (s2 & AEAD_SEED_M2) ^ (s3 & AEAD_SEED_M3);
    uint32_t z1 = (s0 & AEAD_SEED_M1) ^ (s1 & AEAD_SEED_M2) ^
                  (s2 & AEAD_SEED_M3) ^ (s3 & AEAD_SEED_M0);
    uint32_t z2 = (s0 & AEAD_SEED_M2) ^ (s1 & AEAD_SEED_M3) ^
                  (s2 & AEAD_SEED_M0) ^ (s3 & AEAD_SEED_M1);
    uint32_t z3 = (s0 & AEAD_SEED_M3) ^ (s1 & AEAD_SEED_M0) ^
                  (s2 & AEAD_SEED_M1) ^ (s3 & AEAD_SEED_M2);

    return z0 | (z1 << 8) | (z2 << 16) | (z3 << 24);
}

/* Same function expressed through the four extended tables of Appendix A.2.
 * SS0/SS1 are materialised on the fly from the two S-boxes, and SS2/SS3 are
 * the 16-bit rotations of SS0(X2)/SS1(X3) -- the rotation applies to the
 * entry for the same input byte, not to SS0(X0).  This really is the SS-box
 * definition without storing 4 KiB of tables.  Only the unit test calls it. */
static uint32_t aead_seed_ss0_of(uint8_t x)
{
    uint32_t s = (uint32_t)aead_seed_s0[x];

    return ((s & AEAD_SEED_M3) << 24) | ((s & AEAD_SEED_M2) << 16) |
           ((s & AEAD_SEED_M1) << 8) | (s & AEAD_SEED_M0);
}

static uint32_t aead_seed_ss1_of(uint8_t x)
{
    uint32_t s = (uint32_t)aead_seed_s1[x];

    return ((s & AEAD_SEED_M0) << 24) | ((s & AEAD_SEED_M3) << 16) |
           ((s & AEAD_SEED_M2) << 8) | (s & AEAD_SEED_M1);
}

static uint32_t aead_seed_ror16(uint32_t x)
{
    return (x >> 16) | (x << 16);
}

uint32_t aead_seed_g_ssbox_soft(uint32_t x)
{
    /* SS2(x) == ROR32(SS0(x), 16) and SS3(x) == ROR32(SS1(x), 16). */
    uint32_t ss0 = aead_seed_ss0_of((uint8_t)(x & 0xffu));
    uint32_t ss1 = aead_seed_ss1_of((uint8_t)((x >> 8) & 0xffu));
    uint32_t ss2 = aead_seed_ror16(aead_seed_ss0_of((uint8_t)((x >> 16) & 0xffu)));
    uint32_t ss3 = aead_seed_ror16(aead_seed_ss1_of((uint8_t)((x >> 24) & 0xffu)));

    return ss0 ^ ss1 ^ ss2 ^ ss3;
}

/* Raw table access for the unit test's byte-by-byte comparison against RFC 4269
 * Appendix A.1.  Out-of-range arguments return 0 rather than reading out of
 * bounds. */
uint8_t aead_seed_sbox_soft(unsigned which, unsigned index)
{
    if (index >= 256u) {
        return 0u;
    }
    if (which == 0u) {
        return aead_seed_s0[index];
    }
    if (which == 1u) {
        return aead_seed_s1[index];
    }
    return 0u;
}

/* ------------------------------------------------------------------ */
/* Key schedule (RFC 4269 section 2.3)                                 */
/* ------------------------------------------------------------------ */

void aead_seed_expand_key_soft(uint32_t rk[AEAD_SEED_ROUND_KEYS],
                               const uint8_t key[AEAD_SEED_KEY_SIZE])
{
    uint32_t k0 = aead_load_be32(key + 0u);
    uint32_t k1 = aead_load_be32(key + 4u);
    uint32_t k2 = aead_load_be32(key + 8u);
    uint32_t k3 = aead_load_be32(key + 12u);
    unsigned i;

    for (i = 0u; i < AEAD_SEED_ROUNDS; i++) {
        uint32_t t0 = k0 + k2 - aead_seed_kc[i];
        uint32_t t1 = k1 - k3 + aead_seed_kc[i];

        rk[2u * i] = aead_seed_g_soft(t0);
        rk[2u * i + 1u] = aead_seed_g_soft(t1);
        if ((i & 1u) == 0u) {
            /* Odd round: Key0 || Key1 >>= 8. */
            uint32_t t = k0;

            k0 = (k0 >> 8) | (k1 << 24);
            k1 = (k1 >> 8) | (t << 24);
        } else {
            /* Even round: Key2 || Key3 <<= 8. */
            uint32_t t = k2;

            k2 = (k2 << 8) | (k3 >> 24);
            k3 = (k3 << 8) | (t >> 24);
        }
    }
    aead_secure_zero(&k0, sizeof(k0));
    aead_secure_zero(&k1, sizeof(k1));
    aead_secure_zero(&k2, sizeof(k2));
    aead_secure_zero(&k3, sizeof(k3));
}

/* ------------------------------------------------------------------ */
/* Round function and block core                                       */
/* ------------------------------------------------------------------ */

/* The three G layers and the two modular additions of RFC 4269 section 2.1. */
static void aead_seed_f(const uint32_t ki[2], uint32_t *r0, uint32_t *r1)
{
    uint32_t a = *r0 ^ ki[0];
    uint32_t b = *r1 ^ ki[1];
    uint32_t d = aead_seed_g_soft(a ^ b);
    uint32_t e = aead_seed_g_soft(a + d);
    uint32_t r1p = aead_seed_g_soft(d + e);
    uint32_t r0p = e + r1p;

    *r0 = r0p;
    *r1 = r1p;
}

/*
 * 16-round Feistel of RFC 4269 section 2, in the literal shape the RFC states:
 *
 *   for i = 1 to 15:  T = R;  R = L ^ F(Ki, R);  L = T
 *   L = L ^ F(K16, R)          (R is not touched by the last round)
 *
 * Decryption is the same walk with the round keys reversed (section 2.4), so
 * one core serves both directions and there is no separate inverse schedule.
 */
static void aead_seed_crypt(uint8_t out[AEAD_SEED_BLOCK_SIZE],
                            const uint8_t in[AEAD_SEED_BLOCK_SIZE],
                            const uint32_t rk[AEAD_SEED_ROUND_KEYS],
                            int decrypt)
{
    uint32_t l0 = aead_load_be32(in + 0u);
    uint32_t l1 = aead_load_be32(in + 4u);
    uint32_t r0 = aead_load_be32(in + 8u);
    uint32_t r1 = aead_load_be32(in + 12u);
    unsigned i;

    for (i = 0u; i < AEAD_SEED_ROUNDS; i++) {
        unsigned j = (decrypt != 0) ? (AEAD_SEED_ROUNDS - 1u - i) : i;
        uint32_t f0 = r0;
        uint32_t f1 = r1;

        aead_seed_f(&rk[2u * j], &f0, &f1);
        if (i + 1u < AEAD_SEED_ROUNDS) {
            /* Rounds 1..15: (L, R) <- (R, L ^ F(Ki, R)). */
            uint32_t t0 = r0;
            uint32_t t1 = r1;

            r0 = l0 ^ f0;
            r1 = l1 ^ f1;
            l0 = t0;
            l1 = t1;
        } else {
            /* Round 16 folds into L only. */
            l0 ^= f0;
            l1 ^= f1;
        }
    }
    aead_store_be32(out + 0u, l0);
    aead_store_be32(out + 4u, l1);
    aead_store_be32(out + 8u, r0);
    aead_store_be32(out + 12u, r1);
    aead_secure_zero(&l0, sizeof(l0));
    aead_secure_zero(&l1, sizeof(l1));
    aead_secure_zero(&r0, sizeof(r0));
    aead_secure_zero(&r1, sizeof(r1));
}

/* ------------------------------------------------------------------ */
/* Public entry points                                                 */
/* ------------------------------------------------------------------ */

static int aead_seed_ctx_ok(const aead_seed_key *ctx)
{
    return ctx != NULL && ctx->magic == AEAD_SEED_KEY_MAGIC;
}

aead_status aead_seed_init(aead_seed_key *ctx, const uint8_t *key,
                           size_t key_len)
{
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key == NULL || key_len != (size_t)AEAD_SEED_KEY_SIZE) {
        /* aead_seed.h promises a fully zeroised context on every failure, so
         * a later block call reports CTX_CORRUPT instead of using a stale or
         * half-built schedule. */
        aead_secure_zero(ctx, sizeof(*ctx));
        return (key == NULL) ? AEAD_ERR_NULL_PTR : AEAD_ERR_KEY_LEN;
    }
    aead_seed_expand_key_soft(ctx->rk, key);
    ctx->magic = AEAD_SEED_KEY_MAGIC;
    return AEAD_OK;
}

void aead_seed_clear(aead_seed_key *ctx)
{
    if (ctx != NULL) {
        aead_secure_zero(ctx, sizeof(*ctx));
    }
}

/* Shared validation for the block form.
 *
 * Error-code order matches the AES and SM4 block entry points
 * (src/core/aead_block_api.c): a NULL pointer argument is AEAD_ERR_NULL_PTR
 * even when the context is also unusable, so all three block ciphers in this
 * library report the same code for the same misuse.  A non-NULL but
 * uninitialised/cleared context is AEAD_ERR_CTX_CORRUPT. */
static aead_status aead_seed_check(const aead_seed_key *ctx,
                                   const uint8_t *in, const uint8_t *out)
{
    if (ctx == NULL || in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_seed_ctx_ok(ctx)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    return AEAD_OK;
}

static aead_status aead_seed_one(const aead_seed_key *ctx, int decrypt,
                                 const uint8_t *in, uint8_t *out)
{
    aead_status st = aead_seed_check(ctx, in, out);
    uint8_t tmp[AEAD_SEED_BLOCK_SIZE];

    if (st != AEAD_OK) {
        return st;
    }
    if (in != out && aead_ranges_overlap(in, AEAD_SEED_BLOCK_SIZE, out,
                                         AEAD_SEED_BLOCK_SIZE)) {
        return AEAD_ERR_OVERLAP;
    }
    /* Compute into a local so an error leaves `out` untouched. */
    aead_seed_crypt(tmp, in, ctx->rk, decrypt);
    memcpy(out, tmp, AEAD_SEED_BLOCK_SIZE);
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

aead_status aead_seed_encrypt_block(const aead_seed_key *ctx,
                                    const uint8_t *in, uint8_t *out)
{
    return aead_seed_one(ctx, 0, in, out);
}

aead_status aead_seed_decrypt_block(const aead_seed_key *ctx,
                                    const uint8_t *in, uint8_t *out)
{
    return aead_seed_one(ctx, 1, in, out);
}

/*
 * One pass over `nblocks` blocks.  `in == out` works because each block is
 * computed into a local before it is written; partial overlap is rejected up
 * front, so the call fails before the first write.
 *
 * Validation order follows the AES/SM4 bulk entry points: NULL context first,
 * then context validity, then the nblocks == 0 no-op (which is allowed to pass
 * NULL buffers), then the buffer and overflow checks.  Keeping the order
 * identical means the three block ciphers in this library return the same code
 * for the same misuse.
 */
static aead_status aead_seed_many(const aead_seed_key *ctx, int decrypt,
                                  const uint8_t *in, uint8_t *out,
                                  size_t nblocks)
{
    size_t i;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_seed_ctx_ok(ctx)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (nblocks == 0u) {
        /* Successful no-op, buffers not required. */
        return AEAD_OK;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nblocks > ((size_t)-1) / (size_t)AEAD_SEED_BLOCK_SIZE) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (in != out &&
        aead_ranges_overlap(in, nblocks * AEAD_SEED_BLOCK_SIZE, out,
                            nblocks * AEAD_SEED_BLOCK_SIZE)) {
        return AEAD_ERR_OVERLAP;
    }
#if defined(AEAD_ARCH_X86_64) || defined(AEAD_ARCH_ARM64)
    /*
     * Accelerated path: the resolved backend's SEED kernel, when the CPU can
     * run it and the call has at least one whole 16-block group.  The kernel
     * consumes only whole groups and returns how many it took, so the loop
     * below finishes the remainder with the portable kernel.  SEED carries its
     * own key context rather than an aead_key, so there is no backend in the
     * header to latch, so the backend is resolved each call: a forced backend
     * wins (aead_cpu.h "forces every context created afterwards"), otherwise
     * the CPU's best table is used (the table is read-only after init, so this
     * is a load and an indirect call).
     *
     * The kernel walks the schedule forward; decryption needs the round keys in
     * reverse order (RFC 4269 section 2.4), so a reversed copy is built here.
     */
    {
        aead_backend chosen = aead_backend_forced();
        const aead_backend_ops *ops;

        if (chosen == AEAD_BACKEND_AUTO) {
            chosen = aead_backend_best();
        }
        ops = aead_ops_for(chosen);
        if (nblocks >= 16u && ops->seed_blocks != NULL) {
            const uint32_t *rk = ctx->rk;
            uint32_t dec_rk[AEAD_SEED_ROUND_KEYS];
            unsigned k;

            if (decrypt != 0) {
                for (k = 0u; k < AEAD_SEED_ROUND_KEYS; k += 2u) {
                    dec_rk[k] = ctx->rk[AEAD_SEED_ROUND_KEYS - 2u - k];
                    dec_rk[k + 1u] =
                        ctx->rk[AEAD_SEED_ROUND_KEYS - 1u - k];
                }
                rk = dec_rk;
            }
            {
                size_t done = ops->seed_blocks(out, in, nblocks, rk,
                                               (unsigned)AEAD_SEED_ROUNDS);
                in += AEAD_SEED_BLOCK_SIZE * done;
                out += AEAD_SEED_BLOCK_SIZE * done;
                nblocks -= done;
            }
            aead_secure_zero(dec_rk, sizeof(dec_rk));
        }
    }
#endif
    for (i = 0u; i < nblocks; i++) {
        uint8_t tmp[AEAD_SEED_BLOCK_SIZE];

        aead_seed_crypt(tmp, in + i * AEAD_SEED_BLOCK_SIZE, ctx->rk, decrypt);
        memcpy(out + i * AEAD_SEED_BLOCK_SIZE, tmp, AEAD_SEED_BLOCK_SIZE);
        aead_secure_zero(tmp, sizeof(tmp));
    }
    return AEAD_OK;
}

aead_status aead_seed_encrypt_blocks(const aead_seed_key *ctx,
                                     const uint8_t *in, uint8_t *out,
                                     size_t nblocks)
{
    return aead_seed_many(ctx, 0, in, out, nblocks);
}

aead_status aead_seed_decrypt_blocks(const aead_seed_key *ctx,
                                     const uint8_t *in, uint8_t *out,
                                     size_t nblocks)
{
    return aead_seed_many(ctx, 1, in, out, nblocks);
}

/*
 * ECB over `len` bytes.  Argument order mirrors aead_block_api.c::ecb exactly:
 * len == 0, then NULL buffers, then the block-size multiple, then out_cap, and
 * only inside aead_seed_many() the context (NULL -> NULL_PTR, uninitialised ->
 * CTX_CORRUPT).  Matching the order matters because it decides which code wins
 * when a call is wrong in two ways at once.
 */
static aead_status aead_seed_ecb(const aead_seed_key *ctx, int decrypt,
                                 const uint8_t *in, size_t len, uint8_t *out,
                                 size_t out_cap)
{
    if (len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if ((len % AEAD_SEED_BLOCK_SIZE) != 0u) {
        return AEAD_ERR_INCOMPLETE_BLOCK;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    return aead_seed_many(ctx, decrypt, in, out, len / AEAD_SEED_BLOCK_SIZE);
}

aead_status aead_seed_ecb_encrypt(const aead_seed_key *ctx, const uint8_t *in,
                                  size_t len, uint8_t *out, size_t out_cap)
{
    return aead_seed_ecb(ctx, 0, in, len, out, out_cap);
}

aead_status aead_seed_ecb_decrypt(const aead_seed_key *ctx, const uint8_t *in,
                                  size_t len, uint8_t *out, size_t out_cap)
{
    return aead_seed_ecb(ctx, 1, in, len, out, out_cap);
}
