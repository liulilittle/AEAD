/*
 * blake2_soft.c -- BLAKE2b and BLAKE2s compression functions (RFC 7693).
 *
 * The unkeyed variants are implemented; the caller (digest_api.c) applies the
 * parameter-block XOR to h[0] and handles the final-block buffering rules.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_digest_internal.h"

#include <stddef.h>
#include <stdint.h>

/*
 * The BLAKE2 sigma permutation is NOT stored as a table any more.
 *
 * Both kernels below inline the ten rounds with compile-time message offsets.
 * Keeping a parallel table would let the two drift apart silently, and indexing
 * it at run time is exactly what made BLAKE2s 1.6x slower than OpenSSL (an
 * indirect index blocks unrolling and spills the message block to the stack).
 *
 * The expansion was generated from the original table by
 * .opencode/tmp/r36_gen_sigma.py, which asserts that each of the ten rows is a
 * permutation of 0..15 and that the rows match the inlined BLAKE2b rounds.  The
 * canonical table is in RFC 7693 section 2.7.
 */

static const uint64_t aead_blake2b_iv[8] = {
    0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull,
    0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull,
    0x510e527fade682d1ull, 0x9b05688c2b3e6c1full,
    0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull
};

static const uint32_t aead_blake2s_iv[8] = {
    0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
    0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
};

static uint64_t aead_blake2b_rotr(uint64_t x, unsigned n)
{
    return (x >> n) | (x << (64u - n));
}

static uint32_t aead_blake2s_rotr(uint32_t x, unsigned n)
{
    return (x >> n) | (x << (32u - n));
}

#define AEAD_B2S_G(a, b, c, d, x, y)                    \
    do {                                                \
        (a) = (a) + (b) + (x);                          \
        (d) = aead_blake2s_rotr((d) ^ (a), 16u);        \
        (c) = (c) + (d);                                \
        (b) = aead_blake2s_rotr((b) ^ (c), 12u);        \
        (a) = (a) + (b) + (y);                          \
        (d) = aead_blake2s_rotr((d) ^ (a), 8u);         \
        (c) = (c) + (d);                                \
        (b) = aead_blake2s_rotr((b) ^ (c), 7u);         \
    } while (0)

/*
 * Fully unrolled BLAKE2b compression.  The message words live in sixteen
 * register-resident locals (w0..w15) addressed through the AEAD_B2B_W macro,
 * so a round has no stack-temporary array, no per-word stack store, and no
 * dependent table lookup; each G folds its two message loads straight into
 * the ADDs.  The chaining state stays in locals across all blocks of a bulk
 * call.
 */
#define AEAD_B2B_W(n) w##n

#define AEAD_B2B_G_M(a, b, c, d, sx, sy)                                  \
    do {                                                                  \
        (a) = (a) + (b) + AEAD_B2B_W(sx);                                 \
        (d) = aead_blake2b_rotr((d) ^ (a), 32u);                          \
        (c) = (c) + (d);                                                  \
        (b) = aead_blake2b_rotr((b) ^ (c), 24u);                          \
        (a) = (a) + (b) + AEAD_B2B_W(sy);                                 \
        (d) = aead_blake2b_rotr((d) ^ (a), 16u);                          \
        (c) = (c) + (d);                                                  \
        (b) = aead_blake2b_rotr((b) ^ (c), 63u);                          \
    } while (0)

#define AEAD_B2B_ROUND(s0, s1, s2, s3, s4, s5, s6, s7,                   \
                       s8, s9, s10, s11, s12, s13, s14, s15)             \
    do {                                                                  \
        AEAD_B2B_G_M(v0, v4, v8,  v12, s0,  s1);                          \
        AEAD_B2B_G_M(v1, v5, v9,  v13, s2,  s3);                          \
        AEAD_B2B_G_M(v2, v6, v10, v14, s4,  s5);                          \
        AEAD_B2B_G_M(v3, v7, v11, v15, s6,  s7);                          \
        AEAD_B2B_G_M(v0, v5, v10, v15, s8,  s9);                          \
        AEAD_B2B_G_M(v1, v6, v11, v12, s10, s11);                         \
        AEAD_B2B_G_M(v2, v7, v8,  v13, s12, s13);                         \
        AEAD_B2B_G_M(v3, v4, v9,  v14, s14, s15);                         \
    } while (0)

static void aead_blake2b_blocks(uint64_t h[8], const uint8_t *data,
                                size_t nblocks, uint64_t t0, uint64_t t1,
                                int last)
{
    uint64_t h0 = h[0];
    uint64_t h1 = h[1];
    uint64_t h2 = h[2];
    uint64_t h3 = h[3];
    uint64_t h4 = h[4];
    uint64_t h5 = h[5];
    uint64_t h6 = h[6];
    uint64_t h7 = h[7];
    size_t b;

    for (b = 0u; b < nblocks; b++) {
        const uint8_t *block = data + 128u * b;
        uint64_t w0 = aead_load_le64(block + 0u * 8u);
        uint64_t w1 = aead_load_le64(block + 1u * 8u);
        uint64_t w2 = aead_load_le64(block + 2u * 8u);
        uint64_t w3 = aead_load_le64(block + 3u * 8u);
        uint64_t w4 = aead_load_le64(block + 4u * 8u);
        uint64_t w5 = aead_load_le64(block + 5u * 8u);
        uint64_t w6 = aead_load_le64(block + 6u * 8u);
        uint64_t w7 = aead_load_le64(block + 7u * 8u);
        uint64_t w8 = aead_load_le64(block + 8u * 8u);
        uint64_t w9 = aead_load_le64(block + 9u * 8u);
        uint64_t w10 = aead_load_le64(block + 10u * 8u);
        uint64_t w11 = aead_load_le64(block + 11u * 8u);
        uint64_t w12 = aead_load_le64(block + 12u * 8u);
        uint64_t w13 = aead_load_le64(block + 13u * 8u);
        uint64_t w14 = aead_load_le64(block + 14u * 8u);
        uint64_t w15 = aead_load_le64(block + 15u * 8u);
        uint64_t v0 = h0;
        uint64_t v1 = h1;
        uint64_t v2 = h2;
        uint64_t v3 = h3;
        uint64_t v4 = h4;
        uint64_t v5 = h5;
        uint64_t v6 = h6;
        uint64_t v7 = h7;
        uint64_t v8 = aead_blake2b_iv[0];
        uint64_t v9 = aead_blake2b_iv[1];
        uint64_t v10 = aead_blake2b_iv[2];
        uint64_t v11 = aead_blake2b_iv[3];
        uint64_t v12 = aead_blake2b_iv[4] ^ t0;
        uint64_t v13 = aead_blake2b_iv[5] ^ t1;
        uint64_t v14 = aead_blake2b_iv[6];
        uint64_t v15 = aead_blake2b_iv[7];

        if (last != 0 && b + 1u == nblocks) {
            v14 = ~v14;
        }

        AEAD_B2B_ROUND(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
        AEAD_B2B_ROUND(14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3);
        AEAD_B2B_ROUND(11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4);
        AEAD_B2B_ROUND(7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8);
        AEAD_B2B_ROUND(9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13);
        AEAD_B2B_ROUND(2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9);
        AEAD_B2B_ROUND(12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11);
        AEAD_B2B_ROUND(13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10);
        AEAD_B2B_ROUND(6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5);
        AEAD_B2B_ROUND(10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0);
        AEAD_B2B_ROUND(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
        AEAD_B2B_ROUND(14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3);

        h0 = v0 ^ v8 ^ h0;
        h1 = v1 ^ v9 ^ h1;
        h2 = v2 ^ v10 ^ h2;
        h3 = v3 ^ v11 ^ h3;
        h4 = v4 ^ v12 ^ h4;
        h5 = v5 ^ v13 ^ h5;
        h6 = v6 ^ v14 ^ h6;
        h7 = v7 ^ v15 ^ h7;

        t0 += 128u;
        if (t0 < 128u) {
            t1++;
        }
    }

    h[0] = h0;
    h[1] = h1;
    h[2] = h2;
    h[3] = h3;
    h[4] = h4;
    h[5] = h5;
    h[6] = h6;
    h[7] = h7;
}

void aead_blake2b_compress(uint64_t h[8], const uint8_t block[128],
                           uint64_t t0, uint64_t t1, int last)
{
    aead_blake2b_blocks(h, block, 1u, t0, t1, last);
}

void aead_blake2b_compress_bulk(uint64_t h[8], const uint8_t *data,
                                size_t nblocks, uint64_t t0, uint64_t t1)
{
    aead_blake2b_blocks(h, data, nblocks, t0, t1, 0);
}

/*
 * Fully unrolled BLAKE2s, mirroring the BLAKE2b kernel above.
 *
 * Why this shape: the previous implementation indexed a stack-resident m[16]
 * through a runtime table (aead_blake2_sigma[r]) inside a loop over the ten
 * rounds.  That is the same defect pattern that cost SHA-3 2x before T86: an
 * indirect index blocks unrolling, so every message word becomes a real load
 * from a spilled array, and the chaining state lives in memory between rounds.
 * BLAKE2b had already been written the other way (constant sigma inlined, state
 * in locals), which is why BLAKE2b measured 1.08-1.11x against OpenSSL while
 * BLAKE2s measured 0.63x.  The rounds below are generated from the same sigma
 * table by .opencode/tmp/r36_gen_sigma.py, which also verifies that all ten
 * rows are permutations and that they match the inlined BLAKE2b rounds.
 *
 * Message words are addressed as aead_load_le32(block + 4u * N) with a
 * compile-time N, so each G needs no temporary array and the loads fold into
 * the two ADDs.
 */
#define AEAD_B2S_G_M(a, b, c, d, sx, sy)                                  \
    do {                                                                  \
        (a) = (a) + (b) + aead_load_le32(block + 4u * (sx));              \
        (d) = aead_blake2s_rotr((d) ^ (a), 16u);                          \
        (c) = (c) + (d);                                                  \
        (b) = aead_blake2s_rotr((b) ^ (c), 12u);                          \
        (a) = (a) + (b) + aead_load_le32(block + 4u * (sy));              \
        (d) = aead_blake2s_rotr((d) ^ (a), 8u);                           \
        (c) = (c) + (d);                                                  \
        (b) = aead_blake2s_rotr((b) ^ (c), 7u);                           \
    } while (0)

static void aead_blake2s_blocks(uint32_t h[8], const uint8_t *data,
                                size_t nblocks, uint32_t t0, uint32_t t1,
                                int last)
{
    uint32_t h0 = h[0];
    uint32_t h1 = h[1];
    uint32_t h2 = h[2];
    uint32_t h3 = h[3];
    uint32_t h4 = h[4];
    uint32_t h5 = h[5];
    uint32_t h6 = h[6];
    uint32_t h7 = h[7];
    size_t b;

    for (b = 0u; b < nblocks; b++) {
        const uint8_t *block = data + 64u * b;
        uint32_t v0 = h0;
        uint32_t v1 = h1;
        uint32_t v2 = h2;
        uint32_t v3 = h3;
        uint32_t v4 = h4;
        uint32_t v5 = h5;
        uint32_t v6 = h6;
        uint32_t v7 = h7;
        uint32_t v8 = aead_blake2s_iv[0];
        uint32_t v9 = aead_blake2s_iv[1];
        uint32_t v10 = aead_blake2s_iv[2];
        uint32_t v11 = aead_blake2s_iv[3];
        uint32_t v12 = aead_blake2s_iv[4] ^ t0;
        uint32_t v13 = aead_blake2s_iv[5] ^ t1;
        uint32_t v14 = aead_blake2s_iv[6];
        uint32_t v15 = aead_blake2s_iv[7];

        if (last != 0 && b + 1u == nblocks) {
            v14 = ~v14;
        }

        /* round 0 */
        AEAD_B2S_G_M(v0, v4, v8, v12, 0, 1);
        AEAD_B2S_G_M(v1, v5, v9, v13, 2, 3);
        AEAD_B2S_G_M(v2, v6, v10, v14, 4, 5);
        AEAD_B2S_G_M(v3, v7, v11, v15, 6, 7);
        AEAD_B2S_G_M(v0, v5, v10, v15, 8, 9);
        AEAD_B2S_G_M(v1, v6, v11, v12, 10, 11);
        AEAD_B2S_G_M(v2, v7, v8, v13, 12, 13);
        AEAD_B2S_G_M(v3, v4, v9, v14, 14, 15);
        /* round 1 */
        AEAD_B2S_G_M(v0, v4, v8, v12, 14, 10);
        AEAD_B2S_G_M(v1, v5, v9, v13, 4, 8);
        AEAD_B2S_G_M(v2, v6, v10, v14, 9, 15);
        AEAD_B2S_G_M(v3, v7, v11, v15, 13, 6);
        AEAD_B2S_G_M(v0, v5, v10, v15, 1, 12);
        AEAD_B2S_G_M(v1, v6, v11, v12, 0, 2);
        AEAD_B2S_G_M(v2, v7, v8, v13, 11, 7);
        AEAD_B2S_G_M(v3, v4, v9, v14, 5, 3);
        /* round 2 */
        AEAD_B2S_G_M(v0, v4, v8, v12, 11, 8);
        AEAD_B2S_G_M(v1, v5, v9, v13, 12, 0);
        AEAD_B2S_G_M(v2, v6, v10, v14, 5, 2);
        AEAD_B2S_G_M(v3, v7, v11, v15, 15, 13);
        AEAD_B2S_G_M(v0, v5, v10, v15, 10, 14);
        AEAD_B2S_G_M(v1, v6, v11, v12, 3, 6);
        AEAD_B2S_G_M(v2, v7, v8, v13, 7, 1);
        AEAD_B2S_G_M(v3, v4, v9, v14, 9, 4);
        /* round 3 */
        AEAD_B2S_G_M(v0, v4, v8, v12, 7, 9);
        AEAD_B2S_G_M(v1, v5, v9, v13, 3, 1);
        AEAD_B2S_G_M(v2, v6, v10, v14, 13, 12);
        AEAD_B2S_G_M(v3, v7, v11, v15, 11, 14);
        AEAD_B2S_G_M(v0, v5, v10, v15, 2, 6);
        AEAD_B2S_G_M(v1, v6, v11, v12, 5, 10);
        AEAD_B2S_G_M(v2, v7, v8, v13, 4, 0);
        AEAD_B2S_G_M(v3, v4, v9, v14, 15, 8);
        /* round 4 */
        AEAD_B2S_G_M(v0, v4, v8, v12, 9, 0);
        AEAD_B2S_G_M(v1, v5, v9, v13, 5, 7);
        AEAD_B2S_G_M(v2, v6, v10, v14, 2, 4);
        AEAD_B2S_G_M(v3, v7, v11, v15, 10, 15);
        AEAD_B2S_G_M(v0, v5, v10, v15, 14, 1);
        AEAD_B2S_G_M(v1, v6, v11, v12, 11, 12);
        AEAD_B2S_G_M(v2, v7, v8, v13, 6, 8);
        AEAD_B2S_G_M(v3, v4, v9, v14, 3, 13);
        /* round 5 */
        AEAD_B2S_G_M(v0, v4, v8, v12, 2, 12);
        AEAD_B2S_G_M(v1, v5, v9, v13, 6, 10);
        AEAD_B2S_G_M(v2, v6, v10, v14, 0, 11);
        AEAD_B2S_G_M(v3, v7, v11, v15, 8, 3);
        AEAD_B2S_G_M(v0, v5, v10, v15, 4, 13);
        AEAD_B2S_G_M(v1, v6, v11, v12, 7, 5);
        AEAD_B2S_G_M(v2, v7, v8, v13, 15, 14);
        AEAD_B2S_G_M(v3, v4, v9, v14, 1, 9);
        /* round 6 */
        AEAD_B2S_G_M(v0, v4, v8, v12, 12, 5);
        AEAD_B2S_G_M(v1, v5, v9, v13, 1, 15);
        AEAD_B2S_G_M(v2, v6, v10, v14, 14, 13);
        AEAD_B2S_G_M(v3, v7, v11, v15, 4, 10);
        AEAD_B2S_G_M(v0, v5, v10, v15, 0, 7);
        AEAD_B2S_G_M(v1, v6, v11, v12, 6, 3);
        AEAD_B2S_G_M(v2, v7, v8, v13, 9, 2);
        AEAD_B2S_G_M(v3, v4, v9, v14, 8, 11);
        /* round 7 */
        AEAD_B2S_G_M(v0, v4, v8, v12, 13, 11);
        AEAD_B2S_G_M(v1, v5, v9, v13, 7, 14);
        AEAD_B2S_G_M(v2, v6, v10, v14, 12, 1);
        AEAD_B2S_G_M(v3, v7, v11, v15, 3, 9);
        AEAD_B2S_G_M(v0, v5, v10, v15, 5, 0);
        AEAD_B2S_G_M(v1, v6, v11, v12, 15, 4);
        AEAD_B2S_G_M(v2, v7, v8, v13, 8, 6);
        AEAD_B2S_G_M(v3, v4, v9, v14, 2, 10);
        /* round 8 */
        AEAD_B2S_G_M(v0, v4, v8, v12, 6, 15);
        AEAD_B2S_G_M(v1, v5, v9, v13, 14, 9);
        AEAD_B2S_G_M(v2, v6, v10, v14, 11, 3);
        AEAD_B2S_G_M(v3, v7, v11, v15, 0, 8);
        AEAD_B2S_G_M(v0, v5, v10, v15, 12, 2);
        AEAD_B2S_G_M(v1, v6, v11, v12, 13, 7);
        AEAD_B2S_G_M(v2, v7, v8, v13, 1, 4);
        AEAD_B2S_G_M(v3, v4, v9, v14, 10, 5);
        /* round 9 */
        AEAD_B2S_G_M(v0, v4, v8, v12, 10, 2);
        AEAD_B2S_G_M(v1, v5, v9, v13, 8, 4);
        AEAD_B2S_G_M(v2, v6, v10, v14, 7, 6);
        AEAD_B2S_G_M(v3, v7, v11, v15, 1, 5);
        AEAD_B2S_G_M(v0, v5, v10, v15, 15, 11);
        AEAD_B2S_G_M(v1, v6, v11, v12, 9, 14);
        AEAD_B2S_G_M(v2, v7, v8, v13, 3, 12);
        AEAD_B2S_G_M(v3, v4, v9, v14, 13, 0);

        h0 = v0 ^ v8 ^ h0;
        h1 = v1 ^ v9 ^ h1;
        h2 = v2 ^ v10 ^ h2;
        h3 = v3 ^ v11 ^ h3;
        h4 = v4 ^ v12 ^ h4;
        h5 = v5 ^ v13 ^ h5;
        h6 = v6 ^ v14 ^ h6;
        h7 = v7 ^ v15 ^ h7;

        t0 += 64u;
        if (t0 < 64u) {
            t1++;
        }
    }

    h[0] = h0;
    h[1] = h1;
    h[2] = h2;
    h[3] = h3;
    h[4] = h4;
    h[5] = h5;
    h[6] = h6;
    h[7] = h7;
}

void aead_blake2s_compress(uint32_t h[8], const uint8_t block[64],
                           uint32_t t0, uint32_t t1, int last)
{
    aead_blake2s_blocks(h, block, 1u, t0, t1, last);
}

void aead_blake2s_compress_bulk(uint32_t h[8], const uint8_t *data,
                                size_t nblocks, uint32_t t0, uint32_t t1)
{
    aead_blake2s_blocks(h, data, nblocks, t0, t1, 0);
}
