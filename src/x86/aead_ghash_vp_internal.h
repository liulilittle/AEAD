/*
 * aead_ghash_vp_internal.h -- shared VPCLMULQDQ GHASH building blocks.
 *
 * Both the standalone GHASH kernel (ghash_vpclmul.c) and the fused AES-GCM
 * kernel (gcm_vaes512.c) need the same reflected-domain Montgomery multiply,
 * the same 4-lane accumulator, and the same 256-bit reduction.  Defining them
 * once here as static inline keeps a single authoritative copy: a GHASH bug
 * fixed here is fixed for both users, and there is no second implementation to
 * drift.
 *
 * Everything operates in the "reflected" domain: operands are byte-reversed
 * 128-bit blocks, and R(a*b) denotes the product in that domain.  The final
 * Montgomery reduction uses c = x^-128 mod f with f = x^128 + x^7 + x^2 + x + 1
 * (SP 800-38D 6.3), matching the portable kernel byte for byte.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_GHASH_VP_INTERNAL_H
#define AEAD_GHASH_VP_INTERNAL_H

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>

/* Reverse the byte order of one 128-bit block (the R() map). */
static inline __m128i aead_gv_rev128(__m128i v)
{
    return _mm_shuffle_epi8(
        v, _mm_setr_epi8(15, 14, 13, 12, 11, 10, 9, 8,
                         7, 6, 5, 4, 3, 2, 1, 0));
}

static inline __m128i aead_gv_shl128(__m128i v, int n)
{
    return _mm_or_si128(_mm_slli_epi64(v, n),
                        _mm_srli_epi64(_mm_slli_si128(v, 8), 64 - n));
}

static inline __m128i aead_gv_shr128(__m128i v, int n)
{
    return _mm_or_si128(_mm_srli_epi64(v, n),
                        _mm_slli_epi64(_mm_srli_si128(v, 8), 64 - n));
}

/* (lo,hi) <<= 1 over the 256-bit value hi*2^128 + lo. */
static inline void aead_gv_shl1_256(__m128i *lo, __m128i *hi)
{
    __m128i l = *lo;
    __m128i h = *hi;
    __m128i carry = _mm_srli_epi64(_mm_srli_si128(l, 8), 63);

    *lo = aead_gv_shl128(l, 1);
    *hi = _mm_or_si128(aead_gv_shl128(h, 1), carry);
}

/* Montgomery reduction with c = x^-128 mod f*. */
static inline __m128i aead_gv_mont_reduce(__m128i lo, __m128i hi)
{
    const __m128i chi = _mm_set_epi64x(0, (long long)0xc200000000000000ULL);
    __m128i p = _mm_clmulepi64_si128(lo, chi, 0x00);
    __m128i m = _mm_xor_si128(lo, _mm_slli_si128(p, 8));
    __m128i s1 = aead_gv_shr128(m, 1);
    __m128i s2 = aead_gv_shr128(m, 2);
    __m128i s7 = aead_gv_shr128(m, 7);

    /* Combine the three shifts pairwise before XORing into the high half: the
     * shifts are independent, so this halves the dependency chain compared with
     * folding them one at a time into r. */
    return _mm_xor_si128(_mm_xor_si128(hi, m),
                         _mm_xor_si128(_mm_xor_si128(s1, s2), s7));
}

/* Product of two reflected-domain operands, fully reduced: R(a*b). */
static inline __m128i aead_gv_gmul_rev(__m128i a, __m128i b)
{
    __m128i p00 = _mm_clmulepi64_si128(a, b, 0x00);
    __m128i p11 = _mm_clmulepi64_si128(a, b, 0x11);
    __m128i p01 = _mm_clmulepi64_si128(a, b, 0x01);
    __m128i p10 = _mm_clmulepi64_si128(a, b, 0x10);
    __m128i mid = _mm_xor_si128(p01, p10);
    __m128i lo = _mm_xor_si128(p00, _mm_slli_si128(mid, 8));
    __m128i hi = _mm_xor_si128(p11, _mm_srli_si128(mid, 8));

    aead_gv_shl1_256(&lo, &hi);
    return aead_gv_mont_reduce(lo, hi);
}

/* Byte-reverse each 16-byte lane of a zmm.  The mask is built from the
 * 128-bit form and broadcast, so the byte order of the set_epi8 argument list
 * cannot be got wrong. */
static inline __m512i aead_gv_rev512(__m512i v)
{
    const __m128i m = _mm_setr_epi8(15, 14, 13, 12, 11, 10, 9, 8,
                                    7, 6, 5, 4, 3, 2, 1, 0);

    return _mm512_shuffle_epi8(v, _mm512_broadcast_i32x4(m));
}

/* XOR the four 128-bit lanes of `v` together.
 *
 * Tree reduction: (lane0 ^ lane1) ^ (lane2 ^ lane3).  The linear form
 * (r ^= lane1; r ^= lane2; r ^= lane3) serialises three dependent XORs after the
 * extracts; this form has depth two.  GHASH calls this twice per reduction, and
 * the reduction is the serial bottleneck, so the shorter chain is worth it.
 *
 * A vextracti64x4-based variant measured faster in isolation (1.74 vs 2.80
 * cycles) but made the real GHASH kernel 40% SLOWER (0.140 vs 0.103 cpb),
 * presumably by changing register allocation around the loop.  Isolated
 * microbenchmarks do not predict whole-kernel behaviour here; keep this form. */
static inline __m128i aead_gv_fold4(__m512i v)
{
    __m128i a = _mm_xor_si128(_mm512_extracti32x4_epi32(v, 0),
                              _mm512_extracti32x4_epi32(v, 1));
    __m128i b = _mm_xor_si128(_mm512_extracti32x4_epi32(v, 2),
                              _mm512_extracti32x4_epi32(v, 3));

    return _mm_xor_si128(a, b);
}

/* Accumulate the four 256-bit products of one zmm group into three running
 * sums.
 *
 * The natural form keeps two accumulators (lo,hi) and folds the cross terms
 * (p01 ^ p10) into them on every group: that costs one xor, two byte shifts and
 * two more xors per group.  Because CLMUL is linear over XOR, the cross-term
 * sum can instead be accumulated raw and folded **once** at the end, which is
 * what this form does: four CLMULs plus four XORs per group, with the two
 * `bslli`/`bsrli` shifts paid once per reduction instead of once per group.
 * On the 32-block group that removes 24 shifts and XORs per 512 bytes.
 *
 * A Karatsuba form (3 CLMULs) was measured on Zen 4 and came out SLOWER
 * (GHASH 0.145 -> 0.152 cpb): the extra shuffles and xors cost more than the
 * saved CLMUL because VPCLMULQDQ throughput is not the bottleneck here. */
static inline void aead_gv_accum4(__m512i b, __m512i hpow,
                                  __m512i *p00a, __m512i *p11a,
                                  __m512i *mida)
{
    *p00a = _mm512_xor_si512(*p00a,
                             _mm512_clmulepi64_epi128(b, hpow, 0x00));
    *p11a = _mm512_xor_si512(*p11a,
                             _mm512_clmulepi64_epi128(b, hpow, 0x11));
    *mida = _mm512_xor_si512(
        *mida,
        _mm512_xor_si512(_mm512_clmulepi64_epi128(b, hpow, 0x01),
                         _mm512_clmulepi64_epi128(b, hpow, 0x10)));
}

/* Reduce the three accumulated sums to one reflected 128-bit block. */
static inline __m128i aead_gv_finish256(__m512i p00a, __m512i p11a,
                                        __m512i mida)
{
    __m512i lo = _mm512_xor_si512(p00a, _mm512_bslli_epi128(mida, 8));
    __m512i hi = _mm512_xor_si512(p11a, _mm512_bsrli_epi128(mida, 8));
    __m128i l = aead_gv_fold4(lo);
    __m128i h = aead_gv_fold4(hi);

    aead_gv_shl1_256(&l, &h);
    return aead_gv_mont_reduce(l, h);
}

/*
 * Precomputed lane powers for the 16-block group.
 *
 * Lane l must carry the H power for the l-th block of the group.  The group
 * [B0..B15] therefore needs H^16 in lane 0 down to H^1 in lane 15, split
 * across four zmm registers:
 *   p_c = [H^16 H^15 H^14 H^13]   p_d = [H^12 H^11 H^10 H^9]
 *   p_a = [H^8  H^7  H^6  H^5 ]   p_b = [H^4  H^3  H^2  H^1]
 */
/*
 * MSVC C4324 ("structure was padded due to alignment specifier") is expected
 * here and is not a defect: __m512i members require 64-byte alignment, so the
 * padding is exactly what the type demands.  The warning is suppressed only
 * around these two declarations so that accidental padding elsewhere in the
 * translation unit is still reported.
 */
#if defined(_MSC_VER)
#  pragma warning(push)
#  pragma warning(disable: 4324)
#endif

typedef struct aead_gv_powers {
    __m128i hr;        /* R(H) */
    __m512i p_a;
    __m512i p_b;
    __m512i p_c;
    __m512i p_d;
} aead_gv_powers;

/* Squaring-tree initialisation of the H^j table from the hash key H. */
static inline void aead_gv_powers_init(aead_gv_powers *pw,
                                       const uint8_t h[16])
{
    /*
     * The powers are built as a squaring tree, not a serial chain:
     *   P[j] = H^j,  P[2j] = P[j]^2,  P[2j+1] = P[2j]*P[1].
     * The serial form is a 15-deep dependency chain; the tree is 5 deep, so the
     * 15 multiplications pipeline instead of serialising.  Same values, same
     * order, byte-identical output.
     */
    __m128i p1 = aead_gv_rev128(
        _mm_loadu_si128((const __m128i *)(const void *)h));
    __m128i p2 = aead_gv_gmul_rev(p1, p1);
    __m128i p3 = aead_gv_gmul_rev(p2, p1);
    __m128i p4 = aead_gv_gmul_rev(p2, p2);
    __m128i p5 = aead_gv_gmul_rev(p4, p1);
    __m128i p6 = aead_gv_gmul_rev(p3, p3);
    __m128i p7 = aead_gv_gmul_rev(p6, p1);
    __m128i p8 = aead_gv_gmul_rev(p4, p4);
    __m128i p9 = aead_gv_gmul_rev(p8, p1);
    __m128i p10 = aead_gv_gmul_rev(p5, p5);
    __m128i p11 = aead_gv_gmul_rev(p10, p1);
    __m128i p12 = aead_gv_gmul_rev(p6, p6);
    __m128i p13 = aead_gv_gmul_rev(p12, p1);
    __m128i p14 = aead_gv_gmul_rev(p7, p7);
    __m128i p15 = aead_gv_gmul_rev(p14, p1);
    __m128i p16 = aead_gv_gmul_rev(p8, p8);

    pw->hr = p1;
    pw->p_a = _mm512_inserti32x4(_mm512_inserti32x4(
                  _mm512_inserti32x4(_mm512_castsi128_si512(p8), p7, 1),
                  p6, 2), p5, 3);
    pw->p_b = _mm512_inserti32x4(_mm512_inserti32x4(
                  _mm512_inserti32x4(_mm512_castsi128_si512(p4), p3, 1),
                  p2, 2), p1, 3);
    pw->p_c = _mm512_inserti32x4(_mm512_inserti32x4(
                  _mm512_inserti32x4(_mm512_castsi128_si512(p16), p15, 1),
                  p14, 2), p13, 3);
    pw->p_d = _mm512_inserti32x4(_mm512_inserti32x4(
                  _mm512_inserti32x4(_mm512_castsi128_si512(p12), p11, 1),
                  p10, 2), p9, 3);
}

/*
 * Fold 16 ciphertext blocks (256 bytes, already reflected into b0..b3) into the
 * running accumulator `x`.  `b0` must already carry the accumulator in lane 0:
 * the caller does `rev512(load) ^ x` so that X is injected exactly once.
 */
static inline __m128i aead_gv_fold16(const aead_gv_powers *pw, __m128i x,
                                     __m512i b0, __m512i b1,
                                     __m512i b2, __m512i b3)
{
    __m512i p00 = _mm512_setzero_si512();
    __m512i p11 = _mm512_setzero_si512();
    __m512i mid = _mm512_setzero_si512();

    aead_gv_accum4(_mm512_xor_si512(b0, _mm512_castsi128_si512(x)),
                   pw->p_c, &p00, &p11, &mid);
    aead_gv_accum4(b1, pw->p_d, &p00, &p11, &mid);
    aead_gv_accum4(b2, pw->p_a, &p00, &p11, &mid);
    aead_gv_accum4(b3, pw->p_b, &p00, &p11, &mid);
    return aead_gv_finish256(p00, p11, mid);
}

/* Fold 8 reflected ciphertext blocks (128 bytes) into `x`. */
static inline __m128i aead_gv_fold8(const aead_gv_powers *pw, __m128i x,
                                    __m512i b0, __m512i b1)
{
    __m512i p00 = _mm512_setzero_si512();
    __m512i p11 = _mm512_setzero_si512();
    __m512i mid = _mm512_setzero_si512();

    aead_gv_accum4(_mm512_xor_si512(b0, _mm512_castsi128_si512(x)),
                   pw->p_a, &p00, &p11, &mid);
    aead_gv_accum4(b1, pw->p_b, &p00, &p11, &mid);
    return aead_gv_finish256(p00, p11, mid);
}

/*
 * Lane powers for a 32-block (512-byte) group: eight zmm registers covering
 * H^32 down to H^1.  `lane[k]` holds the four powers for zmm register k, with
 * lane 0 of register 0 carrying H^32 and lane 3 of register 7 carrying H^1.
 *
 * A 32-block group halves the number of GHASH reductions compared with the
 * 16-block group, and the reduction (not the CLMULs) is the serial bottleneck.
 * It costs eight registers of powers, which still fits: the fused kernel then
 * needs 8 AES registers + 8 power registers = 16 live zmm, well inside the 32
 * architectural registers, so nothing spills.
 */
typedef struct aead_gv_powers32 {
    __m128i hr;
    __m512i lane[8];
} aead_gv_powers32;

#if defined(_MSC_VER)
#  pragma warning(pop)
#endif

/* Squaring-tree initialisation of the H^j table (see aead_gv_powers_init). */
static inline void aead_gv_powers32_init(aead_gv_powers32 *pw,
                                          const uint8_t h[16])
{
    /*
     * Squaring tree (see aead_gv_powers_init): P[j] = H^j,
     * P[2j] = P[j]^2, P[2j+1] = P[2j]*P[1].  The serial form is a 31-deep
     * chain; the tree is 6 deep, so the 31 multiplications pipeline.
     */
    __m128i p1 = aead_gv_rev128(
        _mm_loadu_si128((const __m128i *)(const void *)h));
    __m128i p2 = aead_gv_gmul_rev(p1, p1);
    __m128i p3 = aead_gv_gmul_rev(p2, p1);
    __m128i p4 = aead_gv_gmul_rev(p2, p2);
    __m128i p5 = aead_gv_gmul_rev(p4, p1);
    __m128i p6 = aead_gv_gmul_rev(p3, p3);
    __m128i p7 = aead_gv_gmul_rev(p6, p1);
    __m128i p8 = aead_gv_gmul_rev(p4, p4);
    __m128i p9 = aead_gv_gmul_rev(p8, p1);
    __m128i p10 = aead_gv_gmul_rev(p5, p5);
    __m128i p11 = aead_gv_gmul_rev(p10, p1);
    __m128i p12 = aead_gv_gmul_rev(p6, p6);
    __m128i p13 = aead_gv_gmul_rev(p12, p1);
    __m128i p14 = aead_gv_gmul_rev(p7, p7);
    __m128i p15 = aead_gv_gmul_rev(p14, p1);
    __m128i p16 = aead_gv_gmul_rev(p8, p8);
    __m128i p17 = aead_gv_gmul_rev(p16, p1);
    __m128i p18 = aead_gv_gmul_rev(p9, p9);
    __m128i p19 = aead_gv_gmul_rev(p18, p1);
    __m128i p20 = aead_gv_gmul_rev(p10, p10);
    __m128i p21 = aead_gv_gmul_rev(p20, p1);
    __m128i p22 = aead_gv_gmul_rev(p11, p11);
    __m128i p23 = aead_gv_gmul_rev(p22, p1);
    __m128i p24 = aead_gv_gmul_rev(p12, p12);
    __m128i p25 = aead_gv_gmul_rev(p24, p1);
    __m128i p26 = aead_gv_gmul_rev(p13, p13);
    __m128i p27 = aead_gv_gmul_rev(p26, p1);
    __m128i p28 = aead_gv_gmul_rev(p14, p14);
    __m128i p29 = aead_gv_gmul_rev(p28, p1);
    __m128i p30 = aead_gv_gmul_rev(p15, p15);
    __m128i p31 = aead_gv_gmul_rev(p30, p1);
    __m128i p32 = aead_gv_gmul_rev(p16, p16);

    pw->hr = p1;
    pw->lane[0] = _mm512_inserti32x4(_mm512_inserti32x4(
                      _mm512_inserti32x4(_mm512_castsi128_si512(p32), p31, 1),
                      p30, 2), p29, 3);
    pw->lane[1] = _mm512_inserti32x4(_mm512_inserti32x4(
                      _mm512_inserti32x4(_mm512_castsi128_si512(p28), p27, 1),
                      p26, 2), p25, 3);
    pw->lane[2] = _mm512_inserti32x4(_mm512_inserti32x4(
                      _mm512_inserti32x4(_mm512_castsi128_si512(p24), p23, 1),
                      p22, 2), p21, 3);
    pw->lane[3] = _mm512_inserti32x4(_mm512_inserti32x4(
                      _mm512_inserti32x4(_mm512_castsi128_si512(p20), p19, 1),
                      p18, 2), p17, 3);
    pw->lane[4] = _mm512_inserti32x4(_mm512_inserti32x4(
                      _mm512_inserti32x4(_mm512_castsi128_si512(p16), p15, 1),
                      p14, 2), p13, 3);
    pw->lane[5] = _mm512_inserti32x4(_mm512_inserti32x4(
                      _mm512_inserti32x4(_mm512_castsi128_si512(p12), p11, 1),
                      p10, 2), p9, 3);
    pw->lane[6] = _mm512_inserti32x4(_mm512_inserti32x4(
                      _mm512_inserti32x4(_mm512_castsi128_si512(p8), p7, 1),
                      p6, 2), p5, 3);
    pw->lane[7] = _mm512_inserti32x4(_mm512_inserti32x4(
                      _mm512_inserti32x4(_mm512_castsi128_si512(p4), p3, 1),
                      p2, 2), p1, 3);
}

/* Fold 32 reflected ciphertext blocks (512 bytes) into `x`.  `b[k]` is AES
 * register k; the accumulator must be XORed into lane 0 of b[0] by the caller
 * so X is injected exactly once.
 *
 * The power table is passed as a pointer and dereferenced per CLMUL.  On this
 * host that is not a pessimisation: VPCLMULQDQ takes a memory operand, so each
 * power register costs a load instead of occupying one of the 32 architectural
 * zmm registers for the whole loop.  Holding all eight in registers pushes the
 * live count past 32 and makes gcc spill 8-9 zmm values per iteration; letting
 * them live in memory measured faster. */
static inline __m128i aead_gv_fold32(const aead_gv_powers32 *pw, __m128i x,
                                     __m512i b0, __m512i b1, __m512i b2,
                                     __m512i b3, __m512i b4, __m512i b5,
                                     __m512i b6, __m512i b7)
{
    __m512i p00 = _mm512_setzero_si512();
    __m512i p11 = _mm512_setzero_si512();
    __m512i mid = _mm512_setzero_si512();

    aead_gv_accum4(_mm512_xor_si512(b0, _mm512_castsi128_si512(x)),
                   pw->lane[0], &p00, &p11, &mid);
    aead_gv_accum4(b1, pw->lane[1], &p00, &p11, &mid);
    aead_gv_accum4(b2, pw->lane[2], &p00, &p11, &mid);
    aead_gv_accum4(b3, pw->lane[3], &p00, &p11, &mid);
    aead_gv_accum4(b4, pw->lane[4], &p00, &p11, &mid);
    aead_gv_accum4(b5, pw->lane[5], &p00, &p11, &mid);
    aead_gv_accum4(b6, pw->lane[6], &p00, &p11, &mid);
    aead_gv_accum4(b7, pw->lane[7], &p00, &p11, &mid);
    return aead_gv_finish256(p00, p11, mid);
}

/* Fold one block (given in plain byte order) into `x`. */
static inline __m128i aead_gv_fold1(const aead_gv_powers *pw, __m128i x,
                                    const uint8_t blk[16])
{
    __m128i b = _mm_xor_si128(
        x, aead_gv_rev128(_mm_loadu_si128((const __m128i *)(const void *)blk)));

    return aead_gv_gmul_rev(b, pw->hr);
}

#endif /* AEAD_GHASH_VP_INTERNAL_H */
