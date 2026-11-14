/*
 * sm3_avx512.c -- 16-lane SM3 compression, x86 AVX-512F kernel.
 *
 * Same multi-lane design as sm3_avx2.c: each of the 16 32-bit lanes of a ZMM
 * register carries one message's working variable.  The message schedule and
 * the 64 rounds are pure SIMD; only the 256 big-endian word loads that seed
 * the schedule are scalar.
 *
 * Layout: states is word-major, states[word * lanes + lane]; data[l] points at
 * lane l's next 64-byte block.  lanes must be 16.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_x86_digest_internal.h"

#include <immintrin.h>
#include <stddef.h>
#include <stdint.h>

#define AEAD_SM3B512_T0 0x79cc4519u
#define AEAD_SM3B512_T1 0x7a879d8au

static inline uint32_t sm3b512_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
         | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static inline __m512i sm3b512_rotl(__m512i x, unsigned n)
{
    return _mm512_or_si512(_mm512_slli_epi32(x, (unsigned int)n),
                           _mm512_srli_epi32(x, (unsigned int)(32u - n)));
}

static inline __m512i sm3b512_p0(__m512i x)
{
    return _mm512_xor_si512(
        x, _mm512_xor_si512(sm3b512_rotl(x, 9u), sm3b512_rotl(x, 17u)));
}

static inline __m512i sm3b512_p1(__m512i x)
{
    return _mm512_xor_si512(
        x, _mm512_xor_si512(sm3b512_rotl(x, 15u), sm3b512_rotl(x, 23u)));
}

#define AEAD_SM3B512_ROTC(t, j)                                              \
    ((uint32_t)(((t) << ((j) & 31u))                                        \
                | ((t) >> (((32u - ((j) & 31u)) & 31u)))))

#define AEAD_SM3B512_RND(a, b, c, d, e, f, g, h, wt, j, T)                  \
    do {                                                                    \
        __m512i w1_ = _mm512_xor_si512((wt)[(j)], (wt)[(j) + 4u]);          \
        __m512i a12_ = sm3b512_rotl((a), 12u);                              \
        __m512i ss1_ = sm3b512_rotl(                                        \
            _mm512_add_epi32(                                               \
                _mm512_add_epi32(a12_, (e)),                                \
                _mm512_set1_epi32((int)AEAD_SM3B512_ROTC(T, j))),           \
            7u);                                                            \
        __m512i ss2_ = _mm512_xor_si512(ss1_, a12_);                        \
        __m512i ff_;                                                        \
        if ((j) < 16u) {                                                    \
            ff_ = _mm512_xor_si512(_mm512_xor_si512((a), (b)), (c));        \
        } else {                                                            \
            ff_ = _mm512_or_si512(                                          \
                _mm512_and_si512((a), (b)),                                \
                _mm512_or_si512(_mm512_and_si512((a), (c)),                 \
                                _mm512_and_si512((b), (c))));               \
        }                                                                   \
        __m512i tt1_ = _mm512_add_epi32(                                    \
            _mm512_add_epi32(ff_, (d)), _mm512_add_epi32(ss2_, w1_));       \
        __m512i gg_;                                                        \
        if ((j) < 16u) {                                                    \
            gg_ = _mm512_xor_si512(_mm512_xor_si512((e), (f)), (g));        \
        } else {                                                            \
            gg_ = _mm512_or_si512(_mm512_and_si512((e), (f)),               \
                                  _mm512_andnot_si512((e), (g)));           \
        }                                                                   \
        __m512i tt2_ = _mm512_add_epi32(                                    \
            _mm512_add_epi32(gg_, (h)), _mm512_add_epi32(ss1_, (wt)[(j)])); \
        (d) = (c);                                                          \
        (c) = sm3b512_rotl((b), 9u);                                        \
        (b) = (a);                                                          \
        (a) = tt1_;                                                         \
        (h) = (g);                                                          \
        (g) = sm3b512_rotl((f), 19u);                                       \
        (f) = (e);                                                          \
        (e) = sm3b512_p0(tt2_);                                             \
    } while (0)

void aead_sm3_avx512_blocks(uint32_t *states, const uint8_t *const *data,
                            size_t lanes, size_t blocks)
{
    __m512i sv[8];
    __m512i wt[68];
    size_t b;
    size_t j;
    unsigned w;

    for (w = 0u; w < 8u; w++) {
        sv[w] = _mm512_loadu_si512((const void *)(states + lanes * w));
    }

    for (b = 0u; b < blocks; b++) {
        for (j = 0u; j < 16u; j++) {
            wt[j] = _mm512_set_epi32(
                (int)sm3b512_be32(data[15] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[14] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[13] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[12] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[11] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[10] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[9] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[8] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[7] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[6] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[5] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[4] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[3] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[2] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[1] + 64u * b + 4u * j),
                (int)sm3b512_be32(data[0] + 64u * b + 4u * j));
        }
        for (j = 16u; j < 68u; j++) {
            wt[j] = _mm512_xor_si512(
                sm3b512_p1(_mm512_xor_si512(
                    _mm512_xor_si512(wt[j - 16u], wt[j - 9u]),
                    sm3b512_rotl(wt[j - 3u], 15u))),
                _mm512_xor_si512(sm3b512_rotl(wt[j - 13u], 7u), wt[j - 6u]));
        }

        {
            __m512i a = sv[0];
            __m512i bb = sv[1];
            __m512i c = sv[2];
            __m512i d = sv[3];
            __m512i e = sv[4];
            __m512i f = sv[5];
            __m512i g = sv[6];
            __m512i h = sv[7];

            for (j = 0u; j < 16u; j++) {
                AEAD_SM3B512_RND(a, bb, c, d, e, f, g, h, wt, j,
                                 AEAD_SM3B512_T0);
            }
            for (j = 16u; j < 64u; j++) {
                AEAD_SM3B512_RND(a, bb, c, d, e, f, g, h, wt, j,
                                 AEAD_SM3B512_T1);
            }

            /* SM3 feeds back with XOR, not addition. */
            sv[0] = _mm512_xor_si512(sv[0], a);
            sv[1] = _mm512_xor_si512(sv[1], bb);
            sv[2] = _mm512_xor_si512(sv[2], c);
            sv[3] = _mm512_xor_si512(sv[3], d);
            sv[4] = _mm512_xor_si512(sv[4], e);
            sv[5] = _mm512_xor_si512(sv[5], f);
            sv[6] = _mm512_xor_si512(sv[6], g);
            sv[7] = _mm512_xor_si512(sv[7], h);
        }
    }

    for (w = 0u; w < 8u; w++) {
        _mm512_storeu_si512((void *)(states + lanes * w), sv[w]);
    }
}
