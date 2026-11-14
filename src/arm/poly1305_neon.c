/*
 * poly1305_neon.c -- Poly1305 (RFC 8439 section 2.5) using AArch64 Advanced
 * SIMD.
 *
 * Why this exists: the portable kernel computes the 5x5 limb convolution with
 * 25 scalar 64-bit multiplies per 16-byte block.  AArch64 NEON has a 32x32->64
 * widening multiply (UMULL/VMLAL) that produces TWO 64-bit products per
 * instruction, and a 26-bit limb times a 26-bit limb is only a 52-bit product,
 * so the whole convolution fits the 32-bit input form.
 *
 * How the 25 products become 20 vectorised + 5 scalar
 * ---------------------------------------------------
 * Grouping the convolution by the `h` index instead of by the output index:
 *
 *   h0 contributes (r0, r1, r2, r3, r4) to (d0, d1, d2, d3, d4)
 *   h1 contributes (s4, r0, r1, r2, r3)
 *   h2 contributes (s3, s4, r0, r1, r2)
 *   h3 contributes (s2, s3, s4, r0, r1)
 *   h4 contributes (s1, s2, s3, s4, r0)
 *
 * So with a 4-lane vector holding (d0, d1, d2, d3), each h_k is a broadcast
 * times a CONSTANT vector rv[k], and d4 is the only lane left over.  The five
 * rv[k] vectors depend only on r, which is fixed for the whole message, so they
 * are built once before the loop.  Per block that leaves
 *
 *   5 x vdupq_n_u32 (broadcast h_k)
 *  10 x vmlal_u32 / vmlal_high_u32   (20 products)
 *   5 x scalar UMULL                  (d4)
 *
 * instead of 25 scalar multiplies, and the vector multiply unit sees two
 * products per instruction with no serial dependency between them.
 *
 * Representation is deliberately IDENTICAL to poly1305_soft.c: 26-bit limbs, r
 * pre-clamped, h biased by 2^26 per limb, the 2^130 = 5 reduction, and the
 * final constant-time conditional subtraction of p.  Sharing the shape means the
 * two kernels cannot disagree about the field, which matters because a
 * Poly1305 that is wrong in the reduction still produces a plausible tag.
 *
 * Contract (mirrors aead_poly1305_fn): one-shot over `msg`, `len` bytes, `key`
 * is r || s (32 bytes), `msg` may be NULL when len == 0.
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "aead_arm_internal.h"
#include "../../include/aead/aead_common.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__ARM_FEATURE_CRYPTO) && (__ARM_FEATURE_CRYPTO != 0)
#  include <arm_neon.h>
#  define AEAD_ARM_P1305_NEON 1
#else
#  define AEAD_ARM_P1305_NEON 0
#endif

#if AEAD_ARM_P1305_NEON

#define P1305_MASK26 ((uint32_t)0x3ffffffu)

/*
 * AArch32 has no vmull_high_u32/vmlal_high_u32: those intrinsics were added in
 * AArch64 and have no ARMv7 equivalent.  The upper two lanes of a uint32x4_t
 * are simply the 64-bit half, so extract that with vget_high_u32() and use the
 * plain (low) forms.  The generated instructions are the same UMULL/VMLAL on
 * the upper half; only the spelling differs.
 *
 * Everything below is written in terms of these two helpers so the kernel body
 * stays byte-for-byte identical between the two ABIs.
 */
#if defined(__aarch64__)
#  define P1305_MULL_HIGH(a, b)      vmull_high_u32((a), (b))
#  define P1305_MLAL_HIGH(acc, a, b) vmlal_high_u32((acc), (a), (b))
#else
#  define P1305_MULL_HIGH(a, b) \
    vmull_u32(vget_high_u32(a), vget_high_u32(b))
#  define P1305_MLAL_HIGH(acc, a, b) \
    vmlal_u32((acc), vget_high_u32(a), vget_high_u32(b))
#endif

typedef struct p1305_neon_state {
    uint32_t  h[5];
    uint32_t  r[5];
    uint32_t  pad[4];
    /* The five constant operand vectors, built once from r. */
    uint32x4_t rv[5];
} p1305_neon_state;

static void p1305_neon_init(p1305_neon_state *st, const uint8_t key[32])
{
    uint32_t r0, r1, r2, r3, r4;
    uint32_t s1, s2, s3, s4;

    r0 = (aead_load_le32(key + 0)      ) & 0x3ffffffu;
    r1 = (aead_load_le32(key + 3) >> 2 ) & 0x3ffff03u;
    r2 = (aead_load_le32(key + 6) >> 4 ) & 0x3ffc0ffu;
    r3 = (aead_load_le32(key + 9) >> 6 ) & 0x3f03fffu;
    r4 = (aead_load_le32(key + 12) >> 8) & 0x00fffffu;

    st->r[0] = r0; st->r[1] = r1; st->r[2] = r2; st->r[3] = r3; st->r[4] = r4;
    st->h[0] = 0u; st->h[1] = 0u; st->h[2] = 0u; st->h[3] = 0u; st->h[4] = 0u;

    st->pad[0] = aead_load_le32(key + 16);
    st->pad[1] = aead_load_le32(key + 20);
    st->pad[2] = aead_load_le32(key + 24);
    st->pad[3] = aead_load_le32(key + 28);

    s1 = r1 * 5u; s2 = r2 * 5u; s3 = r3 * 5u; s4 = r4 * 5u;

    /* rv[k] holds, for output lanes (d0, d1, d2, d3), the multiplier that h_k
     * pairs with.  Read the table in the file comment: row k of the grouping. */
    {
        uint32_t t0[4], t1[4], t2[4], t3[4], t4[4];

        t0[0] = r0; t0[1] = r1; t0[2] = r2; t0[3] = r3;
        t1[0] = s4; t1[1] = r0; t1[2] = r1; t1[3] = r2;
        t2[0] = s3; t2[1] = s4; t2[2] = r0; t2[3] = r1;
        t3[0] = s2; t3[1] = s3; t3[2] = s4; t3[3] = r0;
        t4[0] = s1; t4[1] = s2; t4[2] = s3; t4[3] = s4;

        st->rv[0] = vld1q_u32(t0);
        st->rv[1] = vld1q_u32(t1);
        st->rv[2] = vld1q_u32(t2);
        st->rv[3] = vld1q_u32(t3);
        st->rv[4] = vld1q_u32(t4);
    }
}

/* One 16-byte block. */
static void p1305_neon_block(p1305_neon_state *st, const uint8_t m[16],
                             uint32_t hibit)
{
    uint32_t h0, h1, h2, h3, h4;
    uint32_t r0 = st->r[0], r1 = st->r[1], r2 = st->r[2], r3 = st->r[3],
             r4 = st->r[4];
    uint64x2_t dl, dh;
    uint64_t d0, d1, d2, d3, d4, c;
    uint32x4_t hv;

    h0 = st->h[0] + ((aead_load_le32(m + 0)      ) & 0x3ffffffu);
    h1 = st->h[1] + ((aead_load_le32(m + 3) >> 2 ) & 0x3ffffffu);
    h2 = st->h[2] + ((aead_load_le32(m + 6) >> 4 ) & 0x3ffffffu);
    h3 = st->h[3] + ((aead_load_le32(m + 9) >> 6 ) & 0x3ffffffu);
    h4 = st->h[4] + ((aead_load_le32(m + 12) >> 8 ) | hibit);

    /* (d0, d1, d2, d3) accumulated in two uint64x2_t: dl = (d0,d1),
     * dh = (d2,d3).  Each h_k is broadcast and multiplied by the constant
     * rv[k]; vmlal_high_u32 handles lanes 2..3 in the same instruction pair. */
    hv = vdupq_n_u32(h0);
    dl = vmull_u32(vget_low_u32(hv), vget_low_u32(st->rv[0]));
    dh = P1305_MULL_HIGH(hv, st->rv[0]);

    hv = vdupq_n_u32(h1);
    dl = vmlal_u32(dl, vget_low_u32(hv), vget_low_u32(st->rv[1]));
    dh = P1305_MLAL_HIGH(dh, hv, st->rv[1]);

    hv = vdupq_n_u32(h2);
    dl = vmlal_u32(dl, vget_low_u32(hv), vget_low_u32(st->rv[2]));
    dh = P1305_MLAL_HIGH(dh, hv, st->rv[2]);

    hv = vdupq_n_u32(h3);
    dl = vmlal_u32(dl, vget_low_u32(hv), vget_low_u32(st->rv[3]));
    dh = P1305_MLAL_HIGH(dh, hv, st->rv[3]);

    hv = vdupq_n_u32(h4);
    dl = vmlal_u32(dl, vget_low_u32(hv), vget_low_u32(st->rv[4]));
    dh = P1305_MLAL_HIGH(dh, hv, st->rv[4]);

    d0 = vgetq_lane_u64(dl, 0);
    d1 = vgetq_lane_u64(dl, 1);
    d2 = vgetq_lane_u64(dh, 0);
    d3 = vgetq_lane_u64(dh, 1);

    /* d4 is the leftover lane: h0*r4 + h1*r3 + h2*r2 + h3*r1 + h4*r0. */
    d4 = (uint64_t)h0 * r4 + (uint64_t)h1 * r3 + (uint64_t)h2 * r2 +
         (uint64_t)h3 * r1 + (uint64_t)h4 * r0;

    c = d0 >> 26; d0 &= P1305_MASK26;
    d1 += c;
    c = d1 >> 26; d1 &= P1305_MASK26;
    d2 += c;
    c = d2 >> 26; d2 &= P1305_MASK26;
    d3 += c;
    c = d3 >> 26; d3 &= P1305_MASK26;
    d4 += c;
    c = d4 >> 26; d4 &= P1305_MASK26;
    d0 += c * 5u;
    c = d0 >> 26; d0 &= P1305_MASK26;
    d1 += c;

    st->h[0] = (uint32_t)d0;
    st->h[1] = (uint32_t)d1;
    st->h[2] = (uint32_t)d2;
    st->h[3] = (uint32_t)d3;
    st->h[4] = (uint32_t)d4;
}

void aead_poly1305_neon(uint8_t tag[16], const uint8_t key[32],
                        const uint8_t *msg, size_t len)
{
    p1305_neon_state st;
    uint8_t block[16];
    size_t off = 0u;
    uint32_t h0, h1, h2, h3, h4, c;
    uint32_t f0, f1, f2, f3;

    if (!aead_cpu_has(AEAD_CPU_NEON)) {
        aead_poly1305_soft(tag, key, msg, len);
        return;
    }

    p1305_neon_init(&st, key);

    while (len - off >= 16u) {
        p1305_neon_block(&st, msg + off, 1u << 24);
        off += 16u;
    }
    if (off < len) {
        size_t n = len - off;
        size_t i;

        memset(block, 0, sizeof(block));
        for (i = 0u; i < n; i++) {
            block[i] = msg[off + i];
        }
        block[n] = 1u;              /* the padding bit lives in the data */
        p1305_neon_block(&st, block, 0u);
        aead_secure_zero(block, sizeof(block));
    }

    /* Fully carry h, then the constant-time conditional subtraction of p. */
    h0 = st.h[0]; h1 = st.h[1]; h2 = st.h[2]; h3 = st.h[3]; h4 = st.h[4];

    c = h1 >> 26; h1 &= P1305_MASK26; h2 += c;
    c = h2 >> 26; h2 &= P1305_MASK26; h3 += c;
    c = h3 >> 26; h3 &= P1305_MASK26; h4 += c;
    c = h4 >> 26; h4 &= P1305_MASK26; h0 += c * 5u;
    c = h0 >> 26; h0 &= P1305_MASK26; h1 += c;

    {
        uint32_t g0 = h0 + 5u, g1 = h1, g2 = h2, g3 = h3, g4 = h4;
        uint32_t mask;

        c = g0 >> 26; g0 &= P1305_MASK26; g1 += c;
        c = g1 >> 26; g1 &= P1305_MASK26; g2 += c;
        c = g2 >> 26; g2 &= P1305_MASK26; g3 += c;
        c = g3 >> 26; g3 &= P1305_MASK26; g4 += c;
        g4 -= (1u << 26);           /* sign test: negative means h < p */

        mask = (g4 >> 31) - 1u;     /* all ones when h >= p */
        g0 &= mask; g1 &= mask; g2 &= mask; g3 &= mask;
        g4 &= P1305_MASK26 & mask;
        mask = ~mask;

        h0 = (h0 & mask) | g0;
        h1 = (h1 & mask) | g1;
        h2 = (h2 & mask) | g2;
        h3 = (h3 & mask) | g3;
        h4 = (h4 & mask) | g4;
    }

    /* Pack the 26-bit limbs back to four 32-bit words. */
    f0 = (h0      ) | (h1 << 26);
    f1 = (h1 >> 6 ) | (h2 << 20);
    f2 = (h2 >> 12) | (h3 << 14);
    f3 = (h3 >> 18) | (h4 << 8 );

    /* tag = (h + s) mod 2^128 */
    {
        uint64_t t0 = (uint64_t)f0 + st.pad[0];
        uint64_t t1 = (uint64_t)f1 + st.pad[1] + (t0 >> 32);
        uint64_t t2 = (uint64_t)f2 + st.pad[2] + (t1 >> 32);
        uint64_t t3 = (uint64_t)f3 + st.pad[3] + (t2 >> 32);

        aead_store_le32(tag + 0,  (uint32_t)t0);
        aead_store_le32(tag + 4,  (uint32_t)t1);
        aead_store_le32(tag + 8,  (uint32_t)t2);
        aead_store_le32(tag + 12, (uint32_t)t3);
    }

    aead_secure_zero(&st, sizeof(st));
}

#else /* no crypto extension in this translation unit */

void aead_poly1305_neon(uint8_t tag[16], const uint8_t key[32],
                        const uint8_t *msg, size_t len)
{
    aead_poly1305_soft(tag, key, msg, len);
}

#endif /* __ARM_FEATURE_CRYPTO */
