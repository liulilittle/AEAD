/*
 * xts_vaes512.c -- bulk AES-XTS using VAES on 512-bit registers.
 *
 * Why this exists: the portable XTS path calls the block primitive once per
 * 16-byte block through a backend function pointer and XORs the tweak with a
 * byte-at-a-time loop.  On 64 KiB that measured **22.5x slower than OpenSSL**
 * (7.37 cpb against 0.327), the largest single performance defect found in this
 * library.
 *
 * XTS is embarrassingly parallel: block i uses tweak alpha^i * T0, and
 * alpha^i * T0 does not depend on any data.  Eight blocks are processed per
 * VAES group (four 128-bit lanes per zmm, two zmm registers).
 *
 * The tweak walk is vectorised as well.  Doing it scalar costs 8 x 16 byte-wise
 * steps per group and dominated the kernel (1.91 cpb against OpenSSL's 0.22).
 * Instead four tweaks are generated at once inside a zmm, and the scalar walk
 * only runs once per group to produce alpha^8 * T0 for the next group.
 *
 * The tweak is a 128-bit LITTLE-ENDIAN integer (IEEE 1619 and the CAVP vectors
 * use that encoding), so multiplying by alpha shifts toward HIGHER byte indices
 * and folds 0x87 into BYTE 0.  This is deliberately not aead_dbl_128(), which is
 * the big-endian SP 800-38B dbl() used by CMAC/OCB: same polynomial, opposite
 * byte order.  Getting it backwards still round-trips, which is why only the
 * KATs catch it.
 *
 * Gating: AVX-512F + VL + BW + VAES, the same conjunction the other 512-bit
 * kernels require.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <string.h>
#include <stdint.h>

#define XTS_REGS 8          /* eight zmm = 32 128-bit blocks per group */
#define XTS_BYTES 512u

/*
 * MUST be inlined.  The zmm array parameter decays to a pointer, so an out-of-
 * line call forces every register through the stack: the shipped build showed
 * 8 zmm stores and 8 zmm loads around each `call xts_aes4`, which is why XTS
 * measured 2.4x its own CTR kernel (CTR keeps its 16 registers in registers).
 * With always_inline the compiler keeps them live and the same AES work costs
 * the same as CTR.
 */
AEAD_ALWAYS_INLINE void xts_aes4(__m512i v[XTS_REGS], const uint8_t *rk, unsigned rounds,
              int decrypt)
{
    __m512i k;
    unsigned r, i;

    if (decrypt) {
        /* Equivalent inverse cipher: last round key first, AESDEC with
         * inverse-mixed middle keys, AESDECLAST with key 0. */
        k = _mm512_broadcast_i32x4(_mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * rounds)));
        for (i = 0u; i < XTS_REGS; i++) {
            v[i] = _mm512_xor_si512(v[i], k);
        }
        for (r = rounds; r > 1u; r--) {
            k = _mm512_broadcast_i32x4(_mm_aesimc_si128(_mm_loadu_si128(
                (const __m128i *)(const void *)(rk + 16u * (r - 1u)))));
            for (i = 0u; i < XTS_REGS; i++) {
                v[i] = _mm512_aesdec_epi128(v[i], k);
            }
        }
        k = _mm512_broadcast_i32x4(_mm_loadu_si128(
            (const __m128i *)(const void *)rk));
        for (i = 0u; i < XTS_REGS; i++) {
            v[i] = _mm512_aesdeclast_epi128(v[i], k);
        }
    } else {
        k = _mm512_broadcast_i32x4(_mm_loadu_si128(
            (const __m128i *)(const void *)rk));
        for (i = 0u; i < XTS_REGS; i++) {
            v[i] = _mm512_xor_si512(v[i], k);
        }
        for (r = 1u; r < rounds; r++) {
            k = _mm512_broadcast_i32x4(_mm_loadu_si128(
                (const __m128i *)(const void *)(rk + 16u * r)));
            for (i = 0u; i < XTS_REGS; i++) {
                v[i] = _mm512_aesenc_epi128(v[i], k);
            }
        }
        k = _mm512_broadcast_i32x4(_mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * rounds)));
        for (i = 0u; i < XTS_REGS; i++) {
            v[i] = _mm512_aesenclast_epi128(v[i], k);
        }
    }
}

/*
 * Multiply each 128-bit little-endian lane by alpha^4 in ONE step.
 *
 * alpha^4 is a left shift by four bits plus a reduction of the four bits that
 * overflow.  For a 4-bit overflow value v the reduction is v*x^4 mod p, and
 * because 0x87 = 0b1000_0111 the carry-less product with a 4-bit v needs no
 * table:
 *
 *     reduce(v) = v ^ (v << 1) ^ (v << 2) ^ (v << 7)
 *
 * This exists because the tweak sequence T, aT, a^2T, ... is a serial chain:
 * producing the sixteen tweaks of a group with the one-bit step needs fifteen
 * dependent multiplications, which measured as 0.57 cpb of pure latency (XTS
 * 0.71 cpb against the same AES work in CTR at 0.14 cpb).  Grouping four
 * consecutive powers into the four lanes of one register turns the chain into
 * four a^4 steps per group, and each of those is a single shift-and-reduce.
 */
static __m512i xts_alpha4x(__m512i t)
{
    const __m512i nib = _mm512_set1_epi64(0x0f);
    /* Per 64-bit element; only the hi element (bits 60..63) is meaningful. */
    __m512i top = _mm512_srli_epi64(t, 60);
    __m512i red;
    __m512i cross;
    __m512i shifted;

    /* reduce(top) lives in the hi element, then moves to the lo element. */
    red = _mm512_xor_si512(
              top,
              _mm512_xor_si512(
                  _mm512_slli_epi64(top, 1),
                  _mm512_xor_si512(_mm512_slli_epi64(top, 2),
                                   _mm512_slli_epi64(top, 7))));
    red = _mm512_bsrli_epi128(red, 8);

    /* lo's top four bits cross into hi's low four bits. */
    cross = _mm512_bslli_epi128(_mm512_and_si512(top, nib), 8);

    shifted = _mm512_or_si512(_mm512_slli_epi64(t, 4), cross);

    return _mm512_xor_si512(shifted, red);
}

/* Scalar alpha for one 128-bit little-endian tweak (sub-group tail only). */
static void xts_alpha1(uint8_t t[16])
{
    uint32_t msb = (uint32_t)t[15] >> 7;
    uint32_t res = 0x87u & (0u - msb);
    uint32_t carry = 0u;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        uint32_t v = ((uint32_t)t[i] << 1) | carry;

        t[i] = (uint8_t)v;
        carry = v >> 8;
    }
    t[0] = (uint8_t)(t[0] ^ (uint8_t)res);
}

void aead_xts_vaes512(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t tweak[16], const uint8_t *rk, unsigned rounds,
                      int decrypt)
{
    size_t off = 0u;
    __m512i g;

    /*
     * g holds [a^(16j) T, a^(16j+1) T, a^(16j+2) T, a^(16j+3) T] -- four
     * CONSECUTIVE powers, one per 128-bit lane.  Then
     *
     *     t[0] = g,  t[1] = a^4 g,  t[2] = a^8 g,  t[3] = a^12 g
     *
     * and the next group starts at a^16 g.  Each a^4 is a single shift-and-
     * reduce, so a group costs four dependent steps instead of the fifteen that
     * the one-bit walk needed.
     */
    {
        __m128i b = _mm_loadu_si128((const __m128i *)(const void *)tweak);
        uint8_t a1[16], a2[16], a3[16];

        _mm_storeu_si128((__m128i *)(void *)a1, b);
        xts_alpha1(a1);
        memcpy(a2, a1, 16u);
        xts_alpha1(a2);
        memcpy(a3, a2, 16u);
        xts_alpha1(a3);

        g = _mm512_castsi128_si512(b);
        g = _mm512_inserti32x4(g,
                _mm_loadu_si128((const __m128i *)(const void *)a1), 1);
        g = _mm512_inserti32x4(g,
                _mm_loadu_si128((const __m128i *)(const void *)a2), 2);
        g = _mm512_inserti32x4(g,
                _mm_loadu_si128((const __m128i *)(const void *)a3), 3);
    }

    while (off + XTS_BYTES <= len) {
        __m512i t[XTS_REGS], v[XTS_REGS];
        unsigned gg;

        t[0] = g;
        for (gg = 1u; gg < XTS_REGS; gg++) {
            t[gg] = xts_alpha4x(t[gg - 1u]);
        }
        g = xts_alpha4x(t[XTS_REGS - 1u]);

        for (gg = 0u; gg < XTS_REGS; gg++) {
            v[gg] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 64u * gg)),
                t[gg]);
        }

        xts_aes4(v, rk, rounds, decrypt);

        for (gg = 0u; gg < XTS_REGS; gg++) {
            v[gg] = _mm512_xor_si512(v[gg], t[gg]);
            _mm512_storeu_si512((void *)(out + off + 64u * gg), v[gg]);
        }

        off += XTS_BYTES;
    }

    /* Publish the scalar tweak for the sub-group tail: lane 0 of g. */
    _mm_storeu_si128((__m128i *)(void *)tweak, _mm512_castsi512_si128(g));

    while (off + 16u <= len) {
        __m128i t = _mm_loadu_si128((const __m128i *)(const void *)tweak);
        __m128i b = _mm_xor_si128(
            _mm_loadu_si128((const __m128i *)(const void *)(in + off)), t);
        __m512i v[XTS_REGS];
        __m128i r;

        v[0] = _mm512_castsi128_si512(b);
        v[1] = _mm512_setzero_si512();
        xts_aes4(v, rk, rounds, decrypt);
        r = _mm512_castsi512_si128(v[0]);
        r = _mm_xor_si128(r, t);
        _mm_storeu_si128((__m128i *)(void *)(out + off), r);

        xts_alpha1(tweak);
        off += 16u;
    }
}
