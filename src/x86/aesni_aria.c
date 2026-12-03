/*
 * aesni_aria.c -- ARIA (RFC 5794) with AES-NI S-boxes, 16 blocks in parallel.
 *
 * WHY THIS EXISTS
 * ---------------
 * The portable kernel in src/soft/aria_soft.c is table-driven: each round does
 * sixteen 256-byte table lookups plus the byte-wise diffusion layer.  ARIA's
 * four S-boxes are all AES S-boxes conjugated by affine maps, so AES-NI can
 * produce them without a table:
 *
 *   SB1 = InvShiftRows(AESENCLAST(x, 0))            (RFC 5794 2.4.2: SB1 is
 *                                                      the AES S-box)
 *   SB3 = ShiftRows(AESDECLAST(x, 0))                (SB3 is the AES inverse
 *                                                      S-box)
 *   SB2 = A_S2(A_S1^-1(SB1(x)))                      (affine, RFC 5794 2.4.2)
 *   SB4 = SB3(A_S1^-1(A_S2^-1(x))) = SB3(f2^-1(x))
 *
 * The two affine maps are evaluated with the two-nibble VPSHUFB split
 * (lo_t[low] ^ hi_t[high]); the tables below were derived from the RFC's
 * S-boxes and are pinned by tests/x86/test_aesni_aria.c against all 256
 * inputs, not by inspection.
 *
 * LAYOUT
 * ------
 * Sixteen blocks are held bytesliced: register r holds byte r of all sixteen
 * blocks.  In that layout the S-box is one AES instruction per register (the
 * same function across the sixteen blocks) and the diffusion layer A is a
 * byte-wise XOR of seven registers, so a round is 16 AES instructions plus
 * 96 XORs for SIXTEEN blocks.  The portable kernel needs 16*16 = 256 table
 * lookups plus 16*96 byte XORs for the same work.
 *
 * The byteslice transpose is the four-stage unpack butterfly plus the output
 * register permutation {0,8,4,12,1,9,5,13,2,10,6,14,3,11,7,15}; it is checked
 * against a scalar reference in tests/x86/test_aesni_aria.c.
 *
 * SECURITY: the AES-NI path is branch-free and touches no data-dependent
 * table, so it removes the cache-timing leakage the portable kernel documents
 * (src/soft/aria_soft.c).  It is therefore the preferred path, not only the
 * faster one.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Affine tables (derived from RFC 5794's SB1..SB4, see tests)          */
/* ------------------------------------------------------------------ */

/* f2 = SB2 . SB1^-1 : lo[i] = f2(0x0i), hi[i] = f2(0i0) ^ f2(0). */
static const uint8_t aria_f2_lo[16] = {
    0x88, 0x0d, 0x37, 0xb2, 0x00, 0x85, 0xbf, 0x3a,
    0xa8, 0x2d, 0x17, 0x92, 0x20, 0xa5, 0x9f, 0x1a
};
static const uint8_t aria_f2_hi[16] = {
    0x00, 0x3e, 0xd4, 0xea, 0x84, 0xba, 0x50, 0x6e,
    0xcd, 0xf3, 0x19, 0x27, 0x49, 0x77, 0x9d, 0xa3
};

/* f2^-1 : lo[i] = f2^-1(0x0i), hi[i] = f2^-1(0i0) ^ f2^-1(0). */
static const uint8_t aria_f2i_lo[16] = {
    0x04, 0x45, 0xee, 0xaf, 0x17, 0x56, 0xfd, 0xbc,
    0x53, 0x12, 0xb9, 0xf8, 0x40, 0x01, 0xaa, 0xeb
};
static const uint8_t aria_f2i_hi[16] = {
    0x00, 0xb6, 0x08, 0xbe, 0xd6, 0x60, 0xde, 0x68,
    0x53, 0xe5, 0x5b, 0xed, 0x85, 0x33, 0x8d, 0x3b
};

/* ShiftRows inverses: AESENCLAST applies ShiftRows, AESDECLAST applies
 * InvShiftRows; undoing them yields the pure S-boxes. */
static const uint8_t aria_inv_shift[16] = {
    0x00, 0x0d, 0x0a, 0x07, 0x04, 0x01, 0x0e, 0x0b,
    0x08, 0x05, 0x02, 0x0f, 0x0c, 0x09, 0x06, 0x03
};
static const uint8_t aria_shift[16] = {
    0x00, 0x05, 0x0a, 0x0f, 0x04, 0x09, 0x0e, 0x03,
    0x08, 0x0d, 0x02, 0x07, 0x0c, 0x01, 0x06, 0x0b
};

static inline __m128i aria_ld(const void *p)
{
    return _mm_loadu_si128((const __m128i *)(const void *)p);
}

static inline void aria_st(void *p, __m128i v)
{
    _mm_storeu_si128((__m128i *)(void *)p, v);
}

static inline __m128i aria_s1(__m128i x)
{
    return _mm_shuffle_epi8(_mm_aesenclast_si128(x, _mm_setzero_si128()),
                            aria_ld(aria_inv_shift));
}

static inline __m128i aria_s3(__m128i x)
{
    return _mm_shuffle_epi8(_mm_aesdeclast_si128(x, _mm_setzero_si128()),
                            aria_ld(aria_shift));
}

/* 8x8 GF(2) matrix as two 16-byte VPSHUFB tables. */
static inline __m128i aria_aff(__m128i x, __m128i lo, __m128i hi)
{
    __m128i m = _mm_set1_epi8(0x0f);
    __m128i low = _mm_and_si128(x, m);
    __m128i high = _mm_and_si128(_mm_srli_epi16(x, 4), m);

    return _mm_xor_si128(_mm_shuffle_epi8(lo, low),
                         _mm_shuffle_epi8(hi, high));
}

static inline __m128i aria_s2(__m128i x)
{
    return aria_aff(aria_s1(x), aria_ld(aria_f2_lo), aria_ld(aria_f2_hi));
}

static inline __m128i aria_s4(__m128i x)
{
    return aria_s3(aria_aff(x, aria_ld(aria_f2i_lo), aria_ld(aria_f2i_hi)));
}

/* SL1 (RFC 5794 2.4.2): SB1 SB2 SB3 SB4 on byte lanes 0,1,2,3. */
static void aria_sl1(__m128i r[16])
{
    int j;

    for (j = 0; j < 16; j += 4) {
        r[j + 0] = aria_s1(r[j + 0]);
        r[j + 1] = aria_s2(r[j + 1]);
        r[j + 2] = aria_s3(r[j + 2]);
        r[j + 3] = aria_s4(r[j + 3]);
    }
}

/* SL2 (RFC 5794 2.4.2): SB3 SB4 SB1 SB2 on byte lanes 0,1,2,3. */
static void aria_sl2(__m128i r[16])
{
    int j;

    for (j = 0; j < 16; j += 4) {
        r[j + 0] = aria_s3(r[j + 0]);
        r[j + 1] = aria_s4(r[j + 1]);
        r[j + 2] = aria_s1(r[j + 2]);
        r[j + 3] = aria_s2(r[j + 3]);
    }
}

/* A, the diffusion layer (RFC 5794 2.4.3).  Each output byte is the XOR of
 * seven whole input bytes, so in the bytesliced layout it is a register XOR. */
#define ARIA_XOR7(d, a, b, c, e, f, g, h)                                      \
    do {                                                                       \
        __m128i t = _mm_xor_si128(_mm_xor_si128(a, b), _mm_xor_si128(c, e));   \
        d = _mm_xor_si128(_mm_xor_si128(t, f), _mm_xor_si128(g, h));           \
    } while (0)

static void aria_diff(__m128i r[16])
{
    __m128i o[16];

    ARIA_XOR7(o[0],  r[3], r[4], r[6], r[8], r[9], r[13], r[14]);
    ARIA_XOR7(o[1],  r[2], r[5], r[7], r[8], r[9], r[12], r[15]);
    ARIA_XOR7(o[2],  r[1], r[4], r[6], r[10], r[11], r[12], r[15]);
    ARIA_XOR7(o[3],  r[0], r[5], r[7], r[10], r[11], r[13], r[14]);
    ARIA_XOR7(o[4],  r[0], r[2], r[5], r[8], r[11], r[14], r[15]);
    ARIA_XOR7(o[5],  r[1], r[3], r[4], r[9], r[10], r[14], r[15]);
    ARIA_XOR7(o[6],  r[0], r[2], r[7], r[9], r[10], r[12], r[13]);
    ARIA_XOR7(o[7],  r[1], r[3], r[6], r[8], r[11], r[12], r[13]);
    ARIA_XOR7(o[8],  r[0], r[1], r[4], r[7], r[10], r[13], r[15]);
    ARIA_XOR7(o[9],  r[0], r[1], r[5], r[6], r[11], r[12], r[14]);
    ARIA_XOR7(o[10], r[2], r[3], r[5], r[6], r[8], r[13], r[15]);
    ARIA_XOR7(o[11], r[2], r[3], r[4], r[7], r[9], r[12], r[14]);
    ARIA_XOR7(o[12], r[1], r[2], r[6], r[7], r[9], r[11], r[12]);
    ARIA_XOR7(o[13], r[0], r[3], r[6], r[7], r[8], r[10], r[13]);
    ARIA_XOR7(o[14], r[0], r[3], r[4], r[5], r[9], r[11], r[14]);
    ARIA_XOR7(o[15], r[1], r[2], r[4], r[5], r[8], r[10], r[15]);
    memcpy(r, o, sizeof(o));
}

/* Block-major <-> bytesliced.  In register i = block i; out register j holds
 * byte j of every block. */
static void aria_transpose16(__m128i r[16])
{
    __m128i t[16];
    int i;
    int j;

    for (i = 0; i < 16; i += 2) {
        t[i] = _mm_unpacklo_epi8(r[i], r[i + 1]);
        t[i + 1] = _mm_unpackhi_epi8(r[i], r[i + 1]);
    }
    for (i = 0; i < 16; i += 4) {
        r[i] = _mm_unpacklo_epi16(t[i], t[i + 2]);
        r[i + 1] = _mm_unpackhi_epi16(t[i], t[i + 2]);
        r[i + 2] = _mm_unpacklo_epi16(t[i + 1], t[i + 3]);
        r[i + 3] = _mm_unpackhi_epi16(t[i + 1], t[i + 3]);
    }
    for (i = 0; i < 16; i += 8) {
        for (j = 0; j < 4; j++) {
            t[i + j] = _mm_unpacklo_epi32(r[i + j], r[i + 4 + j]);
            t[i + 4 + j] = _mm_unpackhi_epi32(r[i + j], r[i + 4 + j]);
        }
        for (j = 0; j < 8; j++) {
            r[i + j] = t[i + j];
        }
    }
    for (j = 0; j < 8; j++) {
        t[j] = _mm_unpacklo_epi64(r[j], r[8 + j]);
        t[8 + j] = _mm_unpackhi_epi64(r[j], r[8 + j]);
    }
    for (j = 0; j < 16; j++) {
        r[j] = t[j];
    }
    {
        static const unsigned char perm[16] = {
            0, 8, 4, 12, 1, 9, 5, 13, 2, 10, 6, 14, 3, 11, 7, 15
        };
        for (j = 0; j < 16; j++) {
            t[j] = r[perm[j]];
        }
        for (j = 0; j < 16; j++) {
            r[j] = t[j];
        }
    }
}

/* One ARIA data-randomising layer over sixteen blocks (RFC 5794 2.3).
 * `rk` is the encryption schedule (ek) or the decryption schedule (dk); the
 * round structure is identical for both. */
static void aria16(uint8_t *out, const uint8_t *in, const uint8_t *rk,
                   unsigned rounds)
{
    __m128i r[16];
    unsigned i;
    int j;

    for (j = 0; j < 16; j++) {
        r[j] = aria_ld(in + 16 * (size_t)j);
    }
    aria_transpose16(r);

    for (i = 0; i + 1u < rounds; i++) {
        for (j = 0; j < 16; j++) {
            r[j] = _mm_xor_si128(r[j],
                                 _mm_set1_epi8((char)rk[16u * i + (unsigned)j]));
        }
        if ((i & 1u) == 0u) {
            aria_sl1(r);
        } else {
            aria_sl2(r);
        }
        aria_diff(r);
    }
    for (j = 0; j < 16; j++) {
        r[j] = _mm_xor_si128(
            r[j], _mm_set1_epi8((char)rk[16u * (rounds - 1u) + (unsigned)j]));
    }
    aria_sl2(r);
    for (j = 0; j < 16; j++) {
        r[j] = _mm_xor_si128(
            r[j], _mm_set1_epi8((char)rk[16u * rounds + (unsigned)j]));
    }

    aria_transpose16(r);
    for (j = 0; j < 16; j++) {
        aria_st(out + 16 * (size_t)j, r[j]);
    }
}

/*
 * Process every whole group of sixteen blocks with the accelerated kernel and
 * return the number of blocks consumed.  The caller runs the portable kernel
 * over the remainder, so this never sees a partial group.
 */
size_t aead_aria_aesni_blocks(uint8_t *out, const uint8_t *in, size_t nblocks,
                              const uint8_t *rk, unsigned rounds)
{
    size_t done = 0u;

    if (out == NULL || in == NULL || rk == NULL) {
        return 0u;
    }
    if (rounds != 12u && rounds != 14u && rounds != 16u) {
        return 0u;
    }
    while (nblocks - done >= 16u) {
        aria16(out + 16u * done, in + 16u * done, rk, rounds);
        done += 16u;
    }
    return done;
}

/* 1 when the AES-NI ARIA path may run on this CPU. */
int aead_aria_aesni_ok(void)
{
    return aead_cpu_has(AEAD_CPU_AESNI) != 0;
}
