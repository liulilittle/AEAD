/*
 * ctr_vaes.c -- VAES backend: 8 blocks per iteration in 256-bit registers.
 *
 * VAES extends aesenc/aesdec to ymm and zmm.  This file uses the ymm form, so
 * each register carries two independent 128-bit AES lanes and four registers
 * cover eight blocks.  That is the same unroll depth as the AVX2 kernel, but
 * with half the register pressure and one instruction per two blocks, so it
 * leaves more slots for the counter arithmetic.
 *
 * The 512-bit form lives in ctr_vaes512.c; it needs AVX-512F/VL/BW as well as
 * VAES and is gated separately.
 *
 * Counter.  Same contract as every other backend (the portable 128-bit
 * big-endian increment): inside a chunk the low 32 bits are kept native in
 * dword 3 of each 128-bit lane, incremented with vpaddd so nothing can carry
 * into the nonce, and converted back to big-endian with one vpshufb per
 * register.  A chunk whose low 32 bits would wrap is left to the scalar path.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>

#define AEAD_VAES_WAYS 8

static __m256i ctr_bswap256(void)
{
    return _mm256_setr_epi8(
        0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13, 12,
        0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13, 12);
}

/* Offsets for the two 128-bit lanes of one ymm: blocks (base, base + 1). */
static __m256i ctr_offsets_pair(int base)
{
    return _mm256_set_epi32(base + 1, 0, 0, 0, base, 0, 0, 0);
}

static void ctr_add_be(uint8_t ctr[16], uint64_t n)
{
    uint64_t lo = aead_load_be64(ctr + 8) + n;

    aead_store_be64(ctr + 8, lo);
    if (lo < n) {
        aead_store_be64(ctr, aead_load_be64(ctr) + 1u);
    }
}

/* ------------------------------------------------------------------ */
/* Single block                                                        */
/* ------------------------------------------------------------------ */

void aead_vaes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                             const uint8_t *rk, unsigned rounds)
{
    __m128i b = _mm_xor_si128(
        _mm_loadu_si128((const __m128i *)(const void *)in),
        _mm_loadu_si128((const __m128i *)(const void *)rk));
    unsigned r;

    for (r = 1u; r < rounds; r++) {
        b = _mm_aesenc_si128(
            b, _mm_loadu_si128((const __m128i *)(const void *)(rk + 16u * r)));
    }
    b = _mm_aesenclast_si128(
        b, _mm_loadu_si128((const __m128i *)(const void *)(rk + 16u * rounds)));
    _mm_storeu_si128((__m128i *)(void *)out, b);
}

void aead_vaes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                             const uint8_t *rk, unsigned rounds)
{
    __m128i b = _mm_xor_si128(
        _mm_loadu_si128((const __m128i *)(const void *)in),
        _mm_loadu_si128((const __m128i *)(const void *)(rk + 16u * rounds)));
    unsigned r;

    for (r = rounds; r > 1u; r--) {
        b = _mm_aesdec_si128(
            b, _mm_aesimc_si128(_mm_loadu_si128(
                   (const __m128i *)(const void *)(rk + 16u * (r - 1u)))));
    }
    b = _mm_aesdeclast_si128(
        b, _mm_loadu_si128((const __m128i *)(const void *)rk));
    _mm_storeu_si128((__m128i *)(void *)out, b);
}

/* ------------------------------------------------------------------ */
/* CTR                                                                 */
/* ------------------------------------------------------------------ */

/* Four ymm registers hold eight blocks: reg j covers blocks 2j and 2j+1. */
static void vaes8_encrypt(__m256i v[4], const uint8_t *rk, unsigned rounds)
{
    __m256i k = _mm256_broadcastsi128_si256(
        _mm_loadu_si128((const __m128i *)(const void *)rk));
    unsigned i;
    unsigned r;

    for (i = 0u; i < 4u; i++) {
        v[i] = _mm256_xor_si256(v[i], k);
    }
    for (r = 1u; r < rounds; r++) {
        k = _mm256_broadcastsi128_si256(_mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * r)));
        for (i = 0u; i < 4u; i++) {
            v[i] = _mm256_aesenc_epi128(v[i], k);
        }
    }
    k = _mm256_broadcastsi128_si256(_mm_loadu_si128(
        (const __m128i *)(const void *)(rk + 16u * rounds)));
    for (i = 0u; i < 4u; i++) {
        v[i] = _mm256_aesenclast_epi128(v[i], k);
    }
}

void aead_vaes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                   uint8_t ctr[16], const uint8_t *rk, unsigned rounds)
{
    const __m256i bs = ctr_bswap256();
    size_t off = 0u;

    while (off + 128u <= len) {
        uint32_t c32 = aead_load_be32(ctr + 12);
        __m256i base = _mm256_broadcastsi128_si256(_mm_shuffle_epi8(
            _mm_loadu_si128((const __m128i *)(const void *)ctr),
            _mm256_castsi256_si128(bs)));
        __m256i v[4];
        unsigned j;

        if ((uint64_t)c32 + 7u > 0xffffffffu) {
            break;      /* low 32 bits would wrap inside this chunk */
        }
        /* Hand-unrolled: gcc does not reliably unroll a 4-iteration loop whose
         * body builds a fresh broadcast constant each pass. */
        v[0] = _mm256_shuffle_epi8(
            _mm256_add_epi32(base, ctr_offsets_pair(0)), bs);
        v[1] = _mm256_shuffle_epi8(
            _mm256_add_epi32(base, ctr_offsets_pair(2)), bs);
        v[2] = _mm256_shuffle_epi8(
            _mm256_add_epi32(base, ctr_offsets_pair(4)), bs);
        v[3] = _mm256_shuffle_epi8(
            _mm256_add_epi32(base, ctr_offsets_pair(6)), bs);
        vaes8_encrypt(v, rk, rounds);
        for (j = 0u; j < 4u; j++) {
            __m256i p = _mm256_loadu_si256(
                (const __m256i *)(const void *)(in + off + 32u * j));

            _mm256_storeu_si256((__m256i *)(void *)(out + off + 32u * j),
                                _mm256_xor_si256(p, v[j]));
        }
        ctr_add_be(ctr, AEAD_VAES_WAYS);
        off += 128u;
    }

    while (off < len) {
        uint8_t ks[16];
        size_t n = len - off;
        size_t i;

        if (n > 16u) {
            n = 16u;
        }
        aead_vaes_encrypt_block(ks, ctr, rk, rounds);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        aead_aes_inc_ctr(ctr);
        off += 16u;
    }
}

/* ------------------------------------------------------------------ */
/* CBC                                                                 */
/* ------------------------------------------------------------------ */

void aead_vaes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                           uint8_t iv[16], const uint8_t *rk, unsigned rounds)
{
    __m128i chain = _mm_loadu_si128((const __m128i *)(const void *)iv);
    size_t off;

    for (off = 0u; off + 16u <= len; off += 16u) {
        __m128i b = _mm_xor_si128(
            _mm_loadu_si128((const __m128i *)(const void *)(in + off)), chain);
        unsigned r;

        b = _mm_xor_si128(
            b, _mm_loadu_si128((const __m128i *)(const void *)rk));
        for (r = 1u; r < rounds; r++) {
            b = _mm_aesenc_si128(b, _mm_loadu_si128(
                (const __m128i *)(const void *)(rk + 16u * r)));
        }
        chain = _mm_aesenclast_si128(b, _mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * rounds)));
        _mm_storeu_si128((__m128i *)(void *)(out + off), chain);
    }
    _mm_storeu_si128((__m128i *)(void *)iv, chain);
    aead_secure_zero(&chain, sizeof(chain));
}

void aead_vaes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                           uint8_t iv[16], const uint8_t *rk, unsigned rounds)
{
    __m128i chain = _mm_loadu_si128((const __m128i *)(const void *)iv);
    __m128i dk0 = _mm_loadu_si128(
        (const __m128i *)(const void *)(rk + 16u * rounds));
    size_t off = 0u;
    unsigned r;

    while (off + 128u <= len) {
        __m256i c[4];
        __m256i prev[4];
        unsigned j;

        /* Two blocks per ymm: c[j] covers ciphertext blocks 2j, 2j+1.
         * prev[] is built from the RAW ciphertext before any key XOR. */
        for (j = 0u; j < 4u; j++) {
            c[j] = _mm256_loadu_si256(
                (const __m256i *)(const void *)(in + off + 32u * j));
        }
        prev[0] = _mm256_set_m128i(_mm256_castsi256_si128(c[0]), chain);
        prev[1] = _mm256_set_m128i(_mm256_castsi256_si128(c[1]),
                                   _mm256_extracti128_si256(c[0], 1));
        prev[2] = _mm256_set_m128i(_mm256_castsi256_si128(c[2]),
                                   _mm256_extracti128_si256(c[1], 1));
        prev[3] = _mm256_set_m128i(_mm256_castsi256_si128(c[3]),
                                   _mm256_extracti128_si256(c[2], 1));

        for (j = 0u; j < 4u; j++) {
            c[j] = _mm256_xor_si256(c[j], _mm256_broadcastsi128_si256(dk0));
        }
        for (r = rounds; r > 1u; r--) {
            __m256i k = _mm256_broadcastsi128_si256(_mm_aesimc_si128(
                _mm_loadu_si128((const __m128i *)(const void *)
                                (rk + 16u * (r - 1u)))));

            for (j = 0u; j < 4u; j++) {
                c[j] = _mm256_aesdec_epi128(c[j], k);
            }
        }
        {
            __m256i k = _mm256_broadcastsi128_si256(
                _mm_loadu_si128((const __m128i *)(const void *)rk));

            for (j = 0u; j < 4u; j++) {
                c[j] = _mm256_aesdeclast_epi128(c[j], k);
                _mm256_storeu_si256(
                    (__m256i *)(void *)(out + off + 32u * j),
                    _mm256_xor_si256(c[j], prev[j]));
            }
        }
        /* The last ciphertext block (block 7 of the chunk) becomes the next
         * chaining value.  A 16-byte load is required: a 32-byte load at
         * offset 112 would read past the chunk. */
        chain = _mm_loadu_si128(
            (const __m128i *)(const void *)(in + off + 112u));
        off += 128u;
    }

    while (off + 16u <= len) {
        __m128i c = _mm_loadu_si128(
            (const __m128i *)(const void *)(in + off));
        __m128i b = _mm_xor_si128(c, dk0);

        for (r = rounds; r > 1u; r--) {
            b = _mm_aesdec_si128(b, _mm_aesimc_si128(_mm_loadu_si128(
                (const __m128i *)(const void *)(rk + 16u * (r - 1u)))));
        }
        b = _mm_aesdeclast_si128(
            b, _mm_loadu_si128((const __m128i *)(const void *)rk));
        _mm_storeu_si128((__m128i *)(void *)(out + off),
                         _mm_xor_si128(b, chain));
        chain = c;
        off += 16u;
    }

    _mm_storeu_si128((__m128i *)(void *)iv, chain);
    aead_secure_zero(&chain, sizeof(chain));
}
