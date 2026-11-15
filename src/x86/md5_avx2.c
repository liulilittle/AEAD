/*
 * md5_avx2.c -- 4-lane parallel MD5 compression for AVX2 (internal kernel).
 *
 * LAYOUT
 * ------
 * Four __m256i registers hold the working variables of all four lanes, one
 * 32-bit lane each (elements 4..7 are zero and unused):
 *   a = (a0,a1,a2,a3), b = (b0,b1,b2,b3), ...
 * The state is row-major st4[4*r + k], r = lane, k = 0..3 (a,b,c,d), matching
 * aead_md5_x4_internal.h.  Lane r's block starts at data + 64*r.
 *
 * ALGORITHM
 * ---------
 * The standard MD5 compression (RFC 1321) in its register-rotation form, the
 * one used by every production implementation:
 *
 *   for i in 0..63:
 *     if i < 16:   F = (b & c) | (~b & d);        g = i
 *     elif i < 32: F = (d & b) | (~d & c);        g = (5i + 1) mod 16
 *     elif i < 48: F = b ^ c ^ d;                 g = (3i + 5) mod 16
 *     else:        F = c ^ (b | ~d);              g = (7i) mod 16
 *     F = F + a + T[i] + M[g]
 *     a = d; d = c; c = b; b = b + rotl(F, s[i])
 *
 * The message index g is the same permutation as the K table below, and the
 * shift amounts are the S table.  The rotation a=d; d=c; c=b is applied
 * explicitly so the four __m256i registers keep the same meaning every step
 * (no per-step renaming).
 *
 * WHY 4 LANES
 * -----------
 * MD5 is a serial dependency chain within one message, so a single stream
 * cannot be vectorised.  Four independent messages have no data dependence
 * between them: the lanes advance in lockstep and share every instruction.
 * That is ILP, not width, and it exists only for batch callers -- the
 * single-stream digest path stays on the portable kernel by design (see the
 * header).
 *
 * Copyright waived (CC0-1.0).
 */
#include <immintrin.h>

#include "../core/aead_md5_x4_internal.h"
#include "../core/aead_md5_avx2_internal.h"

#include "../core/aead_internal.h"

/* Load message word k of every lane (lane r's block is base + 64*r). */
static __m256i aead_md5x4_msg(const uint8_t *base, unsigned k)
{
    return _mm256_setr_epi32(
        (int)aead_load_le32(base + 64u * 0u + 4u * k),
        (int)aead_load_le32(base + 64u * 1u + 4u * k),
        (int)aead_load_le32(base + 64u * 2u + 4u * k),
        (int)aead_load_le32(base + 64u * 3u + 4u * k),
        0, 0, 0, 0);
}

static __m256i aead_md5x4_rotl(__m256i v, unsigned n)
{
    return _mm256_or_si256(_mm256_slli_epi32(v, (int)n),
                           _mm256_srli_epi32(v, (int)(32u - n)));
}

/* Round constants T[0..63], RFC 1321 section 3.4. */
static const uint32_t aead_md5x4_t[64] = {
    0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu,
    0xf57c0fafu, 0x4787c62au, 0xa8304613u, 0xfd469501u,
    0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu,
    0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u,
    0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau,
    0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
    0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu,
    0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au,
    0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu,
    0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
    0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u,
    0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
    0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u,
    0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
    0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u,
    0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u
};

/* Message-word index g per step, RFC 1321. */
static const unsigned aead_md5x4_g[64] = {
     0u,  1u,  2u,  3u,  4u,  5u,  6u,  7u,
     8u,  9u, 10u, 11u, 12u, 13u, 14u, 15u,
     1u,  6u, 11u,  0u,  5u, 10u, 15u,  4u,
     9u, 14u,  3u,  8u, 13u,  2u,  7u, 12u,
     5u,  8u, 11u, 14u,  1u,  4u,  7u, 10u,
    13u,  0u,  3u,  6u,  9u, 12u, 15u,  2u,
     0u,  7u, 14u,  5u, 12u,  3u, 10u,  1u,
     8u, 15u,  6u, 13u,  4u, 11u,  2u,  9u
};

/* Shift amounts per step, RFC 1321. */
static const unsigned aead_md5x4_s[64] = {
     7u, 12u, 17u, 22u,  7u, 12u, 17u, 22u,
     7u, 12u, 17u, 22u,  7u, 12u, 17u, 22u,
     5u,  9u, 14u, 20u,  5u,  9u, 14u, 20u,
     5u,  9u, 14u, 20u,  5u,  9u, 14u, 20u,
     4u, 11u, 16u, 23u,  4u, 11u, 16u, 23u,
     4u, 11u, 16u, 23u,  4u, 11u, 16u, 23u,
     6u, 10u, 15u, 21u,  6u, 10u, 15u, 21u,
     6u, 10u, 15u, 21u,  6u, 10u, 15u, 21u
};

static void aead_md5x4_block4(uint32_t st4[16], const uint8_t *data)
{
    __m256i a = _mm256_setr_epi32((int)st4[0], (int)st4[4], (int)st4[8],
                                  (int)st4[12], 0, 0, 0, 0);
    __m256i b = _mm256_setr_epi32((int)st4[1], (int)st4[5], (int)st4[9],
                                  (int)st4[13], 0, 0, 0, 0);
    __m256i c = _mm256_setr_epi32((int)st4[2], (int)st4[6], (int)st4[10],
                                  (int)st4[14], 0, 0, 0, 0);
    __m256i d = _mm256_setr_epi32((int)st4[3], (int)st4[7], (int)st4[11],
                                  (int)st4[15], 0, 0, 0, 0);
    unsigned i;

    for (i = 0u; i < 64u; i++) {
        __m256i m = aead_md5x4_msg(data, aead_md5x4_g[i]);
        __m256i t = _mm256_set1_epi32((int)aead_md5x4_t[i]);
        __m256i f;

        if (i < 16u) {
            /* F = (b & c) | (~b & d) */
            f = _mm256_or_si256(_mm256_and_si256(b, c),
                                _mm256_andnot_si256(b, d));
        } else if (i < 32u) {
            /* G = (d & b) | (~d & c) */
            f = _mm256_or_si256(_mm256_and_si256(d, b),
                                _mm256_andnot_si256(d, c));
        } else if (i < 48u) {
            /* H = b ^ c ^ d */
            f = _mm256_xor_si256(_mm256_xor_si256(b, c), d);
        } else {
            /* I = c ^ (b | ~d) */
            f = _mm256_xor_si256(c, _mm256_or_si256(
                b, _mm256_xor_si256(d, _mm256_set1_epi32(-1))));
        }

        /* f = f + a + T[i] + M[g] */
        f = _mm256_add_epi32(f, a);
        f = _mm256_add_epi32(f, t);
        f = _mm256_add_epi32(f, m);

        /* a = d; d = c; c = b; b = b + rotl(f, s[i]) */
        a = d;
        d = c;
        c = b;
        b = _mm256_add_epi32(b, aead_md5x4_rotl(f, aead_md5x4_s[i]));
    }

    /* state += (a, b, c, d) */
    a = _mm256_add_epi32(a, _mm256_setr_epi32((int)st4[0], (int)st4[4],
                                              (int)st4[8], (int)st4[12],
                                              0, 0, 0, 0));
    b = _mm256_add_epi32(b, _mm256_setr_epi32((int)st4[1], (int)st4[5],
                                              (int)st4[9], (int)st4[13],
                                              0, 0, 0, 0));
    c = _mm256_add_epi32(c, _mm256_setr_epi32((int)st4[2], (int)st4[6],
                                              (int)st4[10], (int)st4[14],
                                              0, 0, 0, 0));
    d = _mm256_add_epi32(d, _mm256_setr_epi32((int)st4[3], (int)st4[7],
                                              (int)st4[11], (int)st4[15],
                                              0, 0, 0, 0));

    {
        uint32_t out[8];

        _mm256_storeu_si256((__m256i *)(void *)out, a);
        st4[0] = out[0]; st4[4] = out[1]; st4[8] = out[2]; st4[12] = out[3];
        _mm256_storeu_si256((__m256i *)(void *)out, b);
        st4[1] = out[0]; st4[5] = out[1]; st4[9] = out[2]; st4[13] = out[3];
        _mm256_storeu_si256((__m256i *)(void *)out, c);
        st4[2] = out[0]; st4[6] = out[1]; st4[10] = out[2]; st4[14] = out[3];
        _mm256_storeu_si256((__m256i *)(void *)out, d);
        st4[3] = out[0]; st4[7] = out[1]; st4[11] = out[2]; st4[15] = out[3];
        aead_secure_zero(out, sizeof(out));
    }
}

static uint64_t g_md5_x4_calls;

uint64_t aead_md5_x4_calls(void)
{
    return g_md5_x4_calls;
}

void aead_md5_x4_reset_calls(void)
{
    g_md5_x4_calls = 0u;
}

void aead_md5_compress4_bulk(uint32_t st4[16], const uint8_t *data,
                             size_t nblocks)
{
    size_t b;

    /* Counted once per invocation: the test pins +1 for a 1-block and a
     * 4-block call alike, and a nblocks == 0 call counts as an invocation even
     * though it compresses nothing. */
    g_md5_x4_calls++;
    for (b = 0u; b < nblocks; b++) {
        aead_md5x4_block4(st4, data + 256u * b);
    }
}

/* ------------------------------------------------------------------ */
/* Single-stream tier (aead_md5_blocks_stream_avx2)                    */
/* ------------------------------------------------------------------ */

/*
 * One stream, `nblocks` consecutive blocks.  MD5's rounds are a serial
 * add/rotate/add chain, so they stay scalar; what this kernel removes is the
 * portable kernel's per-block state round trip (load 4 words, store 4 words)
 * and its per-block 16-word stack wipe.  The chaining value lives in four
 * scalars across the whole run and each message word is read directly from the
 * input block.
 */
void aead_md5_blocks_stream_avx2(uint32_t state[4], const uint8_t *data,
                                 size_t nblocks)
{
    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];
    size_t blk;

    for (blk = 0u; blk < nblocks; blk++) {
        const uint8_t *p = data + 64u * blk;
        uint32_t f;
        unsigned i;

        /* Reload the chaining value for every block: the four working variables
         * are rotated (a=d; d=c; c=b) inside the step loop, so the register
         * rotation cannot be carried across block boundaries the way a plain
         * counter would.  This matches aead_md5_compress() semantics exactly. */
        a = state[0];
        b = state[1];
        c = state[2];
        d = state[3];
        for (i = 0u; i < 64u; i++) {
            uint32_t m = aead_load_le32(p + 4u * aead_md5x4_g[i]);
            unsigned s = aead_md5x4_s[i];

            if (i < 16u) {
                f = (b & c) | (~b & d);
            } else if (i < 32u) {
                f = (d & b) | (~d & c);
            } else if (i < 48u) {
                f = b ^ c ^ d;
            } else {
                f = c ^ (b | ~d);
            }
            f += a + aead_md5x4_t[i] + m;
            a = d;
            d = c;
            c = b;
            b += (f << s) | (f >> (32u - s));
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
    }
}
