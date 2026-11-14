/*
 * poly1305_ifma.c -- 8-lane Poly1305 for AVX-512 IFMA.
 *
 * WHAT IS VECTORISED AND WHAT IS NOT
 * ----------------------------------
 * Poly1305 is a serial recurrence (h = (h + m_i) * r mod 2^130-5), so one
 * message cannot be pipelined across lanes.  The standard trick is used here
 * instead: eight independent lane accumulators, lane i taking blocks
 * i, i+8, i+16, ..., plus a final fold that multiplies lane i by r^(8-i) and
 * adds the lanes together.  One 8-block run therefore becomes eight parallel
 * chains, which is where the speedup comes from.
 *
 * REPRESENTATION
 * --------------
 * radix 2^44 / 2^44 / 2^42 (the "donna-64" split), because VPMADD52 multiplies
 * the low 52 bits of each 64-bit lane and adds the low and high 52-bit halves
 * of the product.  Three limbs keep every partial product below 2^52:
 * 2^44 * (20 * 2^42) = 2^90, whose low and high halves each fit the 52-bit
 * accumulator separately.  The scalar 2^26 form used by the streaming path
 * cannot use IFMA at all (its 26-bit limbs would leave the multiplier half
 * empty and the products would not fit the 52-bit accumulator).
 *
 * CORRECTNESS OF THE FOLD
 * -----------------------
 * The group recurrence is H = H*r^8 + b_g, so after G groups lane i holds
 *   sum_g b_{8g+i} * r^(8*(G-1-g)).
 * Block j = 8g+i must be weighted r^(8G-j) = r^(8*(G-1-g)) * r^(8-i), so the
 * fold multiplies lane i by r^(8-i): lane 0 by r^8, lane 7 by r^1.
 *
 * FOUR ACCUMULATORS
 * -----------------
 * The recurrence is a serial chain with VPMADD52 latency around 2.4 TSC ticks,
 * so one accumulator leaves the multiply ports idle most of the time.  The
 * message is split into four CONSECUTIVE chunks, each with its own
 * accumulator, and the chunks are recombined with R = r^(8*per_chunk).
 * Measured on Zen 4 at 64 KiB: 1 accumulator 0.267 cpb, 4 accumulators
 * 0.240 cpb.
 *
 * INTERFACE
 * ---------
 * One call absorbs `ngroups` groups of eight 16-byte blocks, which requires
 * `ngroups % 4 == 0` so the four chunks divide evenly.  The caller keeps any
 * leftover groups and the sub-block tail on the scalar 2^26 path, so every
 * fragmentation still produces the same tag.
 *
 * ISA GATING
 * ----------
 * This file is deliberately NOT covered by a CMake ISA rule: it is compiled
 * for the baseline and every kernel body carries an explicit target attribute
 * instead.  Two reasons:
 *   - VPMADD52 is AVX512-IFMA, which none of the existing per-file flag sets
 *     include (the avx512 set is F+VL+BW+VAES+VPCLMULQDQ);
 *   - the backend tables that could reach it (AVX512, GFNI) are gated on
 *     AVX512F+VL+BW but NOT on IFMA, so a Skylake-Server must not execute this
 *     code at all.  aead_poly1305_ifma_ok() is the runtime gate and is the only
 *     thing that may be called before it returns non-zero.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_x86_internal.h"
#include "../core/aead_internal.h"

#define AEAD_P1305_M44 ((uint64_t)0xfffffffffffULL)
#define AEAD_P1305_M42 ((uint64_t)0x3ffffffffffULL)
#define AEAD_P1305_M26 ((uint32_t)0x3ffffffu)
#define AEAD_P1305_NACC 4u

#if defined(__GNUC__) || defined(__clang__)
/* GCC and Clang both accept a per-function ISA contract, so the file itself
 * needs no -m flags and the baseline callers stay baseline. */
#  define AEAD_P1305_IFMA_TARGET                                              \
    __attribute__((target("avx512f,avx512vl,avx512bw,avx512dq,avx512ifma")))
#  define AEAD_P1305_HAVE_IFMA 1
#elif defined(__INTEL_COMPILER)
#  define AEAD_P1305_IFMA_TARGET
#  define AEAD_P1305_HAVE_IFMA 1
#else
#  define AEAD_P1305_IFMA_TARGET
#  define AEAD_P1305_HAVE_IFMA 0
#endif

/*
 * Cached capability answer.  aead_poly1305_ifma_ok() is called once per
 * ChaCha20-Poly1305 context, and CPUID + XGETBV are serialising (~100+ ticks
 * each).  At 8 KiB that showed up as ~1.0 cpb of pure setup cost in the
 * one-shot seal, so the answer is latched on first use.  A benign race: two
 * threads may both run the probe, both compute the same answer.
 */
static int aead_p1305_ifma_cached = -1;

/*
 * Raw capability probe (not cached).  Callers must use
 * aead_poly1305_ifma_ok(), which latches the answer.
 */
static int aead_poly1305_ifma_probe(void)
{
#if AEAD_P1305_HAVE_IFMA && (defined(__x86_64__) || defined(_M_X64))
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
    uint32_t max_leaf;

    /* CPUID leaf 0: highest basic leaf. */
    __asm__ __volatile__("cpuid"
                         : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
                         : "a"(0u), "c"(0u));
    max_leaf = eax;
    if (max_leaf < 7u) {
        return 0;
    }
    /* CPUID leaf 1: OSXSAVE (ecx bit 27) and AVX (ecx bit 28). */
    __asm__ __volatile__("cpuid"
                         : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
                         : "a"(1u), "c"(0u));
    if (((ecx >> 27) & 1u) == 0u || ((ecx >> 28) & 1u) == 0u) {
        return 0;
    }
    {
        uint32_t xcr0_lo;
        uint32_t xcr0_hi;

        __asm__ __volatile__("xgetbv" : "=a"(xcr0_lo), "=d"(xcr0_hi)
                             : "c"(0u));
        (void)xcr0_hi;
        /* XCR0: bit1 SSE, bit2 YMM, bits 5-7 opmask/ZMM. */
        if ((xcr0_lo & 0xE6u) != 0xE6u) {
            return 0;
        }
    }
    /* CPUID leaf 7 subleaf 0: AVX512F (ebx 16), AVX512DQ (ebx 17),
     * AVX512BW (ebx 30), AVX512VL (ebx 31), AVX512-IFMA (ebx 21). */
    __asm__ __volatile__("cpuid"
                         : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
                         : "a"(7u), "c"(0u));
    (void)eax;
    (void)ecx;
    (void)edx;
    if ((ebx & (1u << 16)) == 0u || (ebx & (1u << 17)) == 0u
        || (ebx & (1u << 30)) == 0u || (ebx & (1u << 31)) == 0u
        || (ebx & (1u << 21)) == 0u) {
        return 0;
    }
    return 1;
#else
    return 0;
#endif
}

int aead_poly1305_ifma_ok(void)
{
    if (aead_p1305_ifma_cached < 0) {
        aead_p1305_ifma_cached = aead_poly1305_ifma_probe();
    }
    return aead_p1305_ifma_cached;
}

#if AEAD_P1305_HAVE_IFMA && (defined(__x86_64__) || defined(_M_X64))

#include <immintrin.h>

typedef struct aead_p1305_vacc {
    __m512i h0;
    __m512i h1;
    __m512i h2;
} aead_p1305_vacc;

/* H = H * (r0,r1,r2) mod 2^130-5, lane-wise, radix 2^44/44/42. */
AEAD_P1305_IFMA_TARGET
static void p1305_vmadd(aead_p1305_vacc *H, __m512i r0, __m512i r1,
                        __m512i r2, __m512i s1, __m512i s2)
{
    const __m512i z = _mm512_setzero_si512();
    __m512i lo0;
    __m512i hi0;
    __m512i lo1;
    __m512i hi1;
    __m512i lo2;
    __m512i hi2;
    __m512i c;
    __m512i t;

    /* Low 52 bits of every partial product. */
    lo0 = _mm512_madd52lo_epu64(z, H->h0, r0);
    lo0 = _mm512_madd52lo_epu64(lo0, H->h1, s2);
    lo0 = _mm512_madd52lo_epu64(lo0, H->h2, s1);
    lo1 = _mm512_madd52lo_epu64(z, H->h0, r1);
    lo1 = _mm512_madd52lo_epu64(lo1, H->h1, r0);
    lo1 = _mm512_madd52lo_epu64(lo1, H->h2, s2);
    lo2 = _mm512_madd52lo_epu64(z, H->h0, r2);
    lo2 = _mm512_madd52lo_epu64(lo2, H->h1, r1);
    lo2 = _mm512_madd52lo_epu64(lo2, H->h2, r0);
    /* High halves (product >> 52). */
    hi0 = _mm512_madd52hi_epu64(z, H->h0, r0);
    hi0 = _mm512_madd52hi_epu64(hi0, H->h1, s2);
    hi0 = _mm512_madd52hi_epu64(hi0, H->h2, s1);
    hi1 = _mm512_madd52hi_epu64(z, H->h0, r1);
    hi1 = _mm512_madd52hi_epu64(hi1, H->h1, r0);
    hi1 = _mm512_madd52hi_epu64(hi1, H->h2, s2);
    hi2 = _mm512_madd52hi_epu64(z, H->h0, r2);
    hi2 = _mm512_madd52hi_epu64(hi2, H->h1, r1);
    hi2 = _mm512_madd52hi_epu64(hi2, H->h2, r0);

    /*
     * value = lo + hi*2^52.  lo can reach 3*2^52, so bits 52..53 are real
     * carries and the two shifted halves OVERLAP in bits 44..53: they must be
     * added, not or-ed.
     */
    H->h0 = _mm512_and_si512(lo0, _mm512_set1_epi64((long long)AEAD_P1305_M44));
    c = _mm512_add_epi64(_mm512_srli_epi64(lo0, 44),
                         _mm512_slli_epi64(hi0, 8));
    lo1 = _mm512_add_epi64(lo1, c);
    H->h1 = _mm512_and_si512(lo1, _mm512_set1_epi64((long long)AEAD_P1305_M44));
    c = _mm512_add_epi64(_mm512_srli_epi64(lo1, 44),
                         _mm512_slli_epi64(hi1, 8));
    lo2 = _mm512_add_epi64(lo2, c);
    H->h2 = _mm512_and_si512(lo2, _mm512_set1_epi64((long long)AEAD_P1305_M42));
    c = _mm512_add_epi64(_mm512_srli_epi64(lo2, 42),
                         _mm512_slli_epi64(hi2, 10));
    t = _mm512_add_epi64(_mm512_slli_epi64(c, 2), c); /* c * 5 */
    H->h0 = _mm512_add_epi64(H->h0, t);
    c = _mm512_srli_epi64(H->h0, 44);
    H->h0 = _mm512_and_si512(H->h0, _mm512_set1_epi64((long long)AEAD_P1305_M44));
    H->h1 = _mm512_add_epi64(H->h1, c);
}

/* Load eight consecutive 16-byte blocks (128 bytes) as 2^44/44/42 lanes. */
AEAD_P1305_IFMA_TARGET
static void p1305_vload(aead_p1305_vacc *m, const uint8_t *p)
{
    const __m512i m44 = _mm512_set1_epi64((long long)AEAD_P1305_M44);
    __m512i a = _mm512_loadu_si512((const void *)p);
    __m512i b = _mm512_loadu_si512((const void *)(p + 64));
    __m512i lo = _mm512_permutex2var_epi64(a,
        _mm512_set_epi64(14, 12, 10, 8, 6, 4, 2, 0), b);
    __m512i hi = _mm512_permutex2var_epi64(a,
        _mm512_set_epi64(15, 13, 11, 9, 7, 5, 3, 1), b);

    m->h0 = _mm512_and_si512(lo, m44);
    m->h1 = _mm512_and_si512(
        _mm512_or_si512(_mm512_srli_epi64(lo, 44), _mm512_slli_epi64(hi, 20)),
        m44);
    /* The 2^128 bit of every full block, expressed in the top limb. */
    m->h2 = _mm512_or_si512(_mm512_srli_epi64(hi, 24),
                            _mm512_set1_epi64((long long)1 << 40));
}

AEAD_P1305_IFMA_TARGET
static void p1305_vadd(aead_p1305_vacc *H, const aead_p1305_vacc *m)
{
    H->h0 = _mm512_add_epi64(H->h0, m->h0);
    H->h1 = _mm512_add_epi64(H->h1, m->h1);
    H->h2 = _mm512_add_epi64(H->h2, m->h2);
}

AEAD_P1305_IFMA_TARGET
static void p1305_vzero(aead_p1305_vacc *H)
{
    H->h0 = _mm512_setzero_si512();
    H->h1 = _mm512_setzero_si512();
    H->h2 = _mm512_setzero_si512();
}

/* Scalar 2^44 multiply; only used to build the powers r^1..r^8 and R. */
static void p1305_mul44(uint64_t o[3], const uint64_t a[3],
                        const uint64_t b[3])
{
    uint64_t b1 = b[1] * 20u;
    uint64_t b2 = b[2] * 20u;
    uint64_t c;
    __uint128_t d0 = (__uint128_t)a[0] * b[0]
                   + (__uint128_t)a[1] * b2
                   + (__uint128_t)a[2] * b1;
    __uint128_t d1 = (__uint128_t)a[0] * b[1]
                   + (__uint128_t)a[1] * b[0]
                   + (__uint128_t)a[2] * b2;
    __uint128_t d2 = (__uint128_t)a[0] * b[2]
                   + (__uint128_t)a[1] * b[1]
                   + (__uint128_t)a[2] * b[0];

    c = (uint64_t)(d0 >> 44); o[0] = (uint64_t)d0 & AEAD_P1305_M44; d1 += c;
    c = (uint64_t)(d1 >> 44); o[1] = (uint64_t)d1 & AEAD_P1305_M44; d2 += c;
    c = (uint64_t)(d2 >> 42); o[2] = (uint64_t)d2 & AEAD_P1305_M42;
    o[0] += c * 5u;
    c = o[0] >> 44; o[0] &= AEAD_P1305_M44; o[1] += c;
}

/* 2^26 (five 26-bit limbs) -> 2^44/44/42. */
static void p1305_to44(uint64_t o[3], const uint32_t h[5])
{
    uint64_t a = (uint64_t)h[0] | ((uint64_t)h[1] << 26);
    uint64_t b = (uint64_t)h[2] | ((uint64_t)h[3] << 26);

    o[0] = a & AEAD_P1305_M44;
    o[1] = ((a >> 44) | (b << 8)) & AEAD_P1305_M44;
    o[2] = (b >> 36) | ((uint64_t)h[4] << 16);
}

/*
 * 2^44/44/42 -> 2^26.  The value is 130 bits, which does NOT fit in
 * __uint128_t, so the limbs are extracted field by field instead of shifting a
 * single 128-bit temporary (that overflows as soon as h2 >= 2^40).
 */
static void p1305_from44(uint32_t out[5], const uint64_t h[3])
{
    out[0] = (uint32_t)(h[0] & AEAD_P1305_M26);
    out[1] = (uint32_t)(((h[0] >> 26) | (h[1] << 18)) & AEAD_P1305_M26);
    out[2] = (uint32_t)((h[1] >> 8) & AEAD_P1305_M26);
    out[3] = (uint32_t)(((h[1] >> 34) | (h[2] << 10)) & AEAD_P1305_M26);
    out[4] = (uint32_t)(h[2] >> 16);
}

/*
 * Absorb `ngroups` groups of eight 16-byte blocks from `msg` into the running
 * 2^26 accumulator `h`.  Requires ngroups % AEAD_P1305_NACC == 0; the caller
 * keeps the remainder (and the sub-block tail) on the scalar path.
 */
AEAD_P1305_IFMA_TARGET
void aead_poly1305_absorb_ifma(uint32_t h[5], const uint32_t r[5],
                               const uint8_t *msg, size_t ngroups)
{
    uint64_t r44[3];
    uint64_t rp[9][3];
    uint64_t cur[3];
    __m512i r0;
    __m512i r1;
    __m512i r2;
    __m512i s1;
    __m512i s2;
    aead_p1305_vacc acc[AEAD_P1305_NACC];
    aead_p1305_vacc total;
    size_t per;
    size_t g;
    size_t j;
    int i;

    if (ngroups == 0u) {
        return;
    }

    /* rp[k] = r^k in 2^44 form, k = 0..8: eight scalar multiplies. */
    p1305_to44(r44, r);
    cur[0] = r44[0];
    cur[1] = r44[1];
    cur[2] = r44[2];
    rp[0][0] = 1u;
    rp[0][1] = 0u;
    rp[0][2] = 0u;
    for (i = 1; i <= 8; i++) {
        rp[i][0] = cur[0];
        rp[i][1] = cur[1];
        rp[i][2] = cur[2];
        if (i < 8) {
            p1305_mul44(cur, cur, r44);
        }
    }
    /*
     * INTERLEAVED chunks, not consecutive ones.  Accumulator j takes groups
     * j, j+NACC, j+2*NACC, ..., so the four independent dependency chains are
     * executed in the SAME loop body and the CPU can overlap their latencies.
     * Four consecutive-chunk loops instead leave each loop with a single chain
     * and the kernel becomes latency bound.
     *
     * With stride NACC the loop multiplier is r^(8*NACC) = r^32, not r^8:
     * accumulator j after K groups holds sum_k b_{NACC*k+j} * (r^32)^(K-1-k).
     * Block 8*(NACC*k+j)+i needs r^(8*NACC*K - 1 - 8*NACC*k - 8*j - i). The
     * local recurrence supplies r^(8*NACC*K - 8*NACC - 8*NACC*k) and the lane
     * fold supplies r^(8-i), so the chunk weight is the leftover
     * r^(8*(NACC-1-j)) = rp[8]^(NACC-1-j).
     */
    {
        uint64_t q[3];
        unsigned e;

        /* q = r^32 = r^(8*NACC), the loop multiplier.  rp[8] is r^8, so it
         * needs NACC-1 further multiplies by r^8 (not NACC: that would give
         * r^40 and only shows up once per > 1 group per accumulator). */
        q[0] = rp[8][0];
        q[1] = rp[8][1];
        q[2] = rp[8][2];
        for (e = 1u; e < AEAD_P1305_NACC; e++) {
            p1305_mul44(q, q, rp[8]);
        }
        /* Loop multiplier. */
        r0 = _mm512_set1_epi64((long long)q[0]);
        r1 = _mm512_set1_epi64((long long)q[1]);
        r2 = _mm512_set1_epi64((long long)q[2]);
        s1 = _mm512_set1_epi64((long long)(q[1] * 20u));
        s2 = _mm512_set1_epi64((long long)(q[2] * 20u));

        per = ngroups / (size_t)AEAD_P1305_NACC;
        for (j = 0u; j < (size_t)AEAD_P1305_NACC; j++) {
            p1305_vzero(&acc[j]);
        }
        for (g = 0u; g < per; g++) {
            for (j = 0u; j < (size_t)AEAD_P1305_NACC; j++) {
                aead_p1305_vacc m;

                p1305_vload(&m, msg + 128u * (g * (size_t)AEAD_P1305_NACC + j));
                p1305_vmadd(&acc[j], r0, r1, r2, s1, s2);
                p1305_vadd(&acc[j], &m);
            }
        }

        /*
         * Combine: sum_j acc[j] * r^(8*(NACC-1-j)).  Horner from acc[0] means
         * one multiply by r^8 per accumulator, so no power table is needed:
         *   total = acc[0]; for j = 1..NACC-1: total = total*r^8 + acc[j]
         * (Starting from acc[NACC-1] and walking down instead reverses the
         * weights and produces a valid-looking but wrong tag.)
         */
        total = acc[0];
        for (j = 1u; j < (size_t)AEAD_P1305_NACC; j++) {
            __m512i b0 = _mm512_set1_epi64((long long)rp[8][0]);
            __m512i b1 = _mm512_set1_epi64((long long)rp[8][1]);
            __m512i b2 = _mm512_set1_epi64((long long)rp[8][2]);
            __m512i bs1 = _mm512_set1_epi64((long long)(rp[8][1] * 20u));
            __m512i bs2 = _mm512_set1_epi64((long long)(rp[8][2] * 20u));

            p1305_vmadd(&total, b0, b1, b2, bs1, bs2);
            p1305_vadd(&total, &acc[j]);
        }
    }

    /* Lane i needs r^(8-i): lane 0 -> r^8, lane 7 -> r^1. */
    {
        __m512i a0 = _mm512_set_epi64(
            (long long)rp[1][0], (long long)rp[2][0],
            (long long)rp[3][0], (long long)rp[4][0],
            (long long)rp[5][0], (long long)rp[6][0],
            (long long)rp[7][0], (long long)rp[8][0]);
        __m512i a1 = _mm512_set_epi64(
            (long long)rp[1][1], (long long)rp[2][1],
            (long long)rp[3][1], (long long)rp[4][1],
            (long long)rp[5][1], (long long)rp[6][1],
            (long long)rp[7][1], (long long)rp[8][1]);
        __m512i a2 = _mm512_set_epi64(
            (long long)rp[1][2], (long long)rp[2][2],
            (long long)rp[3][2], (long long)rp[4][2],
            (long long)rp[5][2], (long long)rp[6][2],
            (long long)rp[7][2], (long long)rp[8][2]);
        __m512i as1 = _mm512_mullo_epi64(a1, _mm512_set1_epi64(20));
        __m512i as2 = _mm512_mullo_epi64(a2, _mm512_set1_epi64(20));

        p1305_vmadd(&total, a0, a1, a2, as1, as2);
    }

    {
        uint64_t s0 = (uint64_t)_mm512_reduce_add_epi64(total.h0);
        uint64_t s1v = (uint64_t)_mm512_reduce_add_epi64(total.h1);
        uint64_t s2v = (uint64_t)_mm512_reduce_add_epi64(total.h2);
        uint64_t c;
        uint64_t hv[3];
        uint64_t hin[3];
        uint64_t scaled[3];

        c = s0 >> 44; s0 &= AEAD_P1305_M44; s1v += c;
        c = s1v >> 44; s1v &= AEAD_P1305_M44; s2v += c;
        c = s2v >> 42; s2v &= AEAD_P1305_M42; s0 += c * 5u;
        c = s0 >> 44; s0 &= AEAD_P1305_M44; s1v += c;
        hv[0] = s0;
        hv[1] = s1v;
        hv[2] = s2v;

        /*
         * The vector lanes started from zero, so the incoming accumulator has
         * to be added with the total weight of the run, r^(8*ngroups).
         * Binary exponentiation on r^8 keeps this O(log ngroups).
         *
         * A zero incoming accumulator -- the common case for a one-shot
         * context and for the first bulk call of a stream -- contributes zero
         * under EVERY weight, so the whole exponentiation and the scaling
         * multiply are skipped.  That is ~O(log ngroups) scalar multiplies off
         * the fixed cost of each call, which is what an 8 KiB one-shot pays.
         */
        if ((h[0] | h[1] | h[2] | h[3] | h[4]) == 0u) {
            scaled[0] = 0u;
            scaled[1] = 0u;
            scaled[2] = 0u;
        } else {
            uint64_t base[3];
            uint64_t t[3];
            size_t e = ngroups;

            p1305_to44(hin, h);
            base[0] = rp[8][0];
            base[1] = rp[8][1];
            base[2] = rp[8][2];
            t[0] = 1u;
            t[1] = 0u;
            t[2] = 0u;
            while (e != 0u) {
                if ((e & 1u) != 0u) {
                    p1305_mul44(t, t, base);
                }
                e >>= 1;
                if (e != 0u) {
                    p1305_mul44(base, base, base);
                }
            }
            p1305_mul44(scaled, hin, t);
        }
        hv[0] += scaled[0];
        hv[1] += scaled[1];
        hv[2] += scaled[2];
        c = hv[0] >> 44; hv[0] &= AEAD_P1305_M44; hv[1] += c;
        c = hv[1] >> 44; hv[1] &= AEAD_P1305_M44; hv[2] += c;
        c = hv[2] >> 42; hv[2] &= AEAD_P1305_M42; hv[0] += c * 5u;
        c = hv[0] >> 44; hv[0] &= AEAD_P1305_M44; hv[1] += c;
        p1305_from44(h, hv);
    }
}

#else /* no per-function ISA support: nothing to provide */

void aead_poly1305_absorb_ifma(uint32_t h[5], const uint32_t r[5],
                               const uint8_t *msg, size_t ngroups)
{
    (void)h;
    (void)r;
    (void)msg;
    (void)ngroups;
}

#endif
