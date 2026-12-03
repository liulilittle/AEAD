/*
 * seed_neon.c -- SEED (RFC 4269 / KISA TTAS.KO-12.0004) with the ARMv8 Crypto
 * Extension S-boxes, sixteen blocks in parallel.
 *
 * WHY THIS EXISTS
 * ---------------
 * The portable kernel in src/soft/seed_soft.c is table-driven: each round of
 * the Feistel evaluates G three times, and each G is four 256-byte table
 * lookups plus byte-mask mixing.  SEED's two S-boxes are affine-equivalent to
 * the AES S-box (independently verified: SEED_S0 == POST1(AES(PRE(x))) and
 * SEED_S1 == POST2(AES(PRE(x))); the AES S-box identity is proven for all 256
 * inputs by build/sp3-arm/probe/probe_sbox.c, and the affine maps are pinned
 * by the RFC 4269 KATs in tests/arm/test_arm_neon_blocks.c), so the ARMv8
 * Crypto Extension can produce them with no table:
 *
 *   S0(x) = POST1(AES_SBOX(PRE(x)))
 *   S1(x) = POST2(AES_SBOX(PRE(x)))
 *
 * PRE is shared by both S-boxes, so one PRE feeds one AESE and two POST maps.
 * The three maps are 8x8 GF(2) matrices evaluated with the two-nibble VQTB
 * split; the tables below were derived from the RFC's S0/S1 and are pinned by
 * the RFC 4269 KATs in tests/arm/test_arm_neon_blocks.c.
 *
 * LAYOUT
 * ------
 * Sixteen blocks are held bytesliced: register r holds byte r of all sixteen
 * blocks.  A G call then needs one AESE instruction per byte register (the same
 * function across the sixteen blocks) plus byte-wise XOR/AND for the diffusion.
 *
 * THE 32-BIT ADDITIONS
 * --------------------
 * Unlike ARIA and Camellia, SEED's round function F has three 32-bit modular
 * additions (a+d, d+e, e+r1p).  In the bytesliced layout a 32-bit word lives in
 * four registers, so the addition is a ripple-carry across the four byte
 * positions.  The carry out of adding two bytes a and b is
 *   carry = (a + b) >> 8 = min(max(a - (255 - b), 0), 1),
 * assembled from VQSUB/VPMIN; adding a carry-in c in {0,1} can only overflow
 * when the low sum byte is 255, so the propagated carry is
 *   carry_out = carry(a,b) | ((a+b)&0xff == 255) & c.
 * Everything is register-wise, so sixteen blocks are added per instruction.
 *
 * SECURITY: this path is branch-free and touches no data-dependent table, so
 * it removes the cache-timing leakage the portable kernel documents
 * (src/soft/seed_soft.c).
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "aead_arm_internal.h"

#include <stddef.h>
#include <stdint.h>

#if defined(__ARM_FEATURE_CRYPTO) && (__ARM_FEATURE_CRYPTO != 0)
#  define AEAD_ARM_SEED_CE 1
#else
#  define AEAD_ARM_SEED_CE 0
#endif

#if AEAD_ARM_SEED_CE

#  include <arm_neon.h>
#  include "aead_arm_byteslice.h"

/* ------------------------------------------------------------------ */
/* Affine tables (derived from RFC 4269 A.1, see tests)                 */
/* ------------------------------------------------------------------ */

static const uint8_t seed_sigma_inv[16] = {
    0x00, 0x0d, 0x0a, 0x07, 0x04, 0x01, 0x0e, 0x0b,
    0x08, 0x05, 0x02, 0x0f, 0x0c, 0x09, 0x06, 0x03
};

static const uint8_t seed_pre_lo[16] = {
    0x00, 0x01, 0x19, 0x18, 0x5a, 0x5b, 0x43, 0x42,
    0x6b, 0x6a, 0x72, 0x73, 0x31, 0x30, 0x28, 0x29
};
static const uint8_t seed_pre_hi[16] = {
    0x00, 0xf4, 0xcc, 0x38, 0x82, 0x76, 0x4e, 0xba,
    0x06, 0xf2, 0xca, 0x3e, 0x84, 0x70, 0x48, 0xbc
};
static const uint8_t seed_post1_lo[16] = {
    0xe7, 0x9b, 0x43, 0x3f, 0xfc, 0x80, 0x58, 0x24,
    0x57, 0x2b, 0xf3, 0x8f, 0x4c, 0x30, 0xe8, 0x94
};
static const uint8_t seed_post1_hi[16] = {
    0x00, 0x5f, 0x69, 0x36, 0xff, 0xa0, 0x96, 0xc9,
    0x8a, 0xd5, 0xe3, 0xbc, 0x75, 0x2a, 0x1c, 0x43
};
static const uint8_t seed_post2_lo[16] = {
    0x2b, 0x27, 0x60, 0x6c, 0x6f, 0x63, 0x24, 0x28,
    0xd6, 0xda, 0x9d, 0x91, 0x92, 0x9e, 0xd9, 0xd5
};
static const uint8_t seed_post2_hi[16] = {
    0x00, 0x2e, 0x2a, 0x04, 0x7e, 0x50, 0x54, 0x7a,
    0x12, 0x3c, 0x38, 0x16, 0x6c, 0x42, 0x46, 0x68
};

#  define SEED_ZERO vdupq_n_u8(0)

/* Pure AES S-box: undo ShiftRows in AESE(x, 0). */
static inline uint8x16_t seed_aes_sbox(uint8x16_t x, uint8x16_t sinv)
{
    return aead_arm_tbl1q(vaeseq_u8(x, SEED_ZERO), sinv);
}

/* 8x8 GF(2) matrix as a two-nibble VQTB lookup. */
#  define SEED_AFF(x, m15, lo, hi)                                          \
    veorq_u8(aead_arm_tbl1q((lo), vandq_u8((x), (m15))),                        \
             aead_arm_tbl1q((hi), vshrq_n_u8((x), 4)))

/* S0(x) = POST1(AES(PRE(x))). */
#if defined(__GNUC__)
__attribute__((unused))
#endif
static inline uint8x16_t seed_s0(uint8x16_t x, uint8x16_t m15,
                                 uint8x16_t pre_lo, uint8x16_t pre_hi,
                                 uint8x16_t post1_lo, uint8x16_t post1_hi,
                                 uint8x16_t sinv)
{
    uint8x16_t a = seed_aes_sbox(SEED_AFF(x, m15, pre_lo, pre_hi), sinv);
    return SEED_AFF(a, m15, post1_lo, post1_hi);
}

/* S1(x) = POST2(AES(PRE(x))). */
#if defined(__GNUC__)
__attribute__((unused))
#endif
static inline uint8x16_t seed_s1(uint8x16_t x, uint8x16_t m15,
                                 uint8x16_t pre_lo, uint8x16_t pre_hi,
                                 uint8x16_t post2_lo, uint8x16_t post2_hi,
                                 uint8x16_t sinv)
{
    uint8x16_t a = seed_aes_sbox(SEED_AFF(x, m15, pre_lo, pre_hi), sinv);
    return SEED_AFF(a, m15, post2_lo, post2_hi);
}

/* ------------------------------------------------------------------ */
/* G (RFC 4269 section 2.2), bytesliced                                 */
/* ------------------------------------------------------------------ */

#define SEED_M0 0xfcu
#define SEED_M1 0xf3u
#define SEED_M2 0xcfu
#define SEED_M3 0x3fu

/*
 * x[0..3] hold the four bytes of the 32-bit argument in the kernel's order,
 * where byte 0 is the block's first byte (the word's MSB).  The G definition
 * of RFC 4269 section 2.2 is LSB-first (X0 is the least significant byte), so
 * both ends are reversed; the reversal is a register rename and costs nothing.
 */
static void seed_g(const uint8x16_t x[4], uint8x16_t z[4], uint8x16_t m15,
                   uint8x16_t pre_lo, uint8x16_t pre_hi,
                   uint8x16_t post1_lo, uint8x16_t post1_hi,
                   uint8x16_t post2_lo, uint8x16_t post2_hi, uint8x16_t sinv)
{
    uint8x16_t y[4];
    uint8x16_t w[4];
    uint8x16_t m0 = vdupq_n_u8((uint8_t)SEED_M0);
    uint8x16_t m1 = vdupq_n_u8((uint8_t)SEED_M1);
    uint8x16_t m2 = vdupq_n_u8((uint8_t)SEED_M2);
    uint8x16_t m3 = vdupq_n_u8((uint8_t)SEED_M3);
    int i;

    for (i = 0; i < 4; i++) {
        y[i] = x[3 - i];
    }
    {
        uint8x16_t p[4];
        uint8x16_t s[4];

        for (i = 0; i < 4; i++) {
            p[i] = SEED_AFF(y[i], m15, pre_lo, pre_hi);
        }
        for (i = 0; i < 4; i++) {
            uint8x16_t a = seed_aes_sbox(p[i], sinv);

            s[i] = ((i & 1) == 0) ? SEED_AFF(a, m15, post1_lo, post1_hi)
                                  : SEED_AFF(a, m15, post2_lo, post2_hi);
        }
#define SEED_GX4(d, a, ma, b, mb, c, mc, e, me)                            \
        do {                                                                \
            uint8x16_t t_ = veorq_u8(                                       \
                veorq_u8(vandq_u8((a), (ma)), vandq_u8((b), (mb))),        \
                veorq_u8(vandq_u8((c), (mc)), vandq_u8((e), (me))));       \
            (d) = t_;                                                       \
        } while (0)
        SEED_GX4(w[0], s[0], m0, s[1], m1, s[2], m2, s[3], m3);
        SEED_GX4(w[1], s[0], m1, s[1], m2, s[2], m3, s[3], m0);
        SEED_GX4(w[2], s[0], m2, s[1], m3, s[2], m0, s[3], m1);
        SEED_GX4(w[3], s[0], m3, s[1], m0, s[2], m1, s[3], m2);
#undef SEED_GX4
    }
    for (i = 0; i < 4; i++) {
        z[i] = w[3 - i];
    }
}

/* ------------------------------------------------------------------ */
/* 32-bit modular addition, bytesliced                                  */
/* ------------------------------------------------------------------ */

static void seed_add32(const uint8x16_t a[4], const uint8x16_t b[4],
                       uint8x16_t s[4])
{
    uint8x16_t c = vdupq_n_u8(0);
    uint8x16_t ff = vdupq_n_u8(0xffu);
    uint8x16_t one = vdupq_n_u8(1u);
    int i;

    for (i = 3; i >= 0; i--) {
        uint8x16_t u = vaddq_u8(a[i], b[i]);
        uint8x16_t t = vqsubq_u8(ff, b[i]);
        uint8x16_t v = vqsubq_u8(a[i], t);
        uint8x16_t g = vminq_u8(v, one);
        uint8x16_t extra = vandq_u8(vceqq_u8(u, ff), c);

        s[i] = vaddq_u8(u, c);
        c = vorrq_u8(g, vminq_u8(extra, one));
    }
}

/* ------------------------------------------------------------------ */
/* F and the 16-round Feistel (RFC 4269 section 2)                     */
/* ------------------------------------------------------------------ */

static void seed_f(const uint32_t *rk2, const uint8x16_t r0[4],
                   const uint8x16_t r1[4], uint8x16_t f0[4], uint8x16_t f1[4],
                   uint8x16_t m15, uint8x16_t pre_lo, uint8x16_t pre_hi,
                   uint8x16_t post1_lo, uint8x16_t post1_hi,
                   uint8x16_t post2_lo, uint8x16_t post2_hi, uint8x16_t sinv)
{
    uint8x16_t a[4];
    uint8x16_t b[4];
    uint8x16_t d[4];
    uint8x16_t e[4];
    uint8x16_t t[4];
    uint32_t ki0 = rk2[0];
    uint32_t ki1 = rk2[1];
    int i;

    for (i = 0; i < 4; i++) {
        a[i] = veorq_u8(r0[i],
                        vdupq_n_u8((uint8_t)((ki0 >> (24u - 8u * (unsigned)i)) & 0xffu)));
        b[i] = veorq_u8(r1[i],
                        vdupq_n_u8((uint8_t)((ki1 >> (24u - 8u * (unsigned)i)) & 0xffu)));
    }
    for (i = 0; i < 4; i++) {
        t[i] = veorq_u8(a[i], b[i]);
    }
    seed_g(t, d, m15, pre_lo, pre_hi, post1_lo, post1_hi, post2_lo, post2_hi, sinv);
    seed_add32(a, d, t);
    seed_g(t, e, m15, pre_lo, pre_hi, post1_lo, post1_hi, post2_lo, post2_hi, sinv);
    seed_add32(d, e, t);
    seed_g(t, f1, m15, pre_lo, pre_hi, post1_lo, post1_hi, post2_lo, post2_hi, sinv);
    seed_add32(e, f1, f0);
}

/* ------------------------------------------------------------------ */
/* Byteslice transpose: aead_arm_byteslice.h                          */
/* ------------------------------------------------------------------ */

/*
 * One group of sixteen blocks.  The state is L0||L1||R0||R1, so L0 is in
 * r[0..3], L1 in r[4..7], R0 in r[8..11] and R1 in r[12..15].  The round is
 *   (L, R) <- (R, L ^ F(Ki, R))
 * with the final round folding into L only (RFC 4269 section 2).
 */
static void seed16(uint8_t *out, const uint8_t *in, const uint32_t *rk)
{
    uint8x16_t r[16];
    uint8x16_t f0[4];
    uint8x16_t f1[4];
    uint8x16_t m15 = vdupq_n_u8(0x0fu);
    uint8x16_t sinv = vld1q_u8(seed_sigma_inv);
    uint8x16_t pre_lo = vld1q_u8(seed_pre_lo);
    uint8x16_t pre_hi = vld1q_u8(seed_pre_hi);
    uint8x16_t post1_lo = vld1q_u8(seed_post1_lo);
    uint8x16_t post1_hi = vld1q_u8(seed_post1_hi);
    uint8x16_t post2_lo = vld1q_u8(seed_post2_lo);
    uint8x16_t post2_hi = vld1q_u8(seed_post2_hi);
    unsigned i;
    unsigned j;

    for (j = 0; j < 16; j++) {
        r[j] = vld1q_u8(in + 16u * (size_t)j);
    }
    aead_arm_transpose16(r);

    for (i = 0; i < AEAD_SEED_ROUNDS; i++) {
        seed_f(&rk[2u * i], &r[8], &r[12], f0, f1, m15,
               pre_lo, pre_hi, post1_lo, post1_hi, post2_lo, post2_hi, sinv);
        if (i + 1u < AEAD_SEED_ROUNDS) {
            for (j = 0; j < 4; j++) {
                uint8x16_t old_l0 = r[j];
                uint8x16_t old_l1 = r[4 + j];
                uint8x16_t old_r0 = r[8 + j];
                uint8x16_t old_r1 = r[12 + j];

                r[j] = old_r0;
                r[4 + j] = old_r1;
                r[8 + j] = veorq_u8(old_l0, f0[j]);
                r[12 + j] = veorq_u8(old_l1, f1[j]);
            }
        } else {
            for (j = 0; j < 4; j++) {
                r[j] = veorq_u8(r[j], f0[j]);
                r[4 + j] = veorq_u8(r[4 + j], f1[j]);
            }
        }
    }

    aead_arm_transpose16(r);
    for (j = 0; j < 16; j++) {
        vst1q_u8(out + 16u * (size_t)j, r[j]);
    }
}

/*
 * Process every whole group of sixteen blocks with the accelerated kernel and
 * return the number of blocks consumed.  `rk` is the 16-round schedule in host
 * order (aead_seed_key.rk, uint32_t[32]); `rounds` must be 16.  The caller
 * passes a reversed copy for decryption (RFC 4269 section 2.4), so the kernel
 * always walks the schedule forward.
 */
size_t aead_seed_neon_blocks(uint8_t *out, const uint8_t *in, size_t nblocks,
                             const uint32_t *rk, unsigned rounds)
{
    size_t done = 0u;

    if (out == NULL || in == NULL || rk == NULL) {
        return 0u;
    }
    if (rounds != AEAD_SEED_ROUNDS) {
        return 0u;
    }
    while (nblocks - done >= 16u) {
        seed16(out + 16u * done, in + 16u * done, rk);
        done += 16u;
    }
    return done;
}

#else /* !AEAD_ARM_SEED_CE */

size_t aead_seed_neon_blocks(uint8_t *out, const uint8_t *in, size_t nblocks,
                             const uint32_t *rk, unsigned rounds)
{
    (void)out;
    (void)in;
    (void)nblocks;
    (void)rk;
    (void)rounds;
    return 0u;
}

#endif /* AEAD_ARM_SEED_CE */
