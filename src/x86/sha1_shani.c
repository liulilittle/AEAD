/*
 * sha1_shani.c -- SHA-1 (FIPS 180-4) compression with the Intel SHA
 * extensions (SHA1RNDS4 / SHA1MSG1 / SHA1MSG2 / SHA1NEXTE).
 *
 * The instruction sequence follows the public-domain implementation written
 * by Jeffrey Walton for the noloader/SHA-Intrinsics project, itself based on
 * Intel's example and Sean Gulley's miTLS code.  Adapted to a single-block
 * compression entry point with the same signature as the portable kernel.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_x86_digest_internal.h"

#include "../core/aead_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void aead_sha1_shani_core(uint32_t state[5],
                                   const uint8_t block[64]);

void aead_sha1_shani_compress(uint32_t state[5], const uint8_t block[64])
{
    aead_sha1_shani_core(state, block);
}

/* Multi-block entry point: the state is converted from and back to
 * big-endian bytes once per call instead of once per block. */
void aead_sha1_shani_blocks(uint8_t st[20], const uint8_t *data,
                            size_t blocks)
{
    uint32_t state[5];
    size_t i;
    size_t b;

    for (i = 0u; i < 5u; i++) {
        state[i] = aead_load_be32(st + 4u * i);
    }
    for (b = 0u; b < blocks; b++) {
        aead_sha1_shani_core(state, data + 64u * b);
    }
    for (i = 0u; i < 5u; i++) {
        aead_store_be32(st + 4u * i, state[i]);
    }
    aead_secure_zero(state, sizeof(state));
}

static void aead_sha1_shani_core(uint32_t state[5],
                                const uint8_t block[64])
{
    __m128i abcd;
    __m128i abcd_save;
    __m128i e0;
    __m128i e0_save;
    __m128i e1;
    __m128i msg0;
    __m128i msg1;
    __m128i msg2;
    __m128i msg3;
    const __m128i mask = _mm_set_epi64x((long long)0x0001020304050607ULL,
                                        (long long)0x08090a0b0c0d0e0fULL);

    /* Load A B C D  and E. */
    abcd = _mm_loadu_si128((const __m128i *)(const void *)state);
    e0 = _mm_set_epi32((int)state[4], 0, 0, 0);
    abcd = _mm_shuffle_epi32(abcd, 0x1B);   /* D C B A */

    abcd_save = abcd;
    e0_save = e0;

    /* Rounds 0-3 */
    msg0 = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *)(const void *)(block + 0)), mask);
    e0 = _mm_add_epi32(e0, msg0);
    e1 = abcd;
    abcd = _mm_sha1rnds4_epu32(abcd, e0, 0);

    /* Rounds 4-7 */
    msg1 = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *)(const void *)(block + 16)), mask);
    e1 = _mm_sha1nexte_epu32(e1, msg1);
    e0 = abcd;
    abcd = _mm_sha1rnds4_epu32(abcd, e1, 0);
    msg0 = _mm_sha1msg1_epu32(msg0, msg1);

    /* Rounds 8-11 */
    msg2 = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *)(const void *)(block + 32)), mask);
    e0 = _mm_sha1nexte_epu32(e0, msg2);
    e1 = abcd;
    abcd = _mm_sha1rnds4_epu32(abcd, e0, 0);
    msg1 = _mm_sha1msg1_epu32(msg1, msg2);
    msg0 = _mm_xor_si128(msg0, msg2);

    /* Rounds 12-15 */
    msg3 = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *)(const void *)(block + 48)), mask);
    e1 = _mm_sha1nexte_epu32(e1, msg3);
    e0 = abcd;
    msg0 = _mm_sha1msg2_epu32(msg0, msg3);
    abcd = _mm_sha1rnds4_epu32(abcd, e1, 0);
    msg2 = _mm_sha1msg1_epu32(msg2, msg3);
    msg1 = _mm_xor_si128(msg1, msg3);

    /* Rounds 16-19 */
    e0 = _mm_sha1nexte_epu32(e0, msg0);
    e1 = abcd;
    msg1 = _mm_sha1msg2_epu32(msg1, msg0);
    abcd = _mm_sha1rnds4_epu32(abcd, e0, 0);
    msg3 = _mm_sha1msg1_epu32(msg3, msg0);
    msg2 = _mm_xor_si128(msg2, msg0);

    /* Rounds 20-23 */
    e1 = _mm_sha1nexte_epu32(e1, msg1);
    e0 = abcd;
    msg2 = _mm_sha1msg2_epu32(msg2, msg1);
    abcd = _mm_sha1rnds4_epu32(abcd, e1, 1);
    msg0 = _mm_sha1msg1_epu32(msg0, msg1);
    msg3 = _mm_xor_si128(msg3, msg1);

    /* Rounds 24-27 */
    e0 = _mm_sha1nexte_epu32(e0, msg2);
    e1 = abcd;
    msg3 = _mm_sha1msg2_epu32(msg3, msg2);
    abcd = _mm_sha1rnds4_epu32(abcd, e0, 1);
    msg1 = _mm_sha1msg1_epu32(msg1, msg2);
    msg0 = _mm_xor_si128(msg0, msg2);

    /* Rounds 28-31 */
    e1 = _mm_sha1nexte_epu32(e1, msg3);
    e0 = abcd;
    msg0 = _mm_sha1msg2_epu32(msg0, msg3);
    abcd = _mm_sha1rnds4_epu32(abcd, e1, 1);
    msg2 = _mm_sha1msg1_epu32(msg2, msg3);
    msg1 = _mm_xor_si128(msg1, msg3);

    /* Rounds 32-35 */
    e0 = _mm_sha1nexte_epu32(e0, msg0);
    e1 = abcd;
    msg1 = _mm_sha1msg2_epu32(msg1, msg0);
    abcd = _mm_sha1rnds4_epu32(abcd, e0, 1);
    msg3 = _mm_sha1msg1_epu32(msg3, msg0);
    msg2 = _mm_xor_si128(msg2, msg0);

    /* Rounds 36-39 */
    e1 = _mm_sha1nexte_epu32(e1, msg1);
    e0 = abcd;
    msg2 = _mm_sha1msg2_epu32(msg2, msg1);
    abcd = _mm_sha1rnds4_epu32(abcd, e1, 1);
    msg0 = _mm_sha1msg1_epu32(msg0, msg1);
    msg3 = _mm_xor_si128(msg3, msg1);

    /* Rounds 40-43 */
    e0 = _mm_sha1nexte_epu32(e0, msg2);
    e1 = abcd;
    msg3 = _mm_sha1msg2_epu32(msg3, msg2);
    abcd = _mm_sha1rnds4_epu32(abcd, e0, 2);
    msg1 = _mm_sha1msg1_epu32(msg1, msg2);
    msg0 = _mm_xor_si128(msg0, msg2);

    /* Rounds 44-47 */
    e1 = _mm_sha1nexte_epu32(e1, msg3);
    e0 = abcd;
    msg0 = _mm_sha1msg2_epu32(msg0, msg3);
    abcd = _mm_sha1rnds4_epu32(abcd, e1, 2);
    msg2 = _mm_sha1msg1_epu32(msg2, msg3);
    msg1 = _mm_xor_si128(msg1, msg3);

    /* Rounds 48-51 */
    e0 = _mm_sha1nexte_epu32(e0, msg0);
    e1 = abcd;
    msg1 = _mm_sha1msg2_epu32(msg1, msg0);
    abcd = _mm_sha1rnds4_epu32(abcd, e0, 2);
    msg3 = _mm_sha1msg1_epu32(msg3, msg0);
    msg2 = _mm_xor_si128(msg2, msg0);

    /* Rounds 52-55 */
    e1 = _mm_sha1nexte_epu32(e1, msg1);
    e0 = abcd;
    msg2 = _mm_sha1msg2_epu32(msg2, msg1);
    abcd = _mm_sha1rnds4_epu32(abcd, e1, 2);
    msg0 = _mm_sha1msg1_epu32(msg0, msg1);
    msg3 = _mm_xor_si128(msg3, msg1);

    /* Rounds 56-59 */
    e0 = _mm_sha1nexte_epu32(e0, msg2);
    e1 = abcd;
    msg3 = _mm_sha1msg2_epu32(msg3, msg2);
    abcd = _mm_sha1rnds4_epu32(abcd, e0, 2);
    msg1 = _mm_sha1msg1_epu32(msg1, msg2);
    msg0 = _mm_xor_si128(msg0, msg2);

    /* Rounds 60-63 */
    e1 = _mm_sha1nexte_epu32(e1, msg3);
    e0 = abcd;
    msg0 = _mm_sha1msg2_epu32(msg0, msg3);
    abcd = _mm_sha1rnds4_epu32(abcd, e1, 3);
    msg2 = _mm_sha1msg1_epu32(msg2, msg3);
    msg1 = _mm_xor_si128(msg1, msg3);

    /* Rounds 64-67 */
    e0 = _mm_sha1nexte_epu32(e0, msg0);
    e1 = abcd;
    msg1 = _mm_sha1msg2_epu32(msg1, msg0);
    abcd = _mm_sha1rnds4_epu32(abcd, e0, 3);
    msg3 = _mm_sha1msg1_epu32(msg3, msg0);
    msg2 = _mm_xor_si128(msg2, msg0);

    /* Rounds 68-71 */
    e1 = _mm_sha1nexte_epu32(e1, msg1);
    e0 = abcd;
    msg2 = _mm_sha1msg2_epu32(msg2, msg1);
    abcd = _mm_sha1rnds4_epu32(abcd, e1, 3);
    msg3 = _mm_xor_si128(msg3, msg1);

    /* Rounds 72-75 */
    e0 = _mm_sha1nexte_epu32(e0, msg2);
    e1 = abcd;
    msg3 = _mm_sha1msg2_epu32(msg3, msg2);
    abcd = _mm_sha1rnds4_epu32(abcd, e0, 3);

    /* Rounds 76-79 */
    e1 = _mm_sha1nexte_epu32(e1, msg3);
    e0 = abcd;
    abcd = _mm_sha1rnds4_epu32(abcd, e1, 3);

    /* Combine state. */
    e0 = _mm_sha1nexte_epu32(e0, e0_save);
    abcd = _mm_add_epi32(abcd, abcd_save);

    abcd = _mm_shuffle_epi32(abcd, 0x1B);
    _mm_storeu_si128((__m128i *)(void *)state, abcd);
    state[4] = (uint32_t)_mm_extract_epi32(e0, 3);

    /* Message registers held only message words; no secret is left. */
}
