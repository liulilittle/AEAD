/*
 * aead_arm_ghash_internal.h -- shared PMULL GF(2^128) primitives for the
 * AArch64 GHASH kernels.
 *
 * NOT installed and NOT part of the ABI.  ghash_pmull.c and gcm_ce.c both need
 * the reflected-domain multiply; keeping one copy means the two kernels cannot
 * drift apart, which matters because a wrong reduction still produces a
 * plausible-looking tag.
 *
 * Representation (see ghash_pmull.c for the full derivation):
 *   R(B)  = 16 bytes of B reversed          (bswap128)
 *   Hs    = R(H) * x mod f*
 *   X'new = mont(prod(X'old xor B', Hs))
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_ARM_GHASH_INTERNAL_H
#define AEAD_ARM_GHASH_INTERNAL_H

#include <stdint.h>

#if defined(__ARM_FEATURE_CRYPTO) && (__ARM_FEATURE_CRYPTO != 0)
#  include <arm_neon.h>
#  define AEAD_ARM_GHASH_INLINE 1
#else
#  define AEAD_ARM_GHASH_INLINE 0
#endif

#if AEAD_ARM_GHASH_INLINE

/* vrev64q_u8 reverses bytes inside each 64-bit lane only; a full 128-bit
 * reversal additionally needs the lane swap.  Forgetting the vextq_u64 gives
 * H*1 != H and a GHASH that is wrong in a way the clmul self-test cannot see. */
static inline uint8x16_t aead_arm_bswap128(uint8x16_t v)
{
    uint8x16_t r = vrev64q_u8(v);

    return vreinterpretq_u8_u64(vextq_u64(vreinterpretq_u64_u8(r),
                                          vreinterpretq_u64_u8(r), 1));
}

/* Written as lane extraction plus vcombine_u64 rather than a shuffle puzzle:
 * the carry direction of vextq_u64 is easy to get backwards (element 0 of
 * vextq_u64(a, b, 1) is a[1], not b[0]), and a wrong carry here still produces
 * a plausible GHASH.  GCC folds these into ext/shl/ushr. */
static inline uint64x2_t aead_arm_shl1_128(uint64x2_t v)
{
    uint64_t lo = vgetq_lane_u64(v, 0);
    uint64_t hi = vgetq_lane_u64(v, 1);

    return vcombine_u64(vcreate_u64(lo << 1),
                        vcreate_u64((hi << 1) | (lo >> 63)));
}

static inline uint64x2_t aead_arm_shr128_n(uint64x2_t v, int n)
{
    uint64_t lo = vgetq_lane_u64(v, 0);
    uint64_t hi = vgetq_lane_u64(v, 1);
    uint64_t olo = (lo >> n) | (hi << (64 - n));
    uint64_t ohi = hi >> n;

    return vcombine_u64(vcreate_u64(olo), vcreate_u64(ohi));
}

/* (lo, hi) = a * b as a 256-bit carry-less product. */
static inline void aead_arm_clmul128(uint64x2_t a, uint64x2_t b,
                                     uint64x2_t *lo, uint64x2_t *hi)
{
    poly128_t p00 = vmull_p64(vgetq_lane_u64(a, 0), vgetq_lane_u64(b, 0));
    poly128_t p11 = vmull_p64(vgetq_lane_u64(a, 1), vgetq_lane_u64(b, 1));
    poly128_t p01 = vmull_p64(vgetq_lane_u64(a, 0), vgetq_lane_u64(b, 1));
    poly128_t p10 = vmull_p64(vgetq_lane_u64(a, 1), vgetq_lane_u64(b, 0));
    uint64x2_t u00 = vreinterpretq_u64_p128(p00);
    uint64x2_t u11 = vreinterpretq_u64_p128(p11);
    uint64x2_t mid = veorq_u64(vreinterpretq_u64_p128(p01),
                               vreinterpretq_u64_p128(p10));

    /* lo.hi ^= mid.lo and hi.lo ^= mid.hi: both halves, or the top bits go. */
    *lo = veorq_u64(u00, vcombine_u64(vcreate_u64(0u),
                                      vcreate_u64(vgetq_lane_u64(mid, 0))));
    *hi = veorq_u64(u11, vcombine_u64(vcreate_u64(vgetq_lane_u64(mid, 1)),
                                      vcreate_u64(0u)));
}

/* Reflected Montgomery reduction: returns lo * x^-128 mod f*. */
static inline uint64x2_t aead_arm_mont_reduce(uint64x2_t lo, uint64x2_t hi)
{
    poly128_t pc = vmull_p64(vgetq_lane_u64(lo, 0),
                             (uint64_t)0xc200000000000000ull);
    uint64_t pc_lo = vgetq_lane_u64(vreinterpretq_u64_p128(pc), 0);
    uint64x2_t m = veorq_u64(lo, vcombine_u64(vcreate_u64(0u),
                                              vcreate_u64(pc_lo)));
    uint64x2_t r = veorq_u64(hi, m);

    r = veorq_u64(r, aead_arm_shr128_n(m, 1));
    r = veorq_u64(r, aead_arm_shr128_n(m, 2));
    return veorq_u64(r, aead_arm_shr128_n(m, 7));
}

/* Multiply by x modulo f*, in the reflected domain. */
static inline uint64x2_t aead_arm_hshift_x(uint64x2_t v)
{
    uint64x2_t c = vcombine_u64(vcreate_u64(1u),
                                vcreate_u64((uint64_t)0xc200000000000000ull));
    uint64x2_t mask = vdupq_n_u64((uint64_t)0u -
                                  (vgetq_lane_u64(v, 1) >> 63));

    return veorq_u64(aead_arm_shl1_128(v), vandq_u64(mask, c));
}

/* X' = mont(prod(X', Hs)); one GHASH multiply in the reflected domain. */
static inline uint8x16_t aead_arm_gmul_hs(uint8x16_t a, uint8x16_t hs)
{
    uint64x2_t lo;
    uint64x2_t hi;

    aead_arm_clmul128(vreinterpretq_u64_u8(a), vreinterpretq_u64_u8(hs),
                      &lo, &hi);
    return vreinterpretq_u8_u64(aead_arm_mont_reduce(lo, hi));
}

#endif /* AEAD_ARM_GHASH_INLINE */

#endif /* AEAD_ARM_GHASH_INTERNAL_H */
