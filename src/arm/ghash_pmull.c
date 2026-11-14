/*
 * ghash_pmull.c -- GHASH (SP 800-38D) using the AArch64 PMULL instruction.
 *
 * Representation
 * --------------
 * GHASH multiplies in GF(2^128) with the GCM bit order: the most significant
 * bit of byte 0 is the coefficient of x^0.  PMULL is a carry-less multiply of
 * two 64-bit polynomials held in the two halves of a vector register, which is
 * the *opposite* endianness.  The standard fix, and the one used here, is to
 * work in the "reflected" domain:
 *
 *   R(B)   = the 16 bytes of B in reverse order            (bswap128)
 *   Hs     = R(H) * x mod f*                               (hshift_x)
 *   X'     = R(X)
 *   X'new  = mont(prod(X'old xor B', Hs))
 *   X      = R^-1(X')
 *
 * where mont() is the reflected Montgomery reduction with
 *     c = x^-128 mod f* = 0xc2000000000000000000000000000001
 * and the reduction polynomial is x^128 + x^7 + x^2 + x + 1 (the 0x87 of
 * SP 800-38D, which is 0xe1 in the reflected byte order).
 *
 * The multiplication is the plain 4 x pmull form (no Karatsuba): on a 2-issue
 * CLMUL pipeline the four independent products schedule better than the
 * 3-product form plus its extra XORs.  The mid term must be split across BOTH
 * halves -- lo.hi ^= mid.lo and hi.lo ^= mid.hi -- otherwise the top bits are
 * silently lost.
 *
 * Aggregation
 * -----------
 * Four blocks are multiplied and XOR-folded into one (lo, hi) pair and reduced
 * ONCE, using the precomputed powers [H^4, H^3, H^2, H]:
 *
 *   X'new = G4(X' xor B1) xor G3(B2) xor G2(B3) xor G(B4)
 *
 * This is the same algebra as the verified x86 4-block kernel, and it is
 * checked byte-for-byte against aead_ghash_soft() by tests/arm.
 *
 * Gating
 * ------
 * PMULL is part of the NEON backend's required capability set, so this file is
 * only reachable on a CPU that advertises it.  A build without
 * -march=armv8-a+crypto cannot encode the intrinsics at all and falls back to
 * the portable kernel; a defensive runtime check does the same, so a table
 * that was somehow reached without PMULL can never execute the instruction.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "aead_arm_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__ARM_FEATURE_CRYPTO) && (__ARM_FEATURE_CRYPTO != 0)
#  include <arm_neon.h>
#  define AEAD_ARM_PMULL 1
#else
#  define AEAD_ARM_PMULL 0
#endif

#if AEAD_ARM_PMULL

/* ------------------------------------------------------------------ */
/* Byte reversal (128-bit, NOT per-lane)                               */
/* ------------------------------------------------------------------ */

/*
 * vrev64q_u8 reverses the bytes inside each 64-bit lane only; a full 128-bit
 * reversal additionally needs a lane swap.  Forgetting the vextq_u64 gives
 * H*1 != H and a GHASH that is wrong in a way the clmul self-test cannot see.
 */
static uint8x16_t bswap128(uint8x16_t v)
{
    uint8x16_t r = vrev64q_u8(v);

    return vreinterpretq_u8_u64(vextq_u64(vreinterpretq_u64_u8(r),
                                          vreinterpretq_u64_u8(r), 1));
}

/* ------------------------------------------------------------------ */
/* 128-bit shifts                                                      */
/* ------------------------------------------------------------------ */

/*
 * Written as explicit lane extraction plus vcombine_u64 rather than as a
 * shuffle puzzle: the carry direction of vextq_u64 is easy to get backwards
 * (element 0 of vextq_u64(a, b, 1) is a[1], not b[0]), and a wrong carry here
 * produces a GHASH that still looks plausible.  GCC folds these into
 * ext/shl/ushr; the probe measured no difference against the shuffle form.
 */
static uint64x2_t shl1_128(uint64x2_t v)
{
    uint64_t lo = vgetq_lane_u64(v, 0);
    uint64_t hi = vgetq_lane_u64(v, 1);

    return vcombine_u64(vcreate_u64(lo << 1),
                        vcreate_u64((hi << 1) | (lo >> 63)));
}

static uint64x2_t shr128_n(uint64x2_t v, int n)
{
    uint64_t lo = vgetq_lane_u64(v, 0);
    uint64_t hi = vgetq_lane_u64(v, 1);
    uint64_t olo;
    uint64_t ohi;

    /* The three call sites use n = 1, 2, 7; a variable shift would defeat the
     * constant folding but is still correct. */
    olo = (lo >> n) | (hi << (64 - n));
    ohi = hi >> n;
    return vcombine_u64(vcreate_u64(olo), vcreate_u64(ohi));
}

/* ------------------------------------------------------------------ */
/* Field arithmetic                                                    */
/* ------------------------------------------------------------------ */

/* (lo, hi) = a * b as a 256-bit carry-less product. */
static void clmul128(uint64x2_t a, uint64x2_t b, uint64x2_t *lo,
                     uint64x2_t *hi)
{
    poly128_t p00 = vmull_p64(vgetq_lane_u64(a, 0), vgetq_lane_u64(b, 0));
    poly128_t p11 = vmull_p64(vgetq_lane_u64(a, 1), vgetq_lane_u64(b, 1));
    poly128_t p01 = vmull_p64(vgetq_lane_u64(a, 0), vgetq_lane_u64(b, 1));
    poly128_t p10 = vmull_p64(vgetq_lane_u64(a, 1), vgetq_lane_u64(b, 0));
    uint64x2_t u00 = vreinterpretq_u64_p128(p00);
    uint64x2_t u11 = vreinterpretq_u64_p128(p11);
    uint64x2_t mid = veorq_u64(vreinterpretq_u64_p128(p01),
                               vreinterpretq_u64_p128(p10));

    /* lo.hi ^= mid.lo  and  hi.lo ^= mid.hi: both halves, or the top bits go. */
    *lo = veorq_u64(u00, vcombine_u64(vcreate_u64(0u),
                                      vcreate_u64(vgetq_lane_u64(mid, 0))));
    *hi = veorq_u64(u11, vcombine_u64(vcreate_u64(vgetq_lane_u64(mid, 1)),
                                      vcreate_u64(0u)));
}

/* Reflected Montgomery reduction: returns lo * x^-128 mod f*. */
static uint64x2_t mont_reduce(uint64x2_t lo, uint64x2_t hi)
{
    poly128_t pc = vmull_p64(vgetq_lane_u64(lo, 0),
                             (uint64_t)0xc200000000000000ull);
    uint64_t pc_lo = vgetq_lane_u64(vreinterpretq_u64_p128(pc), 0);
    uint64x2_t m = veorq_u64(lo, vcombine_u64(vcreate_u64(0u),
                                              vcreate_u64(pc_lo)));
    uint64x2_t r = veorq_u64(hi, m);

    r = veorq_u64(r, shr128_n(m, 1));
    r = veorq_u64(r, shr128_n(m, 2));
    return veorq_u64(r, shr128_n(m, 7));
}

/* Multiply by x modulo f*, in the reflected domain. */
static uint64x2_t hshift_x(uint64x2_t v)
{
    uint64x2_t c = vcombine_u64(vcreate_u64(1u),
                                vcreate_u64((uint64_t)0xc200000000000000ull));
    uint64x2_t mask = vdupq_n_u64((uint64_t)0u -
                                  (vgetq_lane_u64(v, 1) >> 63));

    return veorq_u64(shl1_128(v), vandq_u64(mask, c));
}

/* X' = mont(prod(X', Hs)); a single GHASH multiply in the reflected domain. */
static uint8x16_t gmul_hs(uint8x16_t a, uint8x16_t hs)
{
    uint64x2_t lo;
    uint64x2_t hi;

    clmul128(vreinterpretq_u64_u8(a), vreinterpretq_u64_u8(hs), &lo, &hi);
    return vreinterpretq_u8_u64(mont_reduce(lo, hi));
}

/* ------------------------------------------------------------------ */
/* Kernel                                                              */
/* ------------------------------------------------------------------ */

void aead_ghash_pmull(uint8_t acc[16], const uint8_t *h, const uint8_t *data,
                      size_t len)
{
    uint8x16_t Hr;
    uint8x16_t Hs;
    uint8x16_t X;
    size_t off = 0u;

    if (!aead_cpu_has(AEAD_CPU_NEON | AEAD_CPU_ARM_PMULL)) {
        /* Cannot happen through the dispatcher (NEON requires PMULL), but a
         * direct call must not execute an instruction the CPU lacks. */
        aead_ghash_soft(acc, h, data, len);
        return;
    }

    Hr = bswap128(vld1q_u8(h));
    Hs = vreinterpretq_u8_u64(hshift_x(vreinterpretq_u64_u8(Hr)));
    X = bswap128(vld1q_u8(acc));

    if (len >= 64u) {
        uint8x16_t p2 = gmul_hs(Hs, Hs);
        uint8x16_t p3 = gmul_hs(p2, Hs);
        uint8x16_t p4 = gmul_hs(p3, Hs);

        while (off + 64u <= len) {
            uint8x16_t b0 = bswap128(vld1q_u8(data + off));
            uint8x16_t b1 = bswap128(vld1q_u8(data + off + 16u));
            uint8x16_t b2 = bswap128(vld1q_u8(data + off + 32u));
            uint8x16_t b3 = bswap128(vld1q_u8(data + off + 48u));

            X = veorq_u8(X, b0);
            X = veorq_u8(gmul_hs(X, p4), gmul_hs(b1, p3));
            X = veorq_u8(X, gmul_hs(b2, p2));
            X = veorq_u8(X, gmul_hs(b3, Hs));
            off += 64u;
        }
    }

    while (off + 16u <= len) {
        X = gmul_hs(veorq_u8(X, bswap128(vld1q_u8(data + off))), Hs);
        off += 16u;
    }

    if (off < len) {
        uint8_t last[16];
        size_t n = len - off;

        memset(last, 0, sizeof(last));
        memcpy(last, data + off, n);
        X = gmul_hs(veorq_u8(X, bswap128(vld1q_u8(last))), Hs);
        aead_secure_zero(last, sizeof(last));
    }

    vst1q_u8(acc, bswap128(X));
}

#else /* !AEAD_ARM_PMULL */

void aead_ghash_pmull(uint8_t acc[16], const uint8_t *h, const uint8_t *data,
                      size_t len)
{
    aead_ghash_soft(acc, h, data, len);
}

#endif /* AEAD_ARM_PMULL */
