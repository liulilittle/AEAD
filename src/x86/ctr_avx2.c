/*
 * ctr_avx2.c -- AVX2 backend: 8-way AES-CTR and CBC.
 *
 * AVX2 has no AES instruction that operates on a 256-bit register (that is
 * VAES, a separate feature), so the eight AES lanes stay in eight xmm
 * registers and only the counter arithmetic and the loads/stores use ymm.
 * The point of the eight-way unroll is latency hiding: aesenc has ~4 cycle
 * latency and 2/cycle throughput, so one dependent chain runs at 4 cycles per
 * block while eight interleaved chains saturate both AES units.
 *
 * Counter representation.  The table's aes_ctr contract is the portable one
 * (aead_aes_ctr_soft): the whole 128-bit counter is incremented, big-endian,
 * with the carry propagating out of the low 64 bits.  Inside a chunk the low
 * 32 bits are kept in native order in dword 3 of every lane, so one paddd
 * increments a lane without touching the nonce, and one pshufb per register
 * restores the big-endian block AES consumes.  A chunk is taken by the vector
 * path only when its low 32 bits cannot wrap inside the chunk; otherwise the
 * scalar path handles it, so the carry out of dword 15 stays exact.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>

#define AEAD_AVX2_WAYS 8

/* {0..11, 15, 14, 13, 12}: big-endian dword 3 -> native, nonce untouched. */
static __m128i ctr_bswap128(void)
{
    return _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13, 12);
}

/*
 * Lane offset for one 128-bit counter block: add `k` to dword 3 only.
 * _mm_set_epi32 lists the elements from the highest index down, so the first
 * argument is dword 3.  A full-width add would carry into the nonce.
 */
static __m128i ctr_off(int k)
{
    return _mm_set_epi32(k, 0, 0, 0);
}

static void ctr_add_be(uint8_t ctr[16], uint64_t n)
{
    uint64_t lo = aead_load_be64(ctr + 8) + n;

    aead_store_be64(ctr + 8, lo);
    if (lo < n) {
        aead_store_be64(ctr, aead_load_be64(ctr) + 1u);
    }
}

static void aes8_encrypt(__m128i b[AEAD_AVX2_WAYS], const uint8_t *rk,
                         unsigned rounds)
{
    __m128i k = _mm_loadu_si128((const __m128i *)(const void *)rk);
    unsigned i;
    unsigned r;

    for (i = 0u; i < AEAD_AVX2_WAYS; i++) {
        b[i] = _mm_xor_si128(b[i], k);
    }
    for (r = 1u; r < rounds; r++) {
        k = _mm_loadu_si128((const __m128i *)(const void *)(rk + 16u * r));
        for (i = 0u; i < AEAD_AVX2_WAYS; i++) {
            b[i] = _mm_aesenc_si128(b[i], k);
        }
    }
    k = _mm_loadu_si128((const __m128i *)(const void *)(rk + 16u * rounds));
    for (i = 0u; i < AEAD_AVX2_WAYS; i++) {
        b[i] = _mm_aesenclast_si128(b[i], k);
    }
}

void aead_avx2_ctr(uint8_t *out, const uint8_t *in, size_t len,
                   uint8_t ctr[16], const uint8_t *rk, unsigned rounds)
{
    const __m128i bs = ctr_bswap128();
    size_t off = 0u;

    while (off + 128u <= len) {
        uint32_t c32 = aead_load_be32(ctr + 12);
        __m128i base = _mm_shuffle_epi8(
            _mm_loadu_si128((const __m128i *)(const void *)ctr),
            ctr_bswap128());
        __m128i b[AEAD_AVX2_WAYS];
        unsigned i;

        if ((uint64_t)c32 + 7u > 0xffffffffu) {
            break;      /* low 32 bits would wrap inside this chunk */
        }
        /*
         * Build the eight counter blocks in xmm registers directly.
         *
         * An earlier version broadcast the counter into a ymm and used
         * vpaddd/vpshufb to make two blocks at a time, then split each ymm
         * back into xmm with vextracti128.  That costs a lane-crossing shuffle
         * per 32 bytes and measured ~1.7x slower than this form (0.36 vs
         * 0.21 TSC cpb at 64 KiB).  AVX2 has no ymm AES, so the state has to
         * live in xmm anyway and the wide form buys nothing.
         *
         * ctr_off() only sets dword 3 of the 128-bit lane, so one paddd
         * increments the counter without touching the nonce.
         */
        b[0] = _mm_shuffle_epi8(_mm_add_epi32(base, ctr_off(0)), bs);
        b[1] = _mm_shuffle_epi8(_mm_add_epi32(base, ctr_off(1)), bs);
        b[2] = _mm_shuffle_epi8(_mm_add_epi32(base, ctr_off(2)), bs);
        b[3] = _mm_shuffle_epi8(_mm_add_epi32(base, ctr_off(3)), bs);
        b[4] = _mm_shuffle_epi8(_mm_add_epi32(base, ctr_off(4)), bs);
        b[5] = _mm_shuffle_epi8(_mm_add_epi32(base, ctr_off(5)), bs);
        b[6] = _mm_shuffle_epi8(_mm_add_epi32(base, ctr_off(6)), bs);
        b[7] = _mm_shuffle_epi8(_mm_add_epi32(base, ctr_off(7)), bs);

        aes8_encrypt(b, rk, rounds);
        for (i = 0u; i < AEAD_AVX2_WAYS; i++) {
            __m128i p = _mm_loadu_si128(
                (const __m128i *)(const void *)(in + off + 16u * i));

            _mm_storeu_si128((__m128i *)(void *)(out + off + 16u * i),
                             _mm_xor_si128(p, b[i]));
        }
        ctr_add_be(ctr, 8u);
        off += 128u;
    }

    while (off < len) {
        uint8_t ks[16];
        size_t n = len - off;
        size_t i;

        if (n > 16u) {
            n = 16u;
        }
        aead_aesni_encrypt_block(ks, ctr, rk, rounds);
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

static void aes1_encrypt(uint8_t out[16], const uint8_t in[16],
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

void aead_avx2_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                           uint8_t iv[16], const uint8_t *rk, unsigned rounds)
{
    uint8_t chain[16];
    size_t off;

    for (off = 0u; off < 16u; off++) {
        chain[off] = iv[off];
    }
    for (off = 0u; off + 16u <= len; off += 16u) {
        uint8_t x[16];
        size_t i;

        for (i = 0u; i < 16u; i++) {
            x[i] = (uint8_t)(in[off + i] ^ chain[i]);
        }
        aes1_encrypt(chain, x, rk, rounds);
        for (i = 0u; i < 16u; i++) {
            out[off + i] = chain[i];
        }
    }
    for (off = 0u; off < 16u; off++) {
        iv[off] = chain[off];
    }
    aead_secure_zero(chain, sizeof(chain));
}

void aead_avx2_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                           uint8_t iv[16], const uint8_t *rk, unsigned rounds)
{
    __m128i dk[15];
    __m128i chain = _mm_loadu_si128((const __m128i *)(const void *)iv);
    size_t off = 0u;
    unsigned i;

    dk[0] = _mm_loadu_si128(
        (const __m128i *)(const void *)(rk + 16u * rounds));
    for (i = 1u; i < rounds; i++) {
        dk[i] = _mm_aesimc_si128(_mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * (rounds - i))));
    }
    dk[rounds] = _mm_loadu_si128((const __m128i *)(const void *)rk);

    while (off + 128u <= len) {
        __m128i b[8];
        __m128i prev[8];
        unsigned k;
        unsigned r;

        for (k = 0u; k < 8u; k++) {
            b[k] = _mm_loadu_si128(
                (const __m128i *)(const void *)(in + off + 16u * k));
        }
        /* Capture every chaining value before b[] is overwritten in place:
         * prev[k] is the RAW ciphertext block k-1, not the key-XORed one. */
        prev[0] = chain;
        for (k = 1u; k < 8u; k++) {
            prev[k] = b[k - 1u];
        }
        for (k = 0u; k < 8u; k++) {
            b[k] = _mm_xor_si128(b[k], dk[0]);
        }
        for (r = 1u; r < rounds; r++) {
            for (k = 0u; k < 8u; k++) {
                b[k] = _mm_aesdec_si128(b[k], dk[r]);
            }
        }
        for (k = 0u; k < 8u; k++) {
            b[k] = _mm_aesdeclast_si128(b[k], dk[rounds]);
            _mm_storeu_si128((__m128i *)(void *)(out + off + 16u * k),
                             _mm_xor_si128(b[k], prev[k]));
        }
        chain = _mm_loadu_si128(
            (const __m128i *)(const void *)(in + off + 112u));
        off += 128u;
    }

    while (off + 16u <= len) {
        __m128i c = _mm_loadu_si128(
            (const __m128i *)(const void *)(in + off));
        __m128i b = _mm_xor_si128(c, dk[0]);
        unsigned r;

        for (r = 1u; r < rounds; r++) {
            b = _mm_aesdec_si128(b, dk[r]);
        }
        b = _mm_aesdeclast_si128(b, dk[rounds]);
        _mm_storeu_si128((__m128i *)(void *)(out + off),
                         _mm_xor_si128(b, chain));
        chain = c;
        off += 16u;
    }

    _mm_storeu_si128((__m128i *)(void *)iv, chain);
    aead_secure_zero(dk, sizeof(dk));
    aead_secure_zero(&chain, sizeof(chain));
}
