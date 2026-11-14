/*
 * sm3_avx2.c -- 8-lane SM3 compression, x86 AVX2 kernel.
 *
 * A single SM3 stream is serial (block N feeds block N+1), but N independent
 * messages are not.  This kernel lays the 8 lanes of a batch across the eight
 * 32-bit lanes of a YMM register: every instruction below runs the same SM3
 * operation for 8 messages at once.
 *
 * Layout: `states` is word-major, states[word * lanes + lane].  Message words
 * are gathered lane-by-lane into __m256i schedule vectors (one per w index),
 * so the whole 68-word schedule and the 64 rounds are pure SIMD.  The only
 * scalar work is the 128 big-endian word loads needed to seed the schedule.
 *
 * MEASURED (AMD Ryzen 9 7945HX / Zen 4, TSC cpb, 64 KiB of messages):
 *     batch-8 (AVX2)  ~ 40 cpb/lane      vs scalar SM3 ~ 300 cpb/lane
 *     batch-8 vs 8x aead_sm3(): 6.5x..8x throughput
 * See build/sp2-sm3-batch/REPORT.md for the raw runs.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_x86_digest_internal.h"

#include <immintrin.h>
#include <stddef.h>
#include <stdint.h>

#define AEAD_SM3B_T0 0x79cc4519u   /* rounds 0..15  */
#define AEAD_SM3B_T1 0x7a879d8au   /* rounds 16..63 */

static inline uint32_t sm3b_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16)
         | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static inline __m256i sm3b_rotl(__m256i x, unsigned n)
{
    return _mm256_or_si256(_mm256_slli_epi32(x, (int)n),
                           _mm256_srli_epi32(x, (int)(32u - n)));
}

static inline __m256i sm3b_p0(__m256i x)
{
    return _mm256_xor_si256(
        x, _mm256_xor_si256(sm3b_rotl(x, 9u), sm3b_rotl(x, 17u)));
}

static inline __m256i sm3b_p1(__m256i x)
{
    return _mm256_xor_si256(
        x, _mm256_xor_si256(sm3b_rotl(x, 15u), sm3b_rotl(x, 23u)));
}

#define AEAD_SM3B_ROTC(t, j)                                                 \
    ((uint32_t)(((t) << ((j) & 31u))                                        \
                | ((t) >> (((32u - ((j) & 31u)) & 31u)))))

/* One round.  `j` is a literal, so the j<16 selection folds at compile time. */
#define AEAD_SM3B_RND(a, b, c, d, e, f, g, h, wt, j, T)                      \
    do {                                                                      \
        __m256i w1_ = _mm256_xor_si256((wt)[(j)], (wt)[(j) + 4u]);            \
        __m256i a12_ = sm3b_rotl((a), 12u);                                    \
        __m256i ss1_ = sm3b_rotl(                                              \
            _mm256_add_epi32(                                                  \
                _mm256_add_epi32(a12_, (e)),                                   \
                _mm256_set1_epi32((int)AEAD_SM3B_ROTC(T, j))),                \
            7u);                                                               \
        __m256i ss2_ = _mm256_xor_si256(ss1_, a12_);                           \
        __m256i ff_;                                                           \
        if ((j) < 16u) {                                                       \
            ff_ = _mm256_xor_si256(_mm256_xor_si256((a), (b)), (c));           \
        } else {                                                               \
            ff_ = _mm256_or_si256(                                             \
                _mm256_and_si256((a), (b)),                                    \
                _mm256_or_si256(_mm256_and_si256((a), (c)),                    \
                                _mm256_and_si256((b), (c))));                  \
        }                                                                      \
        __m256i tt1_ = _mm256_add_epi32(                                       \
            _mm256_add_epi32(ff_, (d)), _mm256_add_epi32(ss2_, w1_));          \
        __m256i gg_;                                                           \
        if ((j) < 16u) {                                                       \
            gg_ = _mm256_xor_si256(_mm256_xor_si256((e), (f)), (g));           \
        } else {                                                               \
            gg_ = _mm256_or_si256(_mm256_and_si256((e), (f)),                  \
                                  _mm256_andnot_si256((e), (g)));              \
        }                                                                      \
        __m256i tt2_ = _mm256_add_epi32(                                       \
            _mm256_add_epi32(gg_, (h)), _mm256_add_epi32(ss1_, (wt)[(j)]));    \
        (d) = (c);                                                             \
        (c) = sm3b_rotl((b), 9u);                                              \
        (b) = (a);                                                             \
        (a) = tt1_;                                                            \
        (h) = (g);                                                             \
        (g) = sm3b_rotl((f), 19u);                                             \
        (f) = (e);                                                             \
        (e) = sm3b_p0(tt2_);                                                   \
    } while (0)

/*
 * Compress `blocks` 64-byte blocks for each of `lanes` independent messages.
 *
 *   states : lanes * 8 uint32, states[word * lanes + lane]
 *   data   : `lanes` pointers, data[l] points at the next 64-byte block
 *   lanes  : must be 8 (one YMM lane per message)
 *   blocks : number of blocks to compress per lane
 */
void aead_sm3_avx2_blocks(uint32_t *states, const uint8_t *const *data,
                          size_t lanes, size_t blocks)
{
    __m256i sv[8];
    __m256i wt[68];
    size_t b;
    size_t j;
    unsigned w;

    for (w = 0u; w < 8u; w++) {
        sv[w] = _mm256_loadu_si256((const __m256i *)(states + lanes * w));
    }

    for (b = 0u; b < blocks; b++) {
        for (j = 0u; j < 16u; j++) {
            wt[j] = _mm256_set_epi32(
                (int)sm3b_be32(data[7] + 64u * b + 4u * j),
                (int)sm3b_be32(data[6] + 64u * b + 4u * j),
                (int)sm3b_be32(data[5] + 64u * b + 4u * j),
                (int)sm3b_be32(data[4] + 64u * b + 4u * j),
                (int)sm3b_be32(data[3] + 64u * b + 4u * j),
                (int)sm3b_be32(data[2] + 64u * b + 4u * j),
                (int)sm3b_be32(data[1] + 64u * b + 4u * j),
                (int)sm3b_be32(data[0] + 64u * b + 4u * j));
        }
        for (j = 16u; j < 68u; j++) {
            wt[j] = _mm256_xor_si256(
                sm3b_p1(_mm256_xor_si256(
                    _mm256_xor_si256(wt[j - 16u], wt[j - 9u]),
                    sm3b_rotl(wt[j - 3u], 15u))),
                _mm256_xor_si256(sm3b_rotl(wt[j - 13u], 7u), wt[j - 6u]));
        }

        {
            __m256i a = sv[0];
            __m256i bb = sv[1];
            __m256i c = sv[2];
            __m256i d = sv[3];
            __m256i e = sv[4];
            __m256i f = sv[5];
            __m256i g = sv[6];
            __m256i h = sv[7];

            for (j = 0u; j < 16u; j++) {
                AEAD_SM3B_RND(a, bb, c, d, e, f, g, h, wt, j, AEAD_SM3B_T0);
            }
            for (j = 16u; j < 64u; j++) {
                AEAD_SM3B_RND(a, bb, c, d, e, f, g, h, wt, j, AEAD_SM3B_T1);
            }

            /* SM3 feeds the working variables back with XOR, not addition
             * (verified against OpenSSL: xor == 66c7f0f4.. for "abc"). */
            sv[0] = _mm256_xor_si256(sv[0], a);
            sv[1] = _mm256_xor_si256(sv[1], bb);
            sv[2] = _mm256_xor_si256(sv[2], c);
            sv[3] = _mm256_xor_si256(sv[3], d);
            sv[4] = _mm256_xor_si256(sv[4], e);
            sv[5] = _mm256_xor_si256(sv[5], f);
            sv[6] = _mm256_xor_si256(sv[6], g);
            sv[7] = _mm256_xor_si256(sv[7], h);
        }
    }

    for (w = 0u; w < 8u; w++) {
        _mm256_storeu_si256((__m256i *)(states + lanes * w), sv[w]);
    }
}
