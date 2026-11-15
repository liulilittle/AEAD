/*
 * aesni_camellia.c -- Camellia (RFC 3713) with AES-NI S-boxes, 16 blocks in
 * parallel.
 *
 * WHY THIS EXISTS
 * ---------------
 * The portable kernel in src/soft/camellia_soft.c is table-driven: each round
 * of the F function reads eight bytes of one 256-byte S-box, and the FL layers
 * do 32-bit rotations over a 64-bit half.  Camellia's four S-boxes are all the
 * AES S-box conjugated by affine maps and byte rotations (RFC 3713 2.4.1), so
 * AES-NI can produce them with no table at all:
 *
 *   SBOX1(x) = post(AES_SBOX(pre(x)))          (AES_SBOX from AESENCLAST)
 *   SBOX2(x) = SBOX1(x) <<< 1
 *   SBOX3(x) = SBOX1(x) <<< 7
 *   SBOX4(x) = SBOX1(x <<< 1)
 *
 * The field isomorphism pre/post is the two-nibble VPSHUFB split; the tables
 * below were derived from RFC 3713's SBOX1 and are pinned by
 * tests/x86/test_aesni_camellia.c against all 256 inputs, not by inspection.
 *
 * LAYOUT
 * ------
 * Sixteen blocks are held bytesliced: register r holds byte r of all sixteen
 * blocks.  The F function then runs on eight registers with one AES
 * instruction per register and the diffusion is a byte-wise XOR, so a full
 * 18-round block is 18*8 AES instructions plus the diffusion for SIXTEEN
 * blocks.  The rotations in SBOX2/SBOX3/SBOX4 and in FL/FL^-1 are the only
 * part that needs care: SSE has no 8-bit shift, so a rotate is assembled from
 * two 16-bit shifts with byte-boundary masks (see rotl8 and rotl32_1).
 *
 * The byteslice transpose is the four-stage unpack butterfly plus the output
 * register permutation {0,8,4,12,1,9,5,13,2,10,6,14,3,11,7,15}; it is checked
 * against a scalar reference in the test.
 *
 * SECURITY: the AES-NI path is branch-free and touches no data-dependent
 * table, so it removes the cache-timing leakage the portable kernel documents
 * (src/soft/camellia_soft.c).  It is therefore the preferred path.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* S-box tables (derived from RFC 3713 2.4.1, see tests)               */
/* ------------------------------------------------------------------ */

/*
 * Camellia works in GF(2^8) mod x^8+x^6+x^5+x^3+1, AES in mod
 * x^8+x^4+x^3+x+1.  The pre/post affine maps carry one field to the other and
 * back, so AESENCLAST's S-box can stand in for Camellia's.  Each map is an
 * 8x8 GF(2) matrix evaluated by the two-nibble VPSHUFB split:
 * lo[i] = f(0x0i), hi[i] = f(0i0) ^ f(0).
 */
static const uint8_t cam_pre_lo[16] = {
    0x45, 0xe8, 0x40, 0xed, 0x2e, 0x83, 0x2b, 0x86,
    0x4b, 0xe6, 0x4e, 0xe3, 0x20, 0x8d, 0x25, 0x88
};
static const uint8_t cam_pre_hi[16] = {
    0x00, 0x51, 0xf1, 0xa0, 0x8a, 0xdb, 0x7b, 0x2a,
    0x09, 0x58, 0xf8, 0xa9, 0x83, 0xd2, 0x72, 0x23
};
static const uint8_t cam_post_lo[16] = {
    0x3c, 0xcc, 0xcf, 0x3f, 0x32, 0xc2, 0xc1, 0x31,
    0xdc, 0x2c, 0x2f, 0xdf, 0xd2, 0x22, 0x21, 0xd1
};
static const uint8_t cam_post_hi[16] = {
    0x00, 0xf9, 0x86, 0x7f, 0xd7, 0x2e, 0x51, 0xa8,
    0xa4, 0x5d, 0x22, 0xdb, 0x73, 0x8a, 0xf5, 0x0c
};

/* AESENCLAST applies ShiftRows; InvShiftRows undoes it, leaving the pure
 * S-box.  The tables are pinned by the test against RFC 3713's SBOX1. */
static const uint8_t cam_inv_shift[16] = {
    0x00, 0x0d, 0x0a, 0x07, 0x04, 0x01, 0x0e, 0x0b,
    0x08, 0x05, 0x02, 0x0f, 0x0c, 0x09, 0x06, 0x03
};

static inline __m128i cam_ld(const void *p)
{
    return _mm_loadu_si128((const __m128i *)(const void *)p);
}

static inline void cam_st(void *p, __m128i v)
{
    _mm_storeu_si128((__m128i *)(void *)p, v);
}

/* 8x8 GF(2) matrix as a two-nibble VPSHUFB lookup. */
static inline __m128i cam_aff(__m128i x, const uint8_t lo[16],
                              const uint8_t hi[16])
{
    __m128i m = _mm_set1_epi8(0x0f);
    __m128i l = cam_ld(lo);
    __m128i h = cam_ld(hi);

    return _mm_xor_si128(_mm_shuffle_epi8(l, _mm_and_si128(x, m)),
                         _mm_shuffle_epi8(h, _mm_and_si128(_mm_srli_epi16(x, 4),
                                                           m)));
}

/* Camellia SBOX1: the AES-NI S-box conjugated by the field isomorphism. */
static inline __m128i cam_s1(__m128i x)
{
    __m128i p = cam_aff(x, cam_pre_lo, cam_pre_hi);
    __m128i a = _mm_shuffle_epi8(_mm_aesenclast_si128(p, _mm_setzero_si128()),
                                 cam_ld(cam_inv_shift));
    return cam_aff(a, cam_post_lo, cam_post_hi);
}

/*
 * Byte-level rotate left by n (1..7), bytesliced.  SSE has no 8-bit shift: a
 * 16-bit shift moves bits across the byte boundary, so each half of a lane is
 * assembled from separately masked terms.  In a lane (hi<<8 | lo):
 *   slli = (lo << n) | (hi << n) << 8   ->  low byte is the shifted low byte
 *   srli = (hi >> (8-n)) | (lo >> (8-n)) ->  high byte is the shifted high byte
 * The two cross-boundary carries are the only bits masked off.
 */
/* Broadcast a 16-bit mask.  The cast lives here so MSVC's /W4 /WX does not
 * see a narrowing constant at every call site (C4310); the value is the same
 * 16-bit pattern, and going through a function argument is a plain
 * implementation-defined conversion rather than a constant-expression
 * truncation diagnostic. */
static __inline __m128i cam_set1_epi16(int v)
{
    return _mm_set1_epi16((short)v);
}

static inline __m128i cam_rotl8(__m128i x, unsigned n)
{
    __m128i slli = _mm_slli_epi16(x, (int)n);
    __m128i srli = _mm_srli_epi16(x, (int)(8u - n));
    __m128i lo = _mm_or_si128(
        _mm_and_si128(slli, cam_set1_epi16(0x00ff)),
        _mm_and_si128(srli, cam_set1_epi16((int)((0xffu >> (8u - n)) & 0xffu))));
    __m128i hi = _mm_or_si128(
        _mm_and_si128(slli, cam_set1_epi16((int)(((0xffu << n) & 0xffu) << 8))),
        _mm_and_si128(srli, cam_set1_epi16(0xff00)));
    return _mm_or_si128(lo, hi);
}

/*
 * The FL/FL^-1 layers rotate a 32-bit half left by one.  In the bytesliced
 * layout the four bytes of the half live in four registers a[0..3] (a[0] is
 * the most significant byte), and the rotate moves each byte left and takes
 * its carry from the next register.  The per-byte shifts are again assembled
 * from masked 16-bit shifts; the carry (a[i] >> 7) lands in bit 0 of the same
 * byte position, which is exactly where the next register's bit 0 belongs.
 */
static inline __m128i cam_bsl1(__m128i x)
{
    return _mm_and_si128(_mm_slli_epi16(x, 1), cam_set1_epi16(0xfefe));
}

static inline __m128i cam_bsr7(__m128i x)
{
    return _mm_and_si128(_mm_srli_epi16(x, 7), cam_set1_epi16(0x0101));
}

static void cam_rotl32_1(const __m128i a[4], __m128i b[4])
{
    b[0] = _mm_or_si128(cam_bsl1(a[0]), cam_bsr7(a[1]));
    b[1] = _mm_or_si128(cam_bsl1(a[1]), cam_bsr7(a[2]));
    b[2] = _mm_or_si128(cam_bsl1(a[2]), cam_bsr7(a[3]));
    b[3] = _mm_or_si128(cam_bsl1(a[3]), cam_bsr7(a[0]));
}

/* ------------------------------------------------------------------ */
/* F, FL, FL^-1 (RFC 3713 2.4)                                        */
/* ------------------------------------------------------------------ */

/* F over eight bytesliced registers (one 64-bit half).  `in` is not modified. */
static void cam_f(const __m128i in[8], const uint8_t ke[8], __m128i y[8])
{
    __m128i x[8];
    __m128i t[8];
    int i;

    for (i = 0; i < 8; i++) {
        x[i] = _mm_xor_si128(in[i], _mm_set1_epi8((char)ke[i]));
    }
    t[0] = cam_s1(x[0]);
    t[1] = cam_rotl8(cam_s1(x[1]), 1u);
    t[2] = cam_rotl8(cam_s1(x[2]), 7u);
    t[3] = cam_s1(cam_rotl8(x[3], 1u));
    t[4] = cam_rotl8(cam_s1(x[4]), 1u);
    t[5] = cam_rotl8(cam_s1(x[5]), 7u);
    t[6] = cam_s1(cam_rotl8(x[6], 1u));
    t[7] = cam_s1(x[7]);

#define CAM_XOR6(d, a, b, c, e, f, g)                                          \
    do {                                                                       \
        __m128i t1 = _mm_xor_si128(_mm_xor_si128(a, b), _mm_xor_si128(c, e));   \
        d = _mm_xor_si128(_mm_xor_si128(t1, f), g);                            \
    } while (0)
#define CAM_XOR5(d, a, b, c, e, f)                                             \
    do {                                                                       \
        __m128i t1 = _mm_xor_si128(_mm_xor_si128(a, b), _mm_xor_si128(c, e));   \
        d = _mm_xor_si128(t1, f);                                              \
    } while (0)
    CAM_XOR6(y[0], t[0], t[2], t[3], t[5], t[6], t[7]);
    CAM_XOR6(y[1], t[0], t[1], t[3], t[4], t[6], t[7]);
    CAM_XOR6(y[2], t[0], t[1], t[2], t[4], t[5], t[7]);
    CAM_XOR6(y[3], t[1], t[2], t[3], t[4], t[5], t[6]);
    CAM_XOR5(y[4], t[0], t[1], t[5], t[6], t[7]);
    CAM_XOR5(y[5], t[1], t[2], t[4], t[6], t[7]);
    CAM_XOR5(y[6], t[2], t[3], t[4], t[5], t[7]);
    CAM_XOR5(y[7], t[0], t[3], t[4], t[5], t[6]);
#undef CAM_XOR6
#undef CAM_XOR5
}

/* FL: x1 = r[0..3], x2 = r[4..7]. */
static void cam_fl(__m128i r[8], const uint8_t ke[8])
{
    __m128i k1[4];
    __m128i k2[4];
    __m128i a[4];
    __m128i b[4];
    int i;

    for (i = 0; i < 4; i++) {
        k1[i] = _mm_set1_epi8((char)ke[i]);
        k2[i] = _mm_set1_epi8((char)ke[4 + i]);
        a[i] = _mm_and_si128(r[i], k1[i]);
    }
    cam_rotl32_1(a, b);
    for (i = 0; i < 4; i++) {
        r[4 + i] = _mm_xor_si128(r[4 + i], b[i]);
    }
    for (i = 0; i < 4; i++) {
        r[i] = _mm_xor_si128(r[i], _mm_or_si128(r[4 + i], k2[i]));
    }
}

static void cam_flinv(__m128i r[8], const uint8_t ke[8])
{
    __m128i k1[4];
    __m128i k2[4];
    __m128i a[4];
    __m128i b[4];
    int i;

    for (i = 0; i < 4; i++) {
        k1[i] = _mm_set1_epi8((char)ke[i]);
        k2[i] = _mm_set1_epi8((char)ke[4 + i]);
        r[i] = _mm_xor_si128(r[i], _mm_or_si128(r[4 + i], k2[i]));
    }
    for (i = 0; i < 4; i++) {
        a[i] = _mm_and_si128(r[i], k1[i]);
    }
    cam_rotl32_1(a, b);
    for (i = 0; i < 4; i++) {
        r[4 + i] = _mm_xor_si128(r[4 + i], b[i]);
    }
}

/* ------------------------------------------------------------------ */
/* Byteslice transpose                                                 */
/* ------------------------------------------------------------------ */

/* Block-major <-> bytesliced.  In register i = block i; out register j holds
 * byte j of every block.  The final permutation maps the butterfly's output
 * order to byte order. */
static void cam_transpose16(__m128i r[16])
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

/* ------------------------------------------------------------------ */
/* One group of sixteen blocks                                         */
/* ------------------------------------------------------------------ */

/*
 * `rk` is the 64-bit big-endian schedule produced by
 * aead_camellia_expand_key(); `rounds` is 18 or 24.  The round structure is
 * RFC 3713 2.3: whitening, then rounds/6 groups of six F rounds with an FL
 * layer after every group but the last, then the final whitening.
 */
static void camellia16(uint8_t *out, const uint8_t *in, const uint8_t *rk,
                       unsigned rounds)
{
    __m128i r[16];
    __m128i y[8];
    unsigned g;
    unsigned i;
    unsigned gcount = rounds / 6u;
    unsigned j;

    for (j = 0; j < 16; j++) {
        r[j] = cam_ld(in + 16 * (size_t)j);
    }
    cam_transpose16(r);

    /* d1 ^= kw1 (r0..r7), d2 ^= kw2 (r8..r15). */
    for (j = 0; j < 8; j++) {
        r[j] = _mm_xor_si128(r[j], _mm_set1_epi8((char)rk[j]));
        r[8 + j] = _mm_xor_si128(r[8 + j], _mm_set1_epi8((char)rk[8 + j]));
    }

    for (g = 0; g < gcount; g++) {
        unsigned base = 2u + 8u * g;

        for (i = 0; i < 6u; i++) {
            const uint8_t *ke = rk + 8u * (base + i);
            if ((i & 1u) == 0u) {
                cam_f(&r[0], ke, y);
                for (j = 0; j < 8; j++) {
                    r[8 + j] = _mm_xor_si128(r[8 + j], y[j]);
                }
            } else {
                cam_f(&r[8], ke, y);
                for (j = 0; j < 8; j++) {
                    r[j] = _mm_xor_si128(r[j], y[j]);
                }
            }
        }
        if (g + 1u < gcount) {
            cam_fl(&r[0], rk + 8u * (base + 6u));
            cam_flinv(&r[8], rk + 8u * (base + 7u));
        }
    }

    /* d2 ^= kw3, d1 ^= kw4. */
    {
        unsigned fb = 8u * gcount;
        for (j = 0; j < 8; j++) {
            r[8 + j] = _mm_xor_si128(
                r[8 + j], _mm_set1_epi8((char)(unsigned char)rk[8u * fb + (unsigned)j]));
            r[j] = _mm_xor_si128(
                r[j],
                _mm_set1_epi8((char)(unsigned char)rk[8u * fb + 8u + (unsigned)j]));
        }
    }

    /* Store: out bytes 0..7 = d2, 8..15 = d1. */
    {
        __m128i o[16];
        for (j = 0; j < 8; j++) {
            o[j] = r[8 + j];
            o[8 + j] = r[j];
        }
        cam_transpose16(o);
        for (j = 0; j < 16; j++) {
            cam_st(out + 16 * (size_t)j, o[j]);
        }
    }
}

/*
 * Process every whole group of sixteen blocks with the accelerated kernel and
 * return the number of blocks consumed.  The caller runs the portable kernel
 * over the remainder, so this never sees a partial group.  `rk` is the
 * encryption schedule produced by aead_camellia_expand_key().
 */
size_t aead_camellia_aesni_blocks(uint8_t *out, const uint8_t *in,
                                  size_t nblocks, const uint8_t *rk,
                                  unsigned rounds)
{
    size_t done = 0u;

    if (out == NULL || in == NULL || rk == NULL) {
        return 0u;
    }
    if (rounds != 18u && rounds != 24u) {
        return 0u;
    }
    while (nblocks - done >= 16u) {
        camellia16(out + 16u * done, in + 16u * done, rk, rounds);
        done += 16u;
    }
    return done;
}

/* 1 when the AES-NI Camellia path may run on this CPU. */
int aead_camellia_aesni_ok(void)
{
    return aead_cpu_has(AEAD_CPU_AESNI) != 0;
}
