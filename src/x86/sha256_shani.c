/*
 * sha256_shani.c -- SHA-256 (FIPS 180-4) compression with the SHA extensions.
 *
 * The SHA-NI instructions do the round function in two halves:
 *
 *   sha256rnds2(CDGH, ABEF, {W+K})   two rounds per instruction
 *   sha256msg1(MSGx, MSGy)           partial schedule word generation
 *   sha256msg2(MSGx, MSGz)           completes the schedule words
 *
 * The schedule trap recorded in X86_KERNELS.md section 10 is that the message
 * register used by a group of four rounds is finished by
 *
 *     MSG = msg2(MSG + alignr(prev, prev2, 4), prev)
 *
 * *before* the msg1 call for the following group, and that the four schedule
 * registers rotate as M0,M1,M2,M3 -> M1,M2,M3,M0 (the alignr operand order is
 * not symmetric).  Getting either wrong yields a self-consistent but wrong
 * digest, which is why the test compares full digests against kat_sha256.h.
 *
 * INTEGRATION.  SHA-256 is not part of aead_backend_ops (the table carries AES,
 * SM4 and GHASH only) and src/soft/sha256_soft.c is outside this change's
 * scope, so this file exposes two standalone kernels:
 *
 *   aead_sha256_shani_compress(state, block)  drop-in for the portable
 *                                             compression function
 *   aead_sha256_shani(data, len, out)         one-shot digest
 *
 * The intended wiring (reported, not applied here) is a weak symbol in
 * sha256_soft.c -- `__attribute__((weak)) void aead_sha256_compress_hook(...)`
 * -- that the portable block function calls when it is non-NULL, with this
 * file providing the strong definition and aead_cpu.c gating on
 * AEAD_CPU_SHA.  A function pointer in a new table would work equally well but
 * would change aead_backend_ops, which is a frozen internal layout.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "aead_x86_digest_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Round constants                                                     */
/* ------------------------------------------------------------------ */


/* ------------------------------------------------------------------ */
/* Compression function                                                */
/* ------------------------------------------------------------------ */

/* K in the lane order sha256rnds2 wants: group g is the aligned 16-byte load
 * of K[4g..4g+3].  Declaring it as a flat table lets the compiler emit a
 * single 16-byte load per group instead of four inserts. */
AEAD_ALIGN(64) static const uint32_t aead_shani_kpad[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

/* ------------------------------------------------------------------ */
/* Compression function                                                */
/* ------------------------------------------------------------------ */

/*
 * One block, with the state kept in the SHA-NI register layout (ABEF / CDGH)
 * across calls.  Holding the state there is what makes the multi-block loop
 * competitive: the layout shuffles happen once per update() instead of once
 * per 64-byte block.
 *
 * The four message registers are named variables, not an array: an array makes
 * the compiler spill the schedule to the stack between groups, which is the
 * difference between this and OpenSSL's block loop.
 */
AEAD_ALWAYS_INLINE void
aead_sha256_shani_block(__m128i *abef_io, __m128i *cdgh_io,
                        const uint8_t block[64])
{
    const __m128i mask = _mm_set_epi64x((long long)0x0c0d0e0f08090a0bULL,
                                        (long long)0x0405060700010203ULL);
    const __m128i k0 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[0]);
    const __m128i k1 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[4]);    const __m128i k2 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[8]);
    const __m128i k3 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[12]);
    const __m128i k4 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[16]);
    const __m128i k5 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[20]);
    const __m128i k6 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[24]);
    const __m128i k7 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[28]);
    const __m128i k8 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[32]);
    const __m128i k9 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[36]);
    const __m128i k10 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[40]);
    const __m128i k11 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[44]);
    const __m128i k12 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[48]);
    const __m128i k13 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[52]);
    const __m128i k14 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[56]);
    const __m128i k15 = _mm_load_si128(
        (const __m128i *)(const void *)&aead_shani_kpad[60]);
    __m128i abef = *abef_io;
    __m128i cdgh = *cdgh_io;
    const __m128i abef_save = abef;
    const __m128i cdgh_save = cdgh;
    __m128i m0;
    __m128i m1;
    __m128i m2;
    __m128i m3;
    __m128i msg;
    __m128i tmp;

    m0 = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *)(const void *)(block + 0u)), mask);
    m1 = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *)(const void *)(block + 16u)), mask);
    m2 = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *)(const void *)(block + 32u)), mask);
    m3 = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *)(const void *)(block + 48u)), mask);


    /* Rounds 0-3 */
    msg = _mm_add_epi32(m0, k0);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);

    /* Rounds 4-7 */
    msg = _mm_add_epi32(m1, k1);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    m0 = _mm_sha256msg1_epu32(m0, m1);

    /* Rounds 8-11 */
    msg = _mm_add_epi32(m2, k2);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    m1 = _mm_sha256msg1_epu32(m1, m2);

    /* Rounds 12-15 */
    msg = _mm_add_epi32(m3, k3);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m3, m2, 4);
    m0 = _mm_sha256msg2_epu32(_mm_add_epi32(m0, tmp), m3);
    m2 = _mm_sha256msg1_epu32(m2, m3);

    /* Rounds 16-19 */
    msg = _mm_add_epi32(m0, k4);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m0, m3, 4);
    m1 = _mm_sha256msg2_epu32(_mm_add_epi32(m1, tmp), m0);
    m3 = _mm_sha256msg1_epu32(m3, m0);

    /* Rounds 20-23 */
    msg = _mm_add_epi32(m1, k5);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m1, m0, 4);
    m2 = _mm_sha256msg2_epu32(_mm_add_epi32(m2, tmp), m1);
    m0 = _mm_sha256msg1_epu32(m0, m1);

    /* Rounds 24-27 */
    msg = _mm_add_epi32(m2, k6);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m2, m1, 4);
    m3 = _mm_sha256msg2_epu32(_mm_add_epi32(m3, tmp), m2);
    m1 = _mm_sha256msg1_epu32(m1, m2);

    /* Rounds 28-31 */
    msg = _mm_add_epi32(m3, k7);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m3, m2, 4);
    m0 = _mm_sha256msg2_epu32(_mm_add_epi32(m0, tmp), m3);
    m2 = _mm_sha256msg1_epu32(m2, m3);

    /* Rounds 32-35 */
    msg = _mm_add_epi32(m0, k8);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m0, m3, 4);
    m1 = _mm_sha256msg2_epu32(_mm_add_epi32(m1, tmp), m0);
    m3 = _mm_sha256msg1_epu32(m3, m0);

    /* Rounds 36-39 */
    msg = _mm_add_epi32(m1, k9);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m1, m0, 4);
    m2 = _mm_sha256msg2_epu32(_mm_add_epi32(m2, tmp), m1);
    m0 = _mm_sha256msg1_epu32(m0, m1);

    /* Rounds 40-43 */
    msg = _mm_add_epi32(m2, k10);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m2, m1, 4);
    m3 = _mm_sha256msg2_epu32(_mm_add_epi32(m3, tmp), m2);
    m1 = _mm_sha256msg1_epu32(m1, m2);

    /* Rounds 44-47 */
    msg = _mm_add_epi32(m3, k11);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m3, m2, 4);
    m0 = _mm_sha256msg2_epu32(_mm_add_epi32(m0, tmp), m3);
    m2 = _mm_sha256msg1_epu32(m2, m3);

    /* Rounds 48-51 */
    msg = _mm_add_epi32(m0, k12);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m0, m3, 4);
    m1 = _mm_sha256msg2_epu32(_mm_add_epi32(m1, tmp), m0);
    m3 = _mm_sha256msg1_epu32(m3, m0);

    /* Rounds 52-55 */
    msg = _mm_add_epi32(m1, k13);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m1, m0, 4);
    m2 = _mm_sha256msg2_epu32(_mm_add_epi32(m2, tmp), m1);
    m0 = _mm_sha256msg1_epu32(m0, m1);

    /* Rounds 56-59 */
    msg = _mm_add_epi32(m2, k14);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m2, m1, 4);
    m3 = _mm_sha256msg2_epu32(_mm_add_epi32(m3, tmp), m2);
    m1 = _mm_sha256msg1_epu32(m1, m2);

    /* Rounds 60-63 */
    msg = _mm_add_epi32(m3, k15);
    cdgh = _mm_sha256rnds2_epu32(cdgh, abef, msg);
    msg = _mm_shuffle_epi32(msg, 0x0E);
    abef = _mm_sha256rnds2_epu32(abef, cdgh, msg);
    tmp = _mm_alignr_epi8(m3, m2, 4);
    m0 = _mm_sha256msg2_epu32(_mm_add_epi32(m0, tmp), m3);
    m2 = _mm_sha256msg1_epu32(m2, m3);

    *abef_io = _mm_add_epi32(abef, abef_save);
    *cdgh_io = _mm_add_epi32(cdgh, cdgh_save);
}

/* Convert the big-endian byte state to the SHA-NI register layout, and back.
 * Both run once per update(), never per block, so the scalar byte conversion
 * is not on the hot path. */
static void aead_sha256_shani_load(const uint8_t st[32], __m128i *abef,
                                   __m128i *cdgh)
{
    uint32_t w[8];
    unsigned i;
    __m128i tmp;
    __m128i hi;

    for (i = 0u; i < 8u; i++) {
        w[i] = aead_load_be32(st + 4u * i);
    }
    tmp = _mm_loadu_si128((const __m128i *)(const void *)&w[0]);
    hi = _mm_loadu_si128((const __m128i *)(const void *)&w[4]);
    tmp = _mm_shuffle_epi32(tmp, 0xB1);           /* B A D C */
    hi = _mm_shuffle_epi32(hi, 0x1B);             /* H G F E */
    *abef = _mm_alignr_epi8(tmp, hi, 8);          /* A B E F */
    *cdgh = _mm_blend_epi16(hi, tmp, 0xF0);       /* C D G H */
    memset(w, 0, sizeof(w));
}

static void aead_sha256_shani_store(uint8_t st[32], __m128i abef,
                                    __m128i cdgh)
{
    uint32_t w[8];
    unsigned i;
    __m128i tmp = _mm_shuffle_epi32(abef, 0x1B);   /* F E B A */
    __m128i c2 = _mm_shuffle_epi32(cdgh, 0xB1);    /* D C H G */
    __m128i lo = _mm_blend_epi16(tmp, c2, 0xF0);   /* D C B A */
    __m128i hi = _mm_alignr_epi8(c2, tmp, 8);      /* H G F E */

    {
        const __m128i mask = _mm_set_epi64x((long long)0x0c0d0e0f08090a0bULL,
                                            (long long)0x0405060700010203ULL);

        _mm_storeu_si128((__m128i *)(void *)st,
                         _mm_shuffle_epi8(lo, mask));
        _mm_storeu_si128((__m128i *)(void *)(st + 16u),
                         _mm_shuffle_epi8(hi, mask));
    }
    (void)w;
    (void)i;
}

/* Native-word state (the historical signature) <-> register layout. */
void aead_sha256_shani_compress(uint32_t state[8], const uint8_t block[64])
{
    __m128i tmp = _mm_loadu_si128((const __m128i *)(const void *)&state[0]);
    __m128i cdgh = _mm_loadu_si128((const __m128i *)(const void *)&state[4]);
    __m128i abef;

    tmp = _mm_shuffle_epi32(tmp, 0xB1);           /* B A D C */
    cdgh = _mm_shuffle_epi32(cdgh, 0x1B);         /* H G F E */
    abef = _mm_alignr_epi8(tmp, cdgh, 8);         /* A B E F */
    cdgh = _mm_blend_epi16(cdgh, tmp, 0xF0);      /* C D G H */

    aead_sha256_shani_block(&abef, &cdgh, block);

    tmp = _mm_shuffle_epi32(abef, 0x1B);          /* F E B A */
    cdgh = _mm_shuffle_epi32(cdgh, 0xB1);         /* D C H G */
    abef = _mm_blend_epi16(tmp, cdgh, 0xF0);      /* D C B A */
    cdgh = _mm_alignr_epi8(cdgh, tmp, 8);         /* H G F E */

    _mm_storeu_si128((__m128i *)(void *)&state[0], abef);
    _mm_storeu_si128((__m128i *)(void *)&state[4], cdgh);
}

/*
 * Multi-block entry point for the generic digest layer: the state lives in
 * SHA-NI registers for the whole run, so the conversion cost is paid once per
 * update() rather than once per block.
 */
void aead_sha256_shani_blocks(uint8_t st[32], const uint8_t *data,
                              size_t blocks)
{
    __m128i abef;
    __m128i cdgh;
    size_t b;

    aead_sha256_shani_load(st, &abef, &cdgh);
    for (b = 0u; b < blocks; b++) {
        aead_sha256_shani_block(&abef, &cdgh, data + 64u * b);
    }
    aead_sha256_shani_store(st, abef, cdgh);
}

/* ------------------------------------------------------------------ */
/* One-shot digest                                                     */
/* ------------------------------------------------------------------ */

void aead_sha256_shani(const uint8_t *data, size_t len, uint8_t out[32])
{
    static const uint32_t iv[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    uint32_t state[8];
    uint8_t tail[128];
    size_t off = 0u;
    size_t rem;
    size_t tail_len;
    uint64_t bits;
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        state[i] = iv[i];
    }

    while (len - off >= 64u) {
        aead_sha256_shani_compress(state, data + off);
        off += 64u;
    }

    rem = len - off;
    memset(tail, 0, sizeof(tail));
    if (rem != 0u) {
        memcpy(tail, data + off, rem);
    }
    tail[rem] = 0x80u;
    tail_len = (rem < 56u) ? 64u : 128u;
    bits = (uint64_t)len * 8u;
    for (i = 0u; i < 8u; i++) {
        tail[tail_len - 1u - i] = (uint8_t)(bits >> (8u * i));
    }
    aead_sha256_shani_compress(state, tail);
    if (tail_len == 128u) {
        aead_sha256_shani_compress(state, tail + 64u);
    }

    for (i = 0u; i < 8u; i++) {
        out[4u * i + 0u] = (uint8_t)(state[i] >> 24);
        out[4u * i + 1u] = (uint8_t)(state[i] >> 16);
        out[4u * i + 2u] = (uint8_t)(state[i] >> 8);
        out[4u * i + 3u] = (uint8_t)state[i];
    }
}
