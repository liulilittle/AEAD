/*
 * aead_arm_byteslice.h -- shared AArch64 / AArch32 NEON primitives for the
 * bytesliced kernels (aria_neon.c, camellia_neon.c, seed_neon.c).
 *
 * Two things differ between the ABIs and are abstracted here:
 *
 *   1. The 128-bit byte gather.  AArch64 has vqtbl1q_u8 (a 16-byte VTBL);
 *      AArch32 has only the 64-bit vtbl1/vtbl2/vtbl3/vtbl4, so the same
 *      gather is assembled from two vtbl2_u8 halves and a vcombine_u8.
 *
 *   2. The 16x16 byte transpose.  It is the four-stage vzip butterfly plus the
 *      output register permutation {0,8,4,12,1,9,5,13,2,10,6,14,3,11,7,15}.
 *      AArch64 has vzip1q and vzip2q; AArch32 has vzipq (8/16/32-bit) and no
 *      64-bit form, so the 64-bit stage is built from vcombine_u64.
 *
 * NOT installed and NOT part of the ABI.  Only the *_neon.c / *_ce.c
 * translation units include it, and only under __ARM_FEATURE_CRYPTO.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_ARM_BYTESLICE_H
#define AEAD_ARM_BYTESLICE_H

#include <arm_neon.h>

#include <stdint.h>

/* 128-bit gather: out[i] = tbl[idx[i]] for idx[i] < 16, else 0. */
static inline uint8x16_t aead_arm_tbl1q(uint8x16_t tbl, uint8x16_t idx)
{
#if defined(__aarch64__)
    return vqtbl1q_u8(tbl, idx);
#else
    uint8x8x2_t t;

    t.val[0] = vget_low_u8(tbl);
    t.val[1] = vget_high_u8(tbl);
    return vcombine_u8(vtbl2_u8(t, vget_low_u8(idx)),
                       vtbl2_u8(t, vget_high_u8(idx)));
#endif
}

/* Interleave the low halves of `a` and `b` into *lo and the high halves into
 * *hi (the two halves of one vzip). */
static inline void aead_arm_zip8(uint8x16_t a, uint8x16_t b,
                                 uint8x16_t *lo, uint8x16_t *hi)
{
#if defined(__aarch64__)
    *lo = vzip1q_u8(a, b);
    *hi = vzip2q_u8(a, b);
#else
    uint8x16x2_t z = vzipq_u8(a, b);
    *lo = z.val[0];
    *hi = z.val[1];
#endif
}

static inline void aead_arm_zip16(uint8x16_t a, uint8x16_t b,
                                  uint8x16_t *lo, uint8x16_t *hi)
{
#if defined(__aarch64__)
    *lo = vreinterpretq_u8_u16(
        vzip1q_u16(vreinterpretq_u16_u8(a), vreinterpretq_u16_u8(b)));
    *hi = vreinterpretq_u8_u16(
        vzip2q_u16(vreinterpretq_u16_u8(a), vreinterpretq_u16_u8(b)));
#else
    uint16x8x2_t z = vzipq_u16(vreinterpretq_u16_u8(a), vreinterpretq_u16_u8(b));
    *lo = vreinterpretq_u8_u16(z.val[0]);
    *hi = vreinterpretq_u8_u16(z.val[1]);
#endif
}

static inline void aead_arm_zip32(uint8x16_t a, uint8x16_t b,
                                  uint8x16_t *lo, uint8x16_t *hi)
{
#if defined(__aarch64__)
    *lo = vreinterpretq_u8_u32(
        vzip1q_u32(vreinterpretq_u32_u8(a), vreinterpretq_u32_u8(b)));
    *hi = vreinterpretq_u8_u32(
        vzip2q_u32(vreinterpretq_u32_u8(a), vreinterpretq_u32_u8(b)));
#else
    uint32x4x2_t z = vzipq_u32(vreinterpretq_u32_u8(a), vreinterpretq_u32_u8(b));
    *lo = vreinterpretq_u8_u32(z.val[0]);
    *hi = vreinterpretq_u8_u32(z.val[1]);
#endif
}

static inline void aead_arm_zip64(uint8x16_t a, uint8x16_t b,
                                  uint8x16_t *lo, uint8x16_t *hi)
{
#if defined(__aarch64__)
    *lo = vreinterpretq_u8_u64(
        vzip1q_u64(vreinterpretq_u64_u8(a), vreinterpretq_u64_u8(b)));
    *hi = vreinterpretq_u8_u64(
        vzip2q_u64(vreinterpretq_u64_u8(a), vreinterpretq_u64_u8(b)));
#else
    *lo = vreinterpretq_u8_u64(
        vcombine_u64(vget_low_u64(vreinterpretq_u64_u8(a)),
                     vget_low_u64(vreinterpretq_u64_u8(b))));
    *hi = vreinterpretq_u8_u64(
        vcombine_u64(vget_high_u64(vreinterpretq_u64_u8(a)),
                     vget_high_u64(vreinterpretq_u64_u8(b))));
#endif
}

/* Block-major <-> bytesliced.  In register i = block i; out register j holds
 * byte j of every block, i.e. out[j][i] == in[i][j]. */
static inline void aead_arm_transpose16(uint8x16_t r[16])
{
    uint8x16_t t[16];
    int i;
    int j;

    for (i = 0; i < 16; i += 2) {
        aead_arm_zip8(r[i], r[i + 1], &t[i], &t[i + 1]);
    }
    for (i = 0; i < 14; i += 4) {
        aead_arm_zip16(t[i], t[i + 2], &r[i], &r[i + 1]);
        aead_arm_zip16(t[i + 1], t[i + 3], &r[i + 2], &r[i + 3]);
    }
    for (i = 0; i < 16; i += 8) {
        for (j = 0; j < 4; j++) {
            aead_arm_zip32(r[i + j], r[i + 4 + j], &t[i + j], &t[i + 4 + j]);
        }
        for (j = 0; j < 8; j++) {
            r[i + j] = t[i + j];
        }
    }
    for (j = 0; j < 8; j++) {
        aead_arm_zip64(r[j], r[8 + j], &t[j], &t[8 + j]);
    }
    {
        static const unsigned char perm[16] = {
            0, 8, 4, 12, 1, 9, 5, 13, 2, 10, 6, 14, 3, 11, 7, 15
        };
        for (j = 0; j < 16; j++) {
            r[j] = t[perm[j]];
        }
    }
}

#endif /* AEAD_ARM_BYTESLICE_H */
