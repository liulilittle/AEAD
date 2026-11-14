/*
 * md5_soft.c -- MD5 (RFC 1321) compression function.
 *
 * MD5 is provided only for legacy interoperability (digest of existing
 * artifacts); it is never used for authentication.  The compression function
 * is a straight transcription of RFC 1321 section 3.4.
 *
 * Every one of the 64 steps is a serial dependency: the whole function is one
 * chain of add/rotate/add, so the only thing that matters is how many
 * instructions the compiler puts between two consecutive steps.  The steps are
 * therefore fully unrolled with the round constants as immediate operands and
 * the message word selected by a compile-time index; the previous byte-at-a-time
 * loop with a data-dependent `g` index and a table lookup for `s` cost ~1.4 cpb
 * more than the unrolled form on this host.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_digest_internal.h"

#include <stddef.h>
#include <stdint.h>

static const uint32_t aead_md5_t[64] = {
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

static uint32_t aead_md5_rotl(uint32_t x, unsigned n)
{
    return (x << n) | (x >> (32u - n));
}

void aead_md5_compress_bulk(uint32_t state[4], const uint8_t *data,
                            size_t nblocks);

#define AEAD_MD5_F1(x, y, z) ((z) ^ ((x) & ((y) ^ (z))))
#define AEAD_MD5_F2(x, y, z) ((y) ^ ((z) & ((x) ^ (y))))
#define AEAD_MD5_F3(x, y, z) ((x) ^ (y) ^ (z))
#define AEAD_MD5_F4(x, y, z) ((y) ^ ((x) | ~(z)))

#define AEAD_MD5_STEP(f, a, b, c, d, x, t, s)                              \
    do {                                                                   \
        (a) += f((b), (c), (d)) + ((x) + aead_md5_t[(t)]);                  \
        (a) = aead_md5_rotl((a), (s)) + (b);                                \
    } while (0)

static void aead_md5_block(uint32_t state[4], const uint8_t *block)
{
    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];
    uint32_t m[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        m[i] = aead_load_le32(block + 4u * i);
    }

#define AEAD_MD5_S(f, a, b, c, d, k, t, s)                                 \
    AEAD_MD5_STEP(f, a, b, c, d, m[k], t, s)

    AEAD_MD5_S(AEAD_MD5_F1, a, b, c, d,  0,  0,  7u);
    AEAD_MD5_S(AEAD_MD5_F1, d, a, b, c,  1,  1, 12u);
    AEAD_MD5_S(AEAD_MD5_F1, c, d, a, b,  2,  2, 17u);
    AEAD_MD5_S(AEAD_MD5_F1, b, c, d, a,  3,  3, 22u);
    AEAD_MD5_S(AEAD_MD5_F1, a, b, c, d,  4,  4,  7u);
    AEAD_MD5_S(AEAD_MD5_F1, d, a, b, c,  5,  5, 12u);
    AEAD_MD5_S(AEAD_MD5_F1, c, d, a, b,  6,  6, 17u);
    AEAD_MD5_S(AEAD_MD5_F1, b, c, d, a,  7,  7, 22u);
    AEAD_MD5_S(AEAD_MD5_F1, a, b, c, d,  8,  8,  7u);
    AEAD_MD5_S(AEAD_MD5_F1, d, a, b, c,  9,  9, 12u);
    AEAD_MD5_S(AEAD_MD5_F1, c, d, a, b, 10, 10, 17u);
    AEAD_MD5_S(AEAD_MD5_F1, b, c, d, a, 11, 11, 22u);
    AEAD_MD5_S(AEAD_MD5_F1, a, b, c, d, 12, 12,  7u);
    AEAD_MD5_S(AEAD_MD5_F1, d, a, b, c, 13, 13, 12u);
    AEAD_MD5_S(AEAD_MD5_F1, c, d, a, b, 14, 14, 17u);
    AEAD_MD5_S(AEAD_MD5_F1, b, c, d, a, 15, 15, 22u);

    AEAD_MD5_S(AEAD_MD5_F2, a, b, c, d,  1, 16,  5u);
    AEAD_MD5_S(AEAD_MD5_F2, d, a, b, c,  6, 17,  9u);
    AEAD_MD5_S(AEAD_MD5_F2, c, d, a, b, 11, 18, 14u);
    AEAD_MD5_S(AEAD_MD5_F2, b, c, d, a,  0, 19, 20u);
    AEAD_MD5_S(AEAD_MD5_F2, a, b, c, d,  5, 20,  5u);
    AEAD_MD5_S(AEAD_MD5_F2, d, a, b, c, 10, 21,  9u);
    AEAD_MD5_S(AEAD_MD5_F2, c, d, a, b, 15, 22, 14u);
    AEAD_MD5_S(AEAD_MD5_F2, b, c, d, a,  4, 23, 20u);
    AEAD_MD5_S(AEAD_MD5_F2, a, b, c, d,  9, 24,  5u);
    AEAD_MD5_S(AEAD_MD5_F2, d, a, b, c, 14, 25,  9u);
    AEAD_MD5_S(AEAD_MD5_F2, c, d, a, b,  3, 26, 14u);
    AEAD_MD5_S(AEAD_MD5_F2, b, c, d, a,  8, 27, 20u);
    AEAD_MD5_S(AEAD_MD5_F2, a, b, c, d, 13, 28,  5u);
    AEAD_MD5_S(AEAD_MD5_F2, d, a, b, c,  2, 29,  9u);
    AEAD_MD5_S(AEAD_MD5_F2, c, d, a, b,  7, 30, 14u);
    AEAD_MD5_S(AEAD_MD5_F2, b, c, d, a, 12, 31, 20u);

    AEAD_MD5_S(AEAD_MD5_F3, a, b, c, d,  5, 32,  4u);
    AEAD_MD5_S(AEAD_MD5_F3, d, a, b, c,  8, 33, 11u);
    AEAD_MD5_S(AEAD_MD5_F3, c, d, a, b, 11, 34, 16u);
    AEAD_MD5_S(AEAD_MD5_F3, b, c, d, a, 14, 35, 23u);
    AEAD_MD5_S(AEAD_MD5_F3, a, b, c, d,  1, 36,  4u);
    AEAD_MD5_S(AEAD_MD5_F3, d, a, b, c,  4, 37, 11u);
    AEAD_MD5_S(AEAD_MD5_F3, c, d, a, b,  7, 38, 16u);
    AEAD_MD5_S(AEAD_MD5_F3, b, c, d, a, 10, 39, 23u);
    AEAD_MD5_S(AEAD_MD5_F3, a, b, c, d, 13, 40,  4u);
    AEAD_MD5_S(AEAD_MD5_F3, d, a, b, c,  0, 41, 11u);
    AEAD_MD5_S(AEAD_MD5_F3, c, d, a, b,  3, 42, 16u);
    AEAD_MD5_S(AEAD_MD5_F3, b, c, d, a,  6, 43, 23u);
    AEAD_MD5_S(AEAD_MD5_F3, a, b, c, d,  9, 44,  4u);
    AEAD_MD5_S(AEAD_MD5_F3, d, a, b, c, 12, 45, 11u);
    AEAD_MD5_S(AEAD_MD5_F3, c, d, a, b, 15, 46, 16u);
    AEAD_MD5_S(AEAD_MD5_F3, b, c, d, a,  2, 47, 23u);

    AEAD_MD5_S(AEAD_MD5_F4, a, b, c, d,  0, 48,  6u);
    AEAD_MD5_S(AEAD_MD5_F4, d, a, b, c,  7, 49, 10u);
    AEAD_MD5_S(AEAD_MD5_F4, c, d, a, b, 14, 50, 15u);
    AEAD_MD5_S(AEAD_MD5_F4, b, c, d, a,  5, 51, 21u);
    AEAD_MD5_S(AEAD_MD5_F4, a, b, c, d, 12, 52,  6u);
    AEAD_MD5_S(AEAD_MD5_F4, d, a, b, c,  3, 53, 10u);
    AEAD_MD5_S(AEAD_MD5_F4, c, d, a, b, 10, 54, 15u);
    AEAD_MD5_S(AEAD_MD5_F4, b, c, d, a,  1, 55, 21u);
    AEAD_MD5_S(AEAD_MD5_F4, a, b, c, d,  8, 56,  6u);
    AEAD_MD5_S(AEAD_MD5_F4, d, a, b, c, 15, 57, 10u);
    AEAD_MD5_S(AEAD_MD5_F4, c, d, a, b,  6, 58, 15u);
    AEAD_MD5_S(AEAD_MD5_F4, b, c, d, a, 13, 59, 21u);
    AEAD_MD5_S(AEAD_MD5_F4, a, b, c, d,  4, 60,  6u);
    AEAD_MD5_S(AEAD_MD5_F4, d, a, b, c, 11, 61, 10u);
    AEAD_MD5_S(AEAD_MD5_F4, c, d, a, b,  2, 62, 15u);
    AEAD_MD5_S(AEAD_MD5_F4, b, c, d, a,  9, 63, 21u);

#undef AEAD_MD5_S

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;

    aead_secure_zero(m, sizeof(m));
}

void aead_md5_compress(uint32_t state[4], const uint8_t block[64])
{
    aead_md5_block(state, block);
}

void aead_md5_compress_bulk(uint32_t state[4], const uint8_t *data,
                            size_t nblocks)
{
    size_t b;

    for (b = 0u; b < nblocks; b++) {
        aead_md5_block(state, data + 64u * b);
    }
}
