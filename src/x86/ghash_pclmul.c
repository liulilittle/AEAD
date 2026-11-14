/*
 * ghash_pclmul.c -- GHASH (SP 800-38D) with PCLMULQDQ.
 *
 * Bit order.  GHASH maps bitstring bit i (i = 0 is the MSB of byte 0) to the
 * coefficient of x^i, and reduces modulo f = x^128 + x^7 + x^2 + x + 1, i.e.
 * the reflected reduction constant is 0x87 / 0xe1 in the top byte.  A CLMUL
 * register, loaded with movdqu, instead treats bit r as the coefficient of
 * x^r with r counted from the LSB of byte 0.  The two conventions differ by a
 * bit reversal inside every byte, which pshufb performs with a 16-byte table.
 *
 * The kernel therefore works entirely in the register (polynomial) domain:
 *
 *     acc_reg = BITREV8(acc)
 *     for every block B:  acc_reg = (acc_reg ^ BITREV8(B)) * H  mod f
 *     acc     = BITREV8(acc_reg)
 *
 * Because BITREV8 is an isomorphism of the coefficient vector, multiplying in
 * the register domain and reversing once at the end is exact -- the reversal
 * does not have to be repeated per block for the accumulator, only once for
 * each new input block.  probe_ghash_clmul.c established this triple
 * (BITREV8, BITREV8, f) as the only correct one out of 32 candidates, and
 * probe_ghash_reduce.c checks the resulting multiply against a bit-array
 * reference on 256 random pairs plus NIST CAVP test case 2.
 *
 * Aggregation.  Four blocks share one reduction:
 *
 *     X' = (X ^ B0)*H^4  ^  B1*H^3  ^  B2*H^2  ^  B3*H
 *
 * Reduction is linear over GF(2), so folding the four 256-bit products before
 * reducing is valid; the cost of the reduction is amortised over 64 bytes.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"

#include <emmintrin.h>
#include <tmmintrin.h>
#include <wmmintrin.h>

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Transforms                                                          */
/* ------------------------------------------------------------------ */

/* Reverse the bit order inside every byte; the byte order is unchanged. */
static __m128i bitrev8(__m128i v)
{
    const __m128i lut = _mm_setr_epi8(
        0x0, 0x8, 0x4, 0xc, 0x2, 0xa, 0x6, 0xe,
        0x1, 0x9, 0x5, 0xd, 0x3, 0xb, 0x7, 0xf);
    const __m128i mask = _mm_set1_epi8(0x0f);
    __m128i lo = _mm_shuffle_epi8(lut, _mm_and_si128(v, mask));
    __m128i hi = _mm_shuffle_epi8(lut,
                                  _mm_and_si128(_mm_srli_epi16(v, 4), mask));

    return _mm_or_si128(_mm_slli_epi16(lo, 4), hi);
}

/* 128-bit left shift by n (1..63), built from the two 64-bit halves. */
static __m128i shl128(__m128i v, int n)
{
    return _mm_or_si128(_mm_slli_epi64(v, n),
                        _mm_srli_epi64(_mm_slli_si128(v, 8), 64 - n));
}

/* ------------------------------------------------------------------ */
/* Reduction: 256-bit product modulo f = x^128 + x^7 + x^2 + x + 1    */
/* ------------------------------------------------------------------ */

/*
 * value = hi * x^128 + lo, with bit r of (hi:lo) the coefficient of x^r.
 * x^128 = x^7 + x^2 + x + 1, so
 *
 *   round 1: lo ^= hi ^ (hi<<1) ^ (hi<<2) ^ (hi<<7)
 *            carry = (hi>>127) ^ (hi>>126) ^ (hi>>121)      (degrees 0..6)
 *   round 2: lo ^= carry ^ (carry<<1) ^ (carry<<2) ^ (carry<<7)
 *
 * Two rounds always suffice: `carry` occupies at most 7 bits, so its own
 * overflow lands at degrees <= 6 and is exhausted by round 2.
 *
 * The overflow bits 121..127 live in the HIGH 64-bit lane; probe_ghash_reduce.c
 * shows that shifting them without first moving that lane down is wrong on
 * 253 of 256 random pairs.
 */
static __m128i reduce_mod_f(__m128i lo, __m128i hi)
{
    __m128i h1 = shl128(hi, 1);
    __m128i h2 = shl128(hi, 2);
    __m128i h7 = shl128(hi, 7);
    __m128i hh;
    __m128i b127;
    __m128i carry;
    __m128i c1;
    __m128i c2;
    __m128i c7;

    lo = _mm_xor_si128(lo, hi);
    lo = _mm_xor_si128(lo, h1);
    lo = _mm_xor_si128(lo, h2);
    lo = _mm_xor_si128(lo, h7);

    hh = _mm_srli_si128(hi, 8);                     /* hi[64..127] in lane 0 */
    b127 = _mm_srli_epi64(hh, 63);                  /* bit127 -> bit0 */
    carry = _mm_xor_si128(_mm_srli_epi64(hh, 57),   /* bit(121+d) -> d */
                          _mm_xor_si128(_mm_srli_epi64(hh, 62),
                                        _mm_xor_si128(b127,
                                                      _mm_slli_epi64(b127, 1))));
    carry = _mm_and_si128(carry, _mm_set_epi64x(0, 0x7f));

    c1 = shl128(carry, 1);
    c2 = shl128(carry, 2);
    c7 = shl128(carry, 7);
    lo = _mm_xor_si128(lo, carry);
    lo = _mm_xor_si128(lo, c1);
    lo = _mm_xor_si128(lo, c2);
    return _mm_xor_si128(lo, c7);
}

/* ------------------------------------------------------------------ */
/* 128-bit carry-less multiply in the register domain                  */
/* ------------------------------------------------------------------ */

/* (lo,hi) = a * b as a 256-bit polynomial.
 *
 * Four CLMULs.  A Karatsuba form (three CLMULs, deriving p01^p10 from
 * (a0^a1)*(b0^b1)^p00^p11) was measured on Zen 4 and came out SLOWER:
 * GHASH 0.145 -> 0.152 cpb.  The two extra shuffles and two extra xors cost
 * more than the saved CLMUL, because VPCLMULQDQ throughput is not the
 * bottleneck at this width.  Kept as four. */
static void clmul128(__m128i a, __m128i b, __m128i *lo, __m128i *hi)
{
    __m128i p00 = _mm_clmulepi64_si128(a, b, 0x00);
    __m128i p11 = _mm_clmulepi64_si128(a, b, 0x11);
    __m128i p01 = _mm_clmulepi64_si128(a, b, 0x01);
    __m128i p10 = _mm_clmulepi64_si128(a, b, 0x10);
    __m128i mid = _mm_xor_si128(p01, p10);

    *lo = _mm_xor_si128(p00, _mm_slli_si128(mid, 8));
    *hi = _mm_xor_si128(p11, _mm_srli_si128(mid, 8));
}

/* a * b reduced modulo f, both operands already in the register domain. */
static __m128i gmul_reg(__m128i a, __m128i b)
{
    __m128i lo;
    __m128i hi;

    clmul128(a, b, &lo, &hi);
    return reduce_mod_f(lo, hi);
}

/* ------------------------------------------------------------------ */
/* GHASH                                                               */
/* ------------------------------------------------------------------ */

#define AEAD_GHASH_AGGR 4

void aead_ghash_pclmul(uint8_t acc[16], const uint8_t *h, const uint8_t *data,
                       size_t len)
{
    __m128i hr;
    __m128i hp[AEAD_GHASH_AGGR + 1];   /* hp[i] = H^(i+1), register domain */
    __m128i x;
    size_t off = 0u;
    unsigned i;

    hr = bitrev8(_mm_loadu_si128((const __m128i *)(const void *)h));
    hp[0] = hr;
    for (i = 1u; i < (unsigned)(AEAD_GHASH_AGGR + 1); i++) {
        hp[i] = gmul_reg(hp[i - 1u], hr);
    }

    x = bitrev8(_mm_loadu_si128((const __m128i *)(const void *)acc));

    /* Four blocks per iteration: (X^B0)*H^4 ^ B1*H^3 ^ B2*H^2 ^ B3*H. */
    while (off + 64u <= len) {
        __m128i lo;
        __m128i hi;
        __m128i tlo;
        __m128i thi;
        unsigned k;

        {
            __m128i b0 = _mm_xor_si128(
                x, bitrev8(_mm_loadu_si128((const __m128i *)(const void *)
                                           (data + off))));

            clmul128(b0, hp[3], &lo, &hi);
        }
        for (k = 1u; k < 4u; k++) {
            __m128i b = bitrev8(_mm_loadu_si128(
                (const __m128i *)(const void *)(data + off + 16u * k)));

            clmul128(b, hp[3u - k], &tlo, &thi);
            lo = _mm_xor_si128(lo, tlo);
            hi = _mm_xor_si128(hi, thi);
        }
        x = reduce_mod_f(lo, hi);
        off += 64u;
    }

    /* Single blocks, one reduction each. */
    while (off + 16u <= len) {
        __m128i b = _mm_xor_si128(
            x, bitrev8(_mm_loadu_si128((const __m128i *)(const void *)
                                       (data + off))));

        x = gmul_reg(b, hr);
        off += 16u;
    }

    /* A trailing partial block is zero-padded, exactly like the portable
     * kernel (SP 800-38D defines GHASH over the zero-padded block). */
    if (off < len) {
        uint8_t last[16];
        size_t n = len - off;
        size_t k;
        __m128i b;

        for (k = 0u; k < 16u; k++) {
            last[k] = 0u;
        }
        for (k = 0u; k < n; k++) {
            last[k] = data[off + k];
        }
        b = _mm_xor_si128(x,
                          bitrev8(_mm_loadu_si128((const __m128i *)(const void *)
                                                  last)));
        x = gmul_reg(b, hr);
    }

    _mm_storeu_si128((__m128i *)(void *)acc, bitrev8(x));
}
