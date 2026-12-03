/*
 * camellia_neon.c -- Camellia (RFC 3713) with the ARMv8 Crypto Extension
 * S-boxes, sixteen blocks in parallel.
 *
 * WHY THIS EXISTS
 * ---------------
 * The portable kernel in src/soft/camellia_soft.c is table-driven: each round
 * of the F function reads eight bytes of one 256-byte S-box, and the FL layers
 * do 32-bit rotations over a 64-bit half.  Camellia's four S-boxes are all the
 * AES S-box conjugated by affine maps and byte rotations (RFC 3713 2.4.1), so
 * the ARMv8 Crypto Extension can produce them with no table at all:
 *
 *   SBOX1(x) = post(AES_SBOX(pre(x)))          (AES_SBOX from AESE)
 *   SBOX2(x) = SBOX1(x) <<< 1
 *   SBOX3(x) = SBOX1(x) <<< 7
 *   SBOX4(x) = SBOX1(x <<< 1)
 *
 * The field isomorphism pre/post is the two-nibble VQTB split; the AES S-box
 * identity is proven for all 256 inputs by build/sp3-arm/probe/probe_sbox.c,
 * and the derived SBOX1..SBOX4 are pinned by the RFC 3713 KATs in
 * tests/arm/test_arm_neon_blocks.c, not by inspection.
 *
 * LAYOUT
 * ------
 * Sixteen blocks are held bytesliced: register r holds byte r of all sixteen
 * blocks.  The F function then runs on eight registers with one AESE
 * instruction per register and the diffusion is a byte-wise XOR, so a full
 * 18-round block is 18*8 AESE instructions plus the diffusion for SIXTEEN
 * blocks.
 *
 * The rotations in SBOX2/SBOX3/SBOX4 and in FL/FL^-1 are per-byte rotates
 * assembled from the two halves of an 8-bit shift (vorrq_u8(vshlq_n_u8(x, n),
 * vshrq_n_u8(x, 8 - n))).
 *
 * SECURITY: this path is branch-free and touches no data-dependent table, so
 * it removes the cache-timing leakage the portable kernel documents
 * (src/soft/camellia_soft.c).
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "aead_arm_internal.h"

#include <stddef.h>
#include <stdint.h>

#if defined(__ARM_FEATURE_CRYPTO) && (__ARM_FEATURE_CRYPTO != 0)
#  define AEAD_ARM_CAMELLIA_CE 1
#else
#  define AEAD_ARM_CAMELLIA_CE 0
#endif

#if AEAD_ARM_CAMELLIA_CE

#  include <arm_neon.h>
#  include "aead_arm_byteslice.h"

/* ------------------------------------------------------------------ */
/* S-box building blocks                                               */
/* ------------------------------------------------------------------ */

/* ShiftRows source map (see aria_neon.c); sigma_inv undoes ShiftRows. */
static const uint8_t cam_sigma_inv[16] = {
    0x00, 0x0d, 0x0a, 0x07, 0x04, 0x01, 0x0e, 0x0b,
    0x08, 0x05, 0x02, 0x0f, 0x0c, 0x09, 0x06, 0x03
};

/* Camellia works in GF(2^8) mod x^8+x^6+x^5+x^3+1, AES in mod
 * x^8+x^4+x^3+x+1.  The pre/post affine maps carry one field to the other and
 * back.  Each map is an 8x8 GF(2) matrix evaluated by the two-nibble VQTB
 * split: lo[i] = f(0x0i), hi[i] = f(0i0) ^ f(0). */
static const uint8_t cam_pre_lo[16] = {
    0x45, 0xe8, 0x40, 0xed, 0x2e, 0x83, 0x2b, 0x86,
    0x4b, 0xe6, 0x4e, 0xe3, 0x20, 0x8d, 0x25, 0x88
};
static const uint8_t cam_pre_hi[16] = {
    0x00, 0x51, 0xf1, 0xa0, 0x8a, 0xdb, 0x7b, 0x2a,
    0x09, 0x58, 0xf8, 0xa9, 0x83, 0xd2, 0x72, 0x23
};
static const uint8_t cam_post_lo[16] = {
    0x3c, 0xcc, 0xcf, 0x3f, 0x32, 0xc2, 0xc1, 0x31,
    0xdc, 0x2c, 0x2f, 0xdf, 0xd2, 0x22, 0x21, 0xd1
};
static const uint8_t cam_post_hi[16] = {
    0x00, 0xf9, 0x86, 0x7f, 0xd7, 0x2e, 0x51, 0xa8,
    0xa4, 0x5d, 0x22, 0xdb, 0x73, 0x8a, 0xf5, 0x0c
};

#  define CAM_ZERO vdupq_n_u8(0)

/* Pure AES S-box: undo ShiftRows in AESE(x, 0). */
static inline uint8x16_t cam_aes_sbox(uint8x16_t x, uint8x16_t sinv)
{
    return aead_arm_tbl1q(vaeseq_u8(x, CAM_ZERO), sinv);
}

/* 8x8 GF(2) matrix as a two-nibble VQTB lookup. */
#  define CAM_AFF(x, m15, lo, hi)                                           \
    veorq_u8(aead_arm_tbl1q((lo), vandq_u8((x), (m15))),                        \
             aead_arm_tbl1q((hi), vshrq_n_u8((x), 4)))

/* Camellia SBOX1: the AES S-box conjugated by the field isomorphism. */
static inline uint8x16_t cam_s1(uint8x16_t x, uint8x16_t m15,
                                uint8x16_t pre_lo, uint8x16_t pre_hi,
                                uint8x16_t post_lo, uint8x16_t post_hi,
                                uint8x16_t sinv)
{
    uint8x16_t p = CAM_AFF(x, m15, pre_lo, pre_hi);
    uint8x16_t a = cam_aes_sbox(p, sinv);
    return CAM_AFF(a, m15, post_lo, post_hi);
}

/*
 * Byte-level rotate left by n (1..7), bytesliced.  A byte rotate is the OR of
 * the two halves of an 8-bit shift; VSHL/VSHR operate per byte, so no masking
 * is needed.
 */
static inline uint8x16_t cam_rotl8(uint8x16_t x, unsigned n)
{
    /* VSHL by a register amount (vshlq_u8), not the _n_ form: the _n_
     * intrinsics require a compile-time constant and clang enforces that even
     * when every caller passes a literal.  A negative shift amount means a
     * right shift in VSHL, so n - 8 is the rotate's low half. */
    return vorrq_u8(vshlq_u8(x, vdupq_n_s8((int8_t)n)),
                    vshlq_u8(x, vdupq_n_s8((int8_t)(n - 8u))));
}

/* FL/FL^-1 rotate a 32-bit half left by one.  The four bytes of the half live
 * in four registers a[0..3] (a[0] is the most significant byte). */
static inline uint8x16_t cam_bsl1(uint8x16_t x)
{
    return vandq_u8(vshlq_n_u8(x, 1), vdupq_n_u8(0xfeu));
}

static inline uint8x16_t cam_bsr7(uint8x16_t x)
{
    return vandq_u8(vshrq_n_u8(x, 7), vdupq_n_u8(0x01u));
}

static void cam_rotl32_1(const uint8x16_t a[4], uint8x16_t b[4])
{
    b[0] = vorrq_u8(cam_bsl1(a[0]), cam_bsr7(a[1]));
    b[1] = vorrq_u8(cam_bsl1(a[1]), cam_bsr7(a[2]));
    b[2] = vorrq_u8(cam_bsl1(a[2]), cam_bsr7(a[3]));
    b[3] = vorrq_u8(cam_bsl1(a[3]), cam_bsr7(a[0]));
}

/* ------------------------------------------------------------------ */
/* F, FL, FL^-1 (RFC 3713 2.4)                                         */
/* ------------------------------------------------------------------ */

/* F over eight bytesliced registers (one 64-bit half).  `in` is not modified. */
static void cam_f(const uint8x16_t in[8], const uint8_t ke[8], uint8x16_t y[8],
                  uint8x16_t m15, uint8x16_t pre_lo, uint8x16_t pre_hi,
                  uint8x16_t post_lo, uint8x16_t post_hi, uint8x16_t sinv)
{
    uint8x16_t x[8];
    uint8x16_t t[8];
    int i;

    for (i = 0; i < 8; i++) {
        x[i] = veorq_u8(in[i], vdupq_n_u8(ke[i]));
    }
    t[0] = cam_s1(x[0], m15, pre_lo, pre_hi, post_lo, post_hi, sinv);
    t[1] = cam_rotl8(cam_s1(x[1], m15, pre_lo, pre_hi, post_lo, post_hi, sinv), 1u);
    t[2] = cam_rotl8(cam_s1(x[2], m15, pre_lo, pre_hi, post_lo, post_hi, sinv), 7u);
    t[3] = cam_s1(cam_rotl8(x[3], 1u), m15, pre_lo, pre_hi, post_lo, post_hi, sinv);
    t[4] = cam_rotl8(cam_s1(x[4], m15, pre_lo, pre_hi, post_lo, post_hi, sinv), 1u);
    t[5] = cam_rotl8(cam_s1(x[5], m15, pre_lo, pre_hi, post_lo, post_hi, sinv), 7u);
    t[6] = cam_s1(cam_rotl8(x[6], 1u), m15, pre_lo, pre_hi, post_lo, post_hi, sinv);
    t[7] = cam_s1(x[7], m15, pre_lo, pre_hi, post_lo, post_hi, sinv);

#define CAM_XOR6(d, a, b, c, e, f, g)                                       \
    do {                                                                    \
        uint8x16_t t1_ = veorq_u8(veorq_u8((a), (b)), veorq_u8((c), (e)));  \
        (d) = veorq_u8(veorq_u8(t1_, (f)), (g));                            \
    } while (0)
#define CAM_XOR5(d, a, b, c, e, f)                                          \
    do {                                                                    \
        uint8x16_t t1_ = veorq_u8(veorq_u8((a), (b)), veorq_u8((c), (e)));  \
        (d) = veorq_u8(t1_, (f));                                           \
    } while (0)
    CAM_XOR6(y[0], t[0], t[2], t[3], t[5], t[6], t[7]);
    CAM_XOR6(y[1], t[0], t[1], t[3], t[4], t[6], t[7]);
    CAM_XOR6(y[2], t[0], t[1], t[2], t[4], t[5], t[7]);
    CAM_XOR6(y[3], t[1], t[2], t[3], t[4], t[5], t[6]);
    CAM_XOR5(y[4], t[0], t[1], t[5], t[6], t[7]);
    CAM_XOR5(y[5], t[1], t[2], t[4], t[6], t[7]);
    CAM_XOR5(y[6], t[2], t[3], t[4], t[5], t[7]);
    CAM_XOR5(y[7], t[0], t[3], t[4], t[5], t[6]);
#undef CAM_XOR6
#undef CAM_XOR5
}

/* FL: x1 = r[0..3], x2 = r[4..7]. */
static void cam_fl(uint8x16_t r[8], const uint8_t ke[8])
{
    uint8x16_t k1[4];
    uint8x16_t k2[4];
    uint8x16_t a[4];
    uint8x16_t b[4];
    int i;

    for (i = 0; i < 4; i++) {
        k1[i] = vdupq_n_u8(ke[i]);
        k2[i] = vdupq_n_u8(ke[4 + i]);
        a[i] = vandq_u8(r[i], k1[i]);
    }
    cam_rotl32_1(a, b);
    for (i = 0; i < 4; i++) {
        r[4 + i] = veorq_u8(r[4 + i], b[i]);
    }
    for (i = 0; i < 4; i++) {
        r[i] = veorq_u8(r[i], vorrq_u8(r[4 + i], k2[i]));
    }
}

static void cam_flinv(uint8x16_t r[8], const uint8_t ke[8])
{
    uint8x16_t k1[4];
    uint8x16_t k2[4];
    uint8x16_t a[4];
    uint8x16_t b[4];
    int i;

    for (i = 0; i < 4; i++) {
        k1[i] = vdupq_n_u8(ke[i]);
        k2[i] = vdupq_n_u8(ke[4 + i]);
        r[i] = veorq_u8(r[i], vorrq_u8(r[4 + i], k2[i]));
    }
    for (i = 0; i < 4; i++) {
        a[i] = vandq_u8(r[i], k1[i]);
    }
    cam_rotl32_1(a, b);
    for (i = 0; i < 4; i++) {
        r[4 + i] = veorq_u8(r[4 + i], b[i]);
    }
}

/* ------------------------------------------------------------------ */
/* One group of sixteen blocks                                         */
/* ------------------------------------------------------------------ */

/*
 * `rk` is the 64-bit big-endian schedule produced by
 * aead_camellia_expand_key(); `rounds` is 18 or 24.  The round structure is
 * RFC 3713 2.3: whitening, then rounds/6 groups of six F rounds with an FL
 * layer after every group but the last, then the final whitening.
 */
static void camellia16(uint8_t *out, const uint8_t *in, const uint8_t *rk,
                       unsigned rounds)
{
    uint8x16_t r[16];
    uint8x16_t y[8];
    uint8x16_t m15 = vdupq_n_u8(0x0fu);
    uint8x16_t sinv = vld1q_u8(cam_sigma_inv);
    uint8x16_t pre_lo = vld1q_u8(cam_pre_lo);
    uint8x16_t pre_hi = vld1q_u8(cam_pre_hi);
    uint8x16_t post_lo = vld1q_u8(cam_post_lo);
    uint8x16_t post_hi = vld1q_u8(cam_post_hi);
    unsigned g;
    unsigned i;
    unsigned gcount = rounds / 6u;
    unsigned j;

    for (j = 0; j < 16; j++) {
        r[j] = vld1q_u8(in + 16 * (size_t)j);
    }
    aead_arm_transpose16(r);

    /* d1 ^= kw1 (r0..r7), d2 ^= kw2 (r8..r15). */
    for (j = 0; j < 8; j++) {
        r[j]     = veorq_u8(r[j], vdupq_n_u8(rk[j]));
        r[8 + j] = veorq_u8(r[8 + j], vdupq_n_u8(rk[8 + j]));
    }

    for (g = 0; g < gcount; g++) {
        unsigned base = 2u + 8u * g;

        for (i = 0; i < 6u; i++) {
            const uint8_t *ke = rk + 8u * (base + i);
            if ((i & 1u) == 0u) {
                cam_f(&r[0], ke, y, m15, pre_lo, pre_hi, post_lo, post_hi, sinv);
                for (j = 0; j < 8; j++) {
                    r[8 + j] = veorq_u8(r[8 + j], y[j]);
                }
            } else {
                cam_f(&r[8], ke, y, m15, pre_lo, pre_hi, post_lo, post_hi, sinv);
                for (j = 0; j < 8; j++) {
                    r[j] = veorq_u8(r[j], y[j]);
                }
            }
        }
        if (g + 1u < gcount) {
            cam_fl(&r[0], rk + 8u * (base + 6u));
            cam_flinv(&r[8], rk + 8u * (base + 7u));
        }
    }

    /* d2 ^= kw3, d1 ^= kw4. */
    {
        unsigned fb = 8u * gcount;
        for (j = 0; j < 8; j++) {
            r[8 + j] = veorq_u8(
                r[8 + j], vdupq_n_u8((unsigned char)rk[8u * fb + (unsigned)j]));
            r[j] = veorq_u8(
                r[j], vdupq_n_u8((unsigned char)rk[8u * fb + 8u + (unsigned)j]));
        }
    }

    /* Store: out bytes 0..7 = d2, 8..15 = d1. */
    {
        uint8x16_t o[16];
        for (j = 0; j < 8; j++) {
            o[j] = r[8 + j];
            o[8 + j] = r[j];
        }
        aead_arm_transpose16(o);
        for (j = 0; j < 16; j++) {
            vst1q_u8(out + 16 * (size_t)j, o[j]);
        }
    }
}

/*
 * Process every whole group of sixteen blocks with the accelerated kernel and
 * return the number of blocks consumed.  `rk` is the encryption schedule
 * produced by aead_camellia_expand_key().
 */
size_t aead_camellia_neon_blocks(uint8_t *out, const uint8_t *in,
                                 size_t nblocks, const uint8_t *rk,
                                 unsigned rounds)
{
    size_t done = 0u;

    if (out == NULL || in == NULL || rk == NULL) {
        return 0u;
    }
    if (rounds != 18u && rounds != 24u) {
        return 0u;
    }
    while (nblocks - done >= 16u) {
        camellia16(out + 16u * done, in + 16u * done, rk, rounds);
        done += 16u;
    }
    return done;
}

#else /* !AEAD_ARM_CAMELLIA_CE */

size_t aead_camellia_neon_blocks(uint8_t *out, const uint8_t *in,
                                 size_t nblocks, const uint8_t *rk,
                                 unsigned rounds)
{
    (void)out;
    (void)in;
    (void)nblocks;
    (void)rk;
    (void)rounds;
    return 0u;
}

#endif /* AEAD_ARM_CAMELLIA_CE */
