/*
 * blake2b_avx2.c -- BLAKE2b (RFC 7693) 4-lane AVX2 bulk compression kernel.
 *
 * A single BLAKE2b stream is a serial chain: block N feeds block N+1, so the
 * round function cannot be interleaved across blocks of one message.  Four
 * independent messages have no data dependence between them, so their lanes
 * advance in lockstep and share every instruction -- ILP, not width.  Same
 * shape as sm3_avx2.c: one YMM register holds the same working variable of
 * four messages (one 64-bit lane per message), every instruction below runs
 * the identical BLAKE2b operation for four messages at once.
 *
 * Layout: `states` is word-major, states[word * lanes + lane], lanes == 4.
 * `data[l]` points at lane l's next 128-byte block.  Every block word is
 * loaded little-endian once per block into a __m256i schedule vector m[k]
 * whose lane i carries lane i's word k.  IV and the per-block counter are
 * identical across lanes, so they broadcast.
 *
 * Single-stream callers keep the portable kernel (aead_blake2b_blocks) which
 * already measures faster than OpenSSL; this kernel is reached only through
 * the explicit BLAKE2B_AVX2 tier, never through auto-selection, so it cannot
 * regress the single-stream digest path.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_digest_internal.h"

#include "../core/aead_internal.h"

#include <immintrin.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define AEAD_B2B4_LANES 4u

static __m256i b2b4_rotr64(__m256i x, unsigned n)
{
    return _mm256_or_si256(_mm256_srli_epi64(x, (int)n),
                           _mm256_slli_epi64(x, (int)(64u - n)));
}

/* One G round on four lanes.  mx/my are compile-time message-word indices. */
#define AEAD_B2B4_G(a, b, c, d, mx, my)                                     \
    do {                                                                    \
        (a) = _mm256_add_epi64((a), _mm256_add_epi64((b), (mx)));           \
        (d) = b2b4_rotr64(_mm256_xor_si256((d), (a)), 32u);                \
        (c) = _mm256_add_epi64((c), (d));                                   \
        (b) = b2b4_rotr64(_mm256_xor_si256((b), (c)), 24u);                \
        (a) = _mm256_add_epi64((a), _mm256_add_epi64((b), (my)));           \
        (d) = b2b4_rotr64(_mm256_xor_si256((d), (a)), 16u);                \
        (c) = _mm256_add_epi64((c), (d));                                   \
        (b) = b2b4_rotr64(_mm256_xor_si256((b), (c)), 63u);                \
    } while (0)

/* One round, eight Gs with a compile-time sigma permutation. */
#define AEAD_B2B4_ROUND(s0, s1, s2, s3, s4, s5, s6, s7,                     \
                        s8, s9, s10, s11, s12, s13, s14, s15)              \
    do {                                                                    \
        AEAD_B2B4_G(v0, v4, v8,  v12, m[(s0)],  m[(s1)]);                  \
        AEAD_B2B4_G(v1, v5, v9,  v13, m[(s2)],  m[(s3)]);                  \
        AEAD_B2B4_G(v2, v6, v10, v14, m[(s4)],  m[(s5)]);                  \
        AEAD_B2B4_G(v3, v7, v11, v15, m[(s6)],  m[(s7)]);                  \
        AEAD_B2B4_G(v0, v5, v10, v15, m[(s8)],  m[(s9)]);                  \
        AEAD_B2B4_G(v1, v6, v11, v12, m[(s10)], m[(s11)]);                 \
        AEAD_B2B4_G(v2, v7, v8,  v13, m[(s12)], m[(s13)]);                 \
        AEAD_B2B4_G(v3, v4, v9,  v14, m[(s14)], m[(s15)]);                 \
    } while (0)

/* Compress `nblocks` 128-byte blocks for each of `lanes` independent messages
 * (lanes == 4).  States are gathered once at the top and scattered once at
 * the bottom; the per-block counter is identical across lanes and broadcasts.
 */
void aead_blake2b_avx2_blocks(uint64_t *states, const uint8_t *const *data,
                              size_t lanes, size_t nblocks)
{
    __m256i sv[8];
    __m256i m[16];
    __m256i t0, t1;
    size_t b;
    size_t w;
    size_t l;

    if (lanes != AEAD_B2B4_LANES || nblocks == 0u) {
        return;
    }

    for (w = 0u; w < 8u; w++) {
        memcpy(&sv[w], states + lanes * w, sizeof(sv[w]));
    }
    t0 = _mm256_setzero_si256();
    t1 = _mm256_setzero_si256();

    for (b = 0u; b < nblocks; b++) {
        const uint8_t *const *blk = data;
        __m256i v0 = sv[0];
        __m256i v1 = sv[1];
        __m256i v2 = sv[2];
        __m256i v3 = sv[3];
        __m256i v4 = sv[4];
        __m256i v5 = sv[5];
        __m256i v6 = sv[6];
        __m256i v7 = sv[7];
        __m256i iv0 = _mm256_set1_epi64x(0x6a09e667f3bcc908ull);
        __m256i iv1 = _mm256_set1_epi64x((int64_t)0xbb67ae8584caa73bull);
        __m256i iv2 = _mm256_set1_epi64x(0x3c6ef372fe94f82bull);
        __m256i iv3 = _mm256_set1_epi64x((int64_t)0xa54ff53a5f1d36f1ull);
        __m256i iv4 = _mm256_set1_epi64x(0x510e527fade682d1ull);
        __m256i iv5 = _mm256_set1_epi64x((int64_t)0x9b05688c2b3e6c1full);
        __m256i iv6 = _mm256_set1_epi64x(0x1f83d9abfb41bd6bull);
        __m256i iv7 = _mm256_set1_epi64x(0x5be0cd19137e2179ull);
        __m256i v8 = iv0;
        __m256i v9 = iv1;
        __m256i v10 = iv2;
        __m256i v11 = iv3;
        __m256i v12 = _mm256_xor_si256(iv4, t0);
        __m256i v13 = _mm256_xor_si256(iv5, t1);
        __m256i v14 = iv6;
        __m256i v15 = iv7;

        for (l = 0u; l < 16u; l++) {
            m[l] = _mm256_setr_epi64x(
                (int64_t)aead_load_le64(blk[0] + 128u * b + 8u * l),
                (int64_t)aead_load_le64(blk[1] + 128u * b + 8u * l),
                (int64_t)aead_load_le64(blk[2] + 128u * b + 8u * l),
                (int64_t)aead_load_le64(blk[3] + 128u * b + 8u * l));
        }

        AEAD_B2B4_ROUND(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
        AEAD_B2B4_ROUND(14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3);
        AEAD_B2B4_ROUND(11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4);
        AEAD_B2B4_ROUND(7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8);
        AEAD_B2B4_ROUND(9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13);
        AEAD_B2B4_ROUND(2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9);
        AEAD_B2B4_ROUND(12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11);
        AEAD_B2B4_ROUND(13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10);
        AEAD_B2B4_ROUND(6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5);
        AEAD_B2B4_ROUND(10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0);
        AEAD_B2B4_ROUND(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
        AEAD_B2B4_ROUND(14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3);

        __m256i f0 = _mm256_xor_si256(v0, v8);
        __m256i f1 = _mm256_xor_si256(v1, v9);
        __m256i f2 = _mm256_xor_si256(v2, v10);
        __m256i f3 = _mm256_xor_si256(v3, v11);
        __m256i f4 = _mm256_xor_si256(v4, v12);
        __m256i f5 = _mm256_xor_si256(v5, v13);
        __m256i f6 = _mm256_xor_si256(v6, v14);
        __m256i f7 = _mm256_xor_si256(v7, v15);

        sv[0] = _mm256_xor_si256(sv[0], f0);
        sv[1] = _mm256_xor_si256(sv[1], f1);
        sv[2] = _mm256_xor_si256(sv[2], f2);
        sv[3] = _mm256_xor_si256(sv[3], f3);
        sv[4] = _mm256_xor_si256(sv[4], f4);
        sv[5] = _mm256_xor_si256(sv[5], f5);
        sv[6] = _mm256_xor_si256(sv[6], f6);
        sv[7] = _mm256_xor_si256(sv[7], f7);

        t0 = _mm256_add_epi64(t0, _mm256_set1_epi64x(128));
        if (_mm256_movemask_epi8(_mm256_cmpeq_epi64(t0, _mm256_setzero_si256()))) {
            t1 = _mm256_add_epi64(t1, _mm256_set1_epi64x(1));
        }
    }

    for (w = 0u; w < 8u; w++) {
        memcpy(states + lanes * w, &sv[w], sizeof(sv[w]));
    }
}
