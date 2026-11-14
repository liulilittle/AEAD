/*
 * chacha20_avx512.c -- 16-way ChaCha20 keystream XOR for AVX-512F/VL/BW.
 *
 * LAYOUT
 * ------
 * The kernel keeps the state word-parallel: w[j] is one zmm holding word j of
 * sixteen independent blocks (lane = block index).  A quarter-round therefore
 * needs no shuffles at all, and the 16 state registers are the only live ones
 * during the permutation -- nothing is spent on output buffers, so the whole
 * 32-register file is not exhausted and no spill occurs (the earlier 16-lane
 * attempt that also parked the transposed ciphertext in registers did spill).
 *
 * After the final add-back the state is transposed to the byte layout the
 * caller needs and stored immediately, which releases the registers:
 *
 *   stage 1  one in-lane 4x4 dword transpose per word quad.  Afterwards the
 *            register that held word 4g+k holds, in lane group q, the 16-byte
 *            chunk g of block 4q+k.
 *   stage 2  a 4x4 transpose of 128-bit lane groups across the four word
 *            quads, so one register becomes one whole 64-byte block.
 *
 * Cost: 64 shuffle ops per 1024 bytes, i.e. 0.0625 ops/byte, against 0.47
 * ops/byte for the permutation itself.
 *
 * TAIL
 * ----
 * Fewer than sixteen blocks are handed to the portable kernel.  That keeps the
 * vector loop branch-free and matters only for messages below 1 KiB, which the
 * measurement rules in .opencode/measurement.md exclude anyway.
 *
 * GATING
 * ------
 * The caller (the AVX512/GFNI tables in src/x86/x86_ops.c) is only reachable
 * after aead_cpu.c has verified AVX-512F + VL + BW and the XCR0 zmm state, so
 * every instruction used here is known to be enabled.  VPROLD is AVX512F.
 *
 * Copyright waived (CC0-1.0).
 */
#include <immintrin.h>

#include "aead_x86_internal.h"
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"

#define AEAD_CC20_QR(a, b, c, d)                                              \
    do {                                                                      \
        (a) = _mm512_add_epi32((a), (b));                                     \
        (d) = _mm512_rol_epi32(_mm512_xor_si512((d), (a)), 16);               \
        (c) = _mm512_add_epi32((c), (d));                                     \
        (b) = _mm512_rol_epi32(_mm512_xor_si512((b), (c)), 12);               \
        (a) = _mm512_add_epi32((a), (b));                                     \
        (d) = _mm512_rol_epi32(_mm512_xor_si512((d), (a)), 8);                \
        (c) = _mm512_add_epi32((c), (d));                                     \
        (b) = _mm512_rol_epi32(_mm512_xor_si512((b), (c)), 7);                \
    } while (0)

/* In-lane 4x4 dword transpose of four registers (a, b, c, d) -> (a, b, c, d). */
#define AEAD_CC20_TR4(a, b, c, d, t0, t1, t2, t3)                             \
    do {                                                                      \
        (t0) = _mm512_unpacklo_epi32((a), (b));                               \
        (t1) = _mm512_unpackhi_epi32((a), (b));                               \
        (t2) = _mm512_unpacklo_epi32((c), (d));                               \
        (t3) = _mm512_unpackhi_epi32((c), (d));                               \
        (a) = _mm512_unpacklo_epi64((t0), (t2));                              \
        (b) = _mm512_unpackhi_epi64((t0), (t2));                              \
        (c) = _mm512_unpacklo_epi64((t1), (t3));                              \
        (d) = _mm512_unpackhi_epi64((t1), (t3));                              \
    } while (0)

/* 16 blocks: 1024 bytes per iteration. */
static void aead_chacha20_16way(uint8_t *out, const uint8_t *in,
                                const uint8_t key[32], const uint8_t nonce[12],
                                uint32_t counter)
{
    const __m512i inc = _mm512_set_epi32(15, 14, 13, 12, 11, 10, 9, 8,
                                         7, 6, 5, 4, 3, 2, 1, 0);
    /*
     * The initial state lives in MEMORY, not in registers.  Keeping it in
     * registers costs 16 of the 32 zmm registers, which with the 16 working
     * registers leaves nothing for the transpose temporaries and makes the
     * compiler spill (measured: 20 zmm stack traffic slots).  The add-back at
     * the end is 16 loads, i.e. 16 of ~1130 ops, so the trade is clearly
     * positive.
     */
    __m512i init[16];
    __m512i w0;
    __m512i w1;
    __m512i w2;
    __m512i w3;
    __m512i w4;
    __m512i w5;
    __m512i w6;
    __m512i w7;
    __m512i w8;
    __m512i w9;
    __m512i w10;
    __m512i w11;
    __m512i w12;
    __m512i w13;
    __m512i w14;
    __m512i w15;
    __m512i t0;
    __m512i t1;
    __m512i t2;
    __m512i t3;
    unsigned r;
    unsigned j;

    init[0] = _mm512_set1_epi32((int)0x61707865);
    init[1] = _mm512_set1_epi32((int)0x3320646e);
    init[2] = _mm512_set1_epi32((int)0x79622d32);
    init[3] = _mm512_set1_epi32((int)0x6b206574);
    for (j = 0u; j < 8u; j++) {
        init[4u + j] = _mm512_set1_epi32((int)aead_load_le32(key + 4u * j));
    }
    init[12] = _mm512_add_epi32(_mm512_set1_epi32((int)counter), inc);
    init[13] = _mm512_set1_epi32((int)aead_load_le32(nonce + 0u));
    init[14] = _mm512_set1_epi32((int)aead_load_le32(nonce + 4u));
    init[15] = _mm512_set1_epi32((int)aead_load_le32(nonce + 8u));

    w0 = init[0]; w1 = init[1]; w2 = init[2]; w3 = init[3];
    w4 = init[4]; w5 = init[5]; w6 = init[6]; w7 = init[7];
    w8 = init[8]; w9 = init[9]; w10 = init[10]; w11 = init[11];
    w12 = init[12]; w13 = init[13]; w14 = init[14]; w15 = init[15];

    for (r = 0u; r < 10u; r++) {
        AEAD_CC20_QR(w0, w4, w8, w12);
        AEAD_CC20_QR(w1, w5, w9, w13);
        AEAD_CC20_QR(w2, w6, w10, w14);
        AEAD_CC20_QR(w3, w7, w11, w15);
        AEAD_CC20_QR(w0, w5, w10, w15);
        AEAD_CC20_QR(w1, w6, w11, w12);
        AEAD_CC20_QR(w2, w7, w8, w13);
        AEAD_CC20_QR(w3, w4, w9, w14);
    }

    w0 = _mm512_add_epi32(w0, init[0]);
    w1 = _mm512_add_epi32(w1, init[1]);
    w2 = _mm512_add_epi32(w2, init[2]);
    w3 = _mm512_add_epi32(w3, init[3]);
    w4 = _mm512_add_epi32(w4, init[4]);
    w5 = _mm512_add_epi32(w5, init[5]);
    w6 = _mm512_add_epi32(w6, init[6]);
    w7 = _mm512_add_epi32(w7, init[7]);
    w8 = _mm512_add_epi32(w8, init[8]);
    w9 = _mm512_add_epi32(w9, init[9]);
    w10 = _mm512_add_epi32(w10, init[10]);
    w11 = _mm512_add_epi32(w11, init[11]);
    w12 = _mm512_add_epi32(w12, init[12]);
    w13 = _mm512_add_epi32(w13, init[13]);
    w14 = _mm512_add_epi32(w14, init[14]);
    w15 = _mm512_add_epi32(w15, init[15]);

    /*
     * Stage 1: in-lane 4x4 dword transpose per word quad.  After this, word
     * quad g (registers w_{4g..4g+3}) holds, in lane group q at register
     * w_{4g+p}, the 16-byte chunk g of block 4q + p.
     */
    AEAD_CC20_TR4(w0, w1, w2, w3, t0, t1, t2, t3);
    AEAD_CC20_TR4(w4, w5, w6, w7, t0, t1, t2, t3);
    AEAD_CC20_TR4(w8, w9, w10, w11, t0, t1, t2, t3);
    AEAD_CC20_TR4(w12, w13, w14, w15, t0, t1, t2, t3);

    /*
     * Stage 2: transpose the 128-bit lane groups of the four quads that belong
     * to the same block-within-quad p.  Result register q is the whole 64-byte
     * block 4q + p, so the four results go out at (4q + p) * 64.
     */
#define AEAD_CC20_STAGE2(x0, x1, x2, x3, p)                                   \
    do {                                                                      \
        __m512i u0 = _mm512_shuffle_i32x4((x0), (x1), 0x44);                  \
        __m512i u1 = _mm512_shuffle_i32x4((x0), (x1), 0xEE);                  \
        __m512i u2 = _mm512_shuffle_i32x4((x2), (x3), 0x44);                  \
        __m512i u3 = _mm512_shuffle_i32x4((x2), (x3), 0xEE);                  \
        __m512i y0 = _mm512_shuffle_i32x4(u0, u2, 0x88);                      \
        __m512i y1 = _mm512_shuffle_i32x4(u0, u2, 0xDD);                      \
        __m512i y2 = _mm512_shuffle_i32x4(u1, u3, 0x88);                      \
        __m512i y3 = _mm512_shuffle_i32x4(u1, u3, 0xDD);                      \
        const size_t b = (size_t)(p) * 64u;                                   \
        _mm512_storeu_si512((void *)(out + b),                                \
                            _mm512_xor_si512(y0,                              \
                                _mm512_loadu_si512((const void *)(in + b))));  \
        _mm512_storeu_si512((void *)(out + b + 256u),                         \
                            _mm512_xor_si512(y1,                              \
                                _mm512_loadu_si512((const void *)(in + b + 256u))));\
        _mm512_storeu_si512((void *)(out + b + 512u),                         \
                            _mm512_xor_si512(y2,                              \
                                _mm512_loadu_si512((const void *)(in + b + 512u))));\
        _mm512_storeu_si512((void *)(out + b + 768u),                         \
                            _mm512_xor_si512(y3,                              \
                                _mm512_loadu_si512((const void *)(in + b + 768u))));\
    } while (0)

    AEAD_CC20_STAGE2(w0, w4, w8, w12, 0u);
    AEAD_CC20_STAGE2(w1, w5, w9, w13, 1u);
    AEAD_CC20_STAGE2(w2, w6, w10, w14, 2u);
    AEAD_CC20_STAGE2(w3, w7, w11, w15, 3u);
#undef AEAD_CC20_STAGE2
}

void aead_chacha20_xor_avx512(uint8_t *out, const uint8_t *in, size_t len,
                              const uint8_t key[32], const uint8_t nonce[12],
                              uint32_t counter)
{
    size_t off = 0u;

    while (len - off >= 1024u) {
        aead_chacha20_16way(out + off, in + off, key, nonce, counter);
        counter += 16u;
        off += 1024u;
    }
    if (off < len) {
        aead_chacha20_xor(out + off, in + off, len - off, key, nonce, counter);
    }
}
