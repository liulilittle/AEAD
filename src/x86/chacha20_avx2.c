/*
 * chacha20_avx2.c -- 8-way ChaCha20 keystream XOR for AVX2.
 *
 * LAYOUT, MEASURED NOT ASSUMED
 * ----------------------------
 * Two word-parallel layouts were built and benchmarked on this host (Zen 4,
 * TSC cycles/byte, median of 9, same process, 64 KiB):
 *
 *   4 x xmm  (4 blocks per iteration, 16 xmm state words)   1.95
 *   8 x ymm  (8 blocks per iteration, 16 ymm state words)   1.00
 *
 * The 8-way form wins by ~2x, and the reason is instruction count, not
 * "wider is better": a word-parallel state costs 96 vector ops per
 * double-round no matter how wide the register is, so eight blocks per
 * iteration halve the ops/byte.  x86-64 has only 16 ymm registers, so this
 * form does spill four state words to memory; it still wins because the
 * permutation is not register-latency bound.
 *
 * This is a DIFFERENT layout from the 8-lane experiment that measured 15%
 * slower: that one kept eight blocks' worth of *bytes* in ymm halves and
 * needed a full 8x8 byte transpose, whereas this one keeps one *word* per
 * lane and needs only a 4x4 dword transpose plus one 128-bit lane gather.
 *
 * The tail (fewer than 8 blocks) goes to the portable kernel, so the vector
 * loop stays branch-free; the tail only matters below 512 bytes.
 *
 * Copyright waived (CC0-1.0).
 */
#include <immintrin.h>

#include "aead_x86_internal.h"
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"

/* Rotate 32-bit lanes left by a compile-time constant.  AVX2 has no VPROLD,
 * so this is two shifts and an or (AVX-512 replaces it with one op). */
#define AEAD_CC20_ROL(a, n)                                                   \
    _mm256_or_si256(_mm256_slli_epi32((a), (n)),                              \
                    _mm256_srli_epi32((a), 32 - (n)))

#define AEAD_CC20_QR(a, b, c, d)                                              \
    do {                                                                      \
        (a) = _mm256_add_epi32((a), (b));                                     \
        (d) = _mm256_xor_si256((d), (a));                                     \
        (d) = AEAD_CC20_ROL((d), 16);                                         \
        (c) = _mm256_add_epi32((c), (d));                                     \
        (b) = _mm256_xor_si256((b), (c));                                     \
        (b) = AEAD_CC20_ROL((b), 12);                                         \
        (a) = _mm256_add_epi32((a), (b));                                     \
        (d) = _mm256_xor_si256((d), (a));                                     \
        (d) = AEAD_CC20_ROL((d), 8);                                          \
        (c) = _mm256_add_epi32((c), (d));                                     \
        (b) = _mm256_xor_si256((b), (c));                                     \
        (b) = AEAD_CC20_ROL((b), 7);                                          \
    } while (0)

/* In-lane 4x4 dword transpose of four registers. */
#define AEAD_CC20_TR4(a, b, c, d, t0, t1, t2, t3)                             \
    do {                                                                      \
        (t0) = _mm256_unpacklo_epi32((a), (b));                               \
        (t1) = _mm256_unpackhi_epi32((a), (b));                               \
        (t2) = _mm256_unpacklo_epi32((c), (d));                               \
        (t3) = _mm256_unpackhi_epi32((c), (d));                               \
        (a) = _mm256_unpacklo_epi64((t0), (t2));                              \
        (b) = _mm256_unpackhi_epi64((t0), (t2));                              \
        (c) = _mm256_unpacklo_epi64((t1), (t3));                              \
        (d) = _mm256_unpackhi_epi64((t1), (t3));                              \
    } while (0)

static void aead_chacha20_8way(uint8_t *out, const uint8_t *in,
                               const uint8_t key[32], const uint8_t nonce[12],
                               uint32_t counter)
{
    /* w[j] holds word j of eight consecutive blocks; lane = block index. */
    __m256i w[16];
    __m256i init[16];
    __m256i t0;
    __m256i t1;
    __m256i t2;
    __m256i t3;
    unsigned r;
    unsigned j;
    int p;

    init[0] = _mm256_set1_epi32((int)0x61707865);
    init[1] = _mm256_set1_epi32((int)0x3320646e);
    init[2] = _mm256_set1_epi32((int)0x79622d32);
    init[3] = _mm256_set1_epi32((int)0x6b206574);
    for (j = 0u; j < 8u; j++) {
        init[4u + j] = _mm256_set1_epi32((int)aead_load_le32(key + 4u * j));
    }
    init[12] = _mm256_set_epi32((int)(counter + 7u), (int)(counter + 6u),
                                (int)(counter + 5u), (int)(counter + 4u),
                                (int)(counter + 3u), (int)(counter + 2u),
                                (int)(counter + 1u), (int)(counter + 0u));
    init[13] = _mm256_set1_epi32((int)aead_load_le32(nonce + 0u));
    init[14] = _mm256_set1_epi32((int)aead_load_le32(nonce + 4u));
    init[15] = _mm256_set1_epi32((int)aead_load_le32(nonce + 8u));
    for (j = 0u; j < 16u; j++) {
        w[j] = init[j];
    }

    for (r = 0u; r < 10u; r++) {
        AEAD_CC20_QR(w[0], w[4], w[8],  w[12]);
        AEAD_CC20_QR(w[1], w[5], w[9],  w[13]);
        AEAD_CC20_QR(w[2], w[6], w[10], w[14]);
        AEAD_CC20_QR(w[3], w[7], w[11], w[15]);
        AEAD_CC20_QR(w[0], w[5], w[10], w[15]);
        AEAD_CC20_QR(w[1], w[6], w[11], w[12]);
        AEAD_CC20_QR(w[2], w[7], w[8],  w[13]);
        AEAD_CC20_QR(w[3], w[4], w[9],  w[14]);
    }
    for (j = 0u; j < 16u; j++) {
        w[j] = _mm256_add_epi32(w[j], init[j]);
    }

    /* In-lane 4x4 transpose per word quad.  Afterwards w[4q+p] holds, in
     * 128-bit half h and lane group q, the 16-byte chunk q of block 4h+p. */
    AEAD_CC20_TR4(w[0], w[1], w[2], w[3], t0, t1, t2, t3);
    AEAD_CC20_TR4(w[4], w[5], w[6], w[7], t0, t1, t2, t3);
    AEAD_CC20_TR4(w[8], w[9], w[10], w[11], t0, t1, t2, t3);
    AEAD_CC20_TR4(w[12], w[13], w[14], w[15], t0, t1, t2, t3);

    /* Gather the four chunks of each block into one ymm: block p uses the low
     * halves of w[p], w[4+p], w[8+p], w[12+p]; block 4+p uses the highs. */
    for (p = 0; p < 4; p++) {
        __m256i lo0 = _mm256_permute2x128_si256(w[p], w[4 + p], 0x20);
        __m256i lo1 = _mm256_permute2x128_si256(w[8 + p], w[12 + p], 0x20);
        __m256i hi0 = _mm256_permute2x128_si256(w[p], w[4 + p], 0x31);
        __m256i hi1 = _mm256_permute2x128_si256(w[8 + p], w[12 + p], 0x31);
        const uint8_t *i0 = in + 64u * (size_t)p;
        const uint8_t *i1 = in + 64u * (size_t)(p + 4);
        uint8_t *o0 = out + 64u * (size_t)p;
        uint8_t *o1 = out + 64u * (size_t)(p + 4);

        _mm256_storeu_si256((__m256i *)(void *)o0,
            _mm256_xor_si256(lo0, _mm256_loadu_si256(
                (const __m256i *)(const void *)i0)));
        _mm256_storeu_si256((__m256i *)(void *)(o0 + 32u),
            _mm256_xor_si256(lo1, _mm256_loadu_si256(
                (const __m256i *)(const void *)(i0 + 32u))));
        _mm256_storeu_si256((__m256i *)(void *)o1,
            _mm256_xor_si256(hi0, _mm256_loadu_si256(
                (const __m256i *)(const void *)i1)));
        _mm256_storeu_si256((__m256i *)(void *)(o1 + 32u),
            _mm256_xor_si256(hi1, _mm256_loadu_si256(
                (const __m256i *)(const void *)(i1 + 32u))));
    }
}

void aead_chacha20_xor_avx2(uint8_t *out, const uint8_t *in, size_t len,
                            const uint8_t key[32], const uint8_t nonce[12],
                            uint32_t counter)
{
    size_t off = 0u;

    while (len - off >= 512u) {
        aead_chacha20_8way(out + off, in + off, key, nonce, counter);
        counter += 8u;
        off += 512u;
    }
    if (off < len) {
        aead_chacha20_xor(out + off, in + off, len - off, key, nonce, counter);
    }
}
