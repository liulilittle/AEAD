/*
 * aesni_aes.c -- AES-NI backend: single block, CTR and CBC.
 *
 * The round keys come from aead_aes_expand_key() (src/soft/aes_soft.c) and are
 * the standard FIPS-197 schedule, so they can be loaded with movdqu and used
 * by _mm_aesenc_si128 directly.
 *
 * Decryption.  AES-NI's aesdec/aesdeclast apply InvMixColumns to the round key
 * internally, so the *equivalent inverse cipher* keys are the encryption keys
 * in reverse order with InvMixColumns applied to every middle key:
 *
 *     dk[0] = rk[nr], dk[i] = aesimc(rk[nr-i]) (1..nr-1), dk[nr] = rk[0]
 *
 * The schedule is immutable and shared between threads, so the transformed
 * keys are rebuilt per call rather than cached: a cache keyed on the schedule
 * pointer would be a data race for no measurable gain (nine aesimc are cheaper
 * than the ten dependent aesdec latencies that follow them).
 *
 * Counter representation.  The table's aes_ctr contract is the portable one
 * (aead_aes_ctr_soft): the whole 128-bit counter is incremented, big-endian,
 * with the carry propagating out of the low 64 bits.  The vector path keeps
 * the low 64 bits byte-reversed in the register so one paddq increments it,
 * and checks per chunk whether that chunk would carry into the high half; if
 * it would, the chunk is taken by the scalar path so the result stays exact.
 * One pshufb per block then restores the big-endian byte order AES consumes.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <emmintrin.h>
#include <tmmintrin.h>
#include <wmmintrin.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Round-key helpers                                                   */
/* ------------------------------------------------------------------ */

static __m128i load_rk(const uint8_t *rk, unsigned i)
{
    return _mm_loadu_si128((const __m128i *)(const void *)(rk + 16u * i));
}

/* Build the equivalent inverse cipher keys into `dk` (up to 15 entries). */
static void make_dec_keys(__m128i dk[15], const uint8_t *rk, unsigned rounds)
{
    unsigned i;

    dk[0] = load_rk(rk, rounds);
    for (i = 1u; i < rounds; i++) {
        dk[i] = _mm_aesimc_si128(load_rk(rk, rounds - i));
    }
    dk[rounds] = load_rk(rk, 0u);
}

/* ------------------------------------------------------------------ */
/* Single block                                                        */
/* ------------------------------------------------------------------ */

void aead_aesni_encrypt_block(uint8_t out[16], const uint8_t in[16],
                              const uint8_t *rk, unsigned rounds)
{
    __m128i b = _mm_xor_si128(
        _mm_loadu_si128((const __m128i *)(const void *)in), load_rk(rk, 0u));
    unsigned r;

    for (r = 1u; r < rounds; r++) {
        b = _mm_aesenc_si128(b, load_rk(rk, r));
    }
    b = _mm_aesenclast_si128(b, load_rk(rk, rounds));
    _mm_storeu_si128((__m128i *)(void *)out, b);
}

void aead_aesni_decrypt_block(uint8_t out[16], const uint8_t in[16],
                              const uint8_t *rk, unsigned rounds)
{
    __m128i dk[15];
    __m128i b;
    unsigned r;

    make_dec_keys(dk, rk, rounds);
    b = _mm_xor_si128(_mm_loadu_si128((const __m128i *)(const void *)in),
                      dk[0]);
    for (r = 1u; r < rounds; r++) {
        b = _mm_aesdec_si128(b, dk[r]);
    }
    b = _mm_aesdeclast_si128(b, dk[rounds]);
    _mm_storeu_si128((__m128i *)(void *)out, b);
    aead_secure_zero(dk, sizeof(dk));
}

/* ------------------------------------------------------------------ */
/* CTR                                                                 */
/* ------------------------------------------------------------------ */

/*
 * The counter block is stored as
 *     bytes 0..7   : high 64 bits, big-endian (constant within a chunk)
 *     bytes 8..15  : low 64 bits, byte-reversed (native order for paddq)
 * so that _mm_add_epi64(block, offset) increments the counter.  The pshufb
 * mask below turns that into the big-endian block AES consumes.
 */
static __m128i ctr_bswap_mask(void)
{
    return _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 15, 14, 13, 12, 11, 10, 9, 8);
}

/* Counter block from a big-endian 16-byte counter. */
static __m128i ctr_load(const uint8_t ctr[16])
{
    return _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *)(const void *)ctr), ctr_bswap_mask());
}

static uint64_t ctr_low64(const uint8_t ctr[16])
{
    return aead_load_be64(ctr + 8);
}

/* Add n to the big-endian 128-bit counter, propagating the carry exactly the
 * way aead_aes_inc_ctr() does one step at a time. */
static void ctr_add_be(uint8_t ctr[16], uint64_t n)
{
    uint64_t lo = aead_load_be64(ctr + 8) + n;

    aead_store_be64(ctr + 8, lo);
    if (lo < n) {
        aead_store_be64(ctr, aead_load_be64(ctr) + 1u);
    }
}

static void aes4_encrypt(__m128i b[4], const uint8_t *rk, unsigned rounds)
{
    unsigned r;
    unsigned i;

    for (i = 0u; i < 4u; i++) {
        b[i] = _mm_xor_si128(b[i], load_rk(rk, 0u));
    }
    for (r = 1u; r < rounds; r++) {
        __m128i k = load_rk(rk, r);

        for (i = 0u; i < 4u; i++) {
            b[i] = _mm_aesenc_si128(b[i], k);
        }
    }
    {
        __m128i k = load_rk(rk, rounds);

        for (i = 0u; i < 4u; i++) {
            b[i] = _mm_aesenclast_si128(b[i], k);
        }
    }
}

void aead_aesni_ctr(uint8_t *out, const uint8_t *in, size_t len,
                    uint8_t ctr[16], const uint8_t *rk, unsigned rounds)
{
    const __m128i bs = ctr_bswap_mask();
    __m128i c = ctr_load(ctr);
    size_t off = 0u;

    while (off + 64u <= len) {
        uint64_t lo = ctr_low64(ctr);
        __m128i b[4];
        unsigned i;

        if (lo > UINT64_MAX - 3u) {
            break;      /* this chunk would carry into the high half */
        }
        for (i = 0u; i < 4u; i++) {
            __m128i inc = _mm_set_epi64x((long long)i, 0);

            b[i] = _mm_shuffle_epi8(_mm_add_epi64(c, inc), bs);
        }
        aes4_encrypt(b, rk, rounds);
        for (i = 0u; i < 4u; i++) {
            __m128i p = _mm_loadu_si128(
                (const __m128i *)(const void *)(in + off + 16u * i));

            _mm_storeu_si128((__m128i *)(void *)(out + off + 16u * i),
                             _mm_xor_si128(p, b[i]));
        }
        c = _mm_add_epi64(c, _mm_set_epi64x(4, 0));
        ctr_add_be(ctr, 4u);
        off += 64u;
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

    aead_secure_zero(&c, sizeof(c));
}

/* ------------------------------------------------------------------ */
/* CBC                                                                 */
/* ------------------------------------------------------------------ */

void aead_aesni_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                            uint8_t iv[16], const uint8_t *rk, unsigned rounds)
{
    __m128i chain = _mm_loadu_si128((const __m128i *)(const void *)iv);
    size_t off;

    for (off = 0u; off + 16u <= len; off += 16u) {
        __m128i b = _mm_xor_si128(
            _mm_loadu_si128((const __m128i *)(const void *)(in + off)), chain);
        unsigned r;

        b = _mm_xor_si128(b, load_rk(rk, 0u));
        for (r = 1u; r < rounds; r++) {
            b = _mm_aesenc_si128(b, load_rk(rk, r));
        }
        chain = _mm_aesenclast_si128(b, load_rk(rk, rounds));
        _mm_storeu_si128((__m128i *)(void *)(out + off), chain);
    }
    _mm_storeu_si128((__m128i *)(void *)iv, chain);
    aead_secure_zero(&chain, sizeof(chain));
}

void aead_aesni_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                            uint8_t iv[16], const uint8_t *rk, unsigned rounds)
{
    __m128i dk[15];
    __m128i chain = _mm_loadu_si128((const __m128i *)(const void *)iv);
    size_t off = 0u;

    make_dec_keys(dk, rk, rounds);

    /* Four ciphertext blocks are independent, so decrypt them in parallel. */
    while (off + 64u <= len) {
        __m128i b[4];
        __m128i prev[4];
        unsigned i;
        unsigned r;

        for (i = 0u; i < 4u; i++) {
            b[i] = _mm_loadu_si128(
                (const __m128i *)(const void *)(in + off + 16u * i));
        }
        /* prev[] must be captured BEFORE any key XOR: the chaining value is
         * the raw ciphertext block, and the loop below overwrites b[] in
         * place, so reading b[i-1] later would see a partially decrypted
         * block. */
        prev[0] = chain;
        for (i = 1u; i < 4u; i++) {
            prev[i] = b[i - 1u];
        }
        for (i = 0u; i < 4u; i++) {
            b[i] = _mm_xor_si128(b[i], dk[0]);
        }
        for (r = 1u; r < rounds; r++) {
            for (i = 0u; i < 4u; i++) {
                b[i] = _mm_aesdec_si128(b[i], dk[r]);
            }
        }
        for (i = 0u; i < 4u; i++) {
            b[i] = _mm_aesdeclast_si128(b[i], dk[rounds]);
            _mm_storeu_si128((__m128i *)(void *)(out + off + 16u * i),
                             _mm_xor_si128(b[i], prev[i]));
        }
        chain = _mm_loadu_si128(
            (const __m128i *)(const void *)(in + off + 48u));
        off += 64u;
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
