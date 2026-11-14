/*
 * aria_neon.c -- ARIA (RFC 5794) with the ARMv8 Crypto Extension S-boxes,
 * sixteen blocks in parallel.
 *
 * WHY THIS EXISTS
 * ---------------
 * The portable kernel in src/soft/aria_soft.c is table-driven: each round does
 * sixteen 256-byte table lookups plus the byte-wise diffusion layer.  ARIA's
 * four S-boxes are all AES S-boxes conjugated by affine maps (RFC 5794 2.4.2),
 * so the ARMv8 Crypto Extension can produce them without a table:
 *
 *   SB1 = InvShiftRows(AESE(x, 0))                 (the pure AES S-box)
 *   SB3 = ShiftRows(AESD(x, 0))                    (the AES inverse S-box)
 *   SB2 = f2(SB1(x))
 *   SB4 = SB3(f2^-1(x))
 *
 * AESE(x, 0) is ShiftRows(SubBytes(x)); the ShiftRows permutation is undone
 * with a single VQTB (vld1q_u8 + vqtbl1q_u8), so the pure S-box is one AESE
 * plus one table gather.  AESD(x, 0) is InvShiftRows(InvSubBytes(x)) and needs
 * the inverse permutation, which is the ShiftRows source map.  Both
 * permutations were derived from the instruction itself under qemu-aarch64
 * (build/sp3-arm/probe/probe_sbox.c, which proves the AES S-box identity for
 * all 256 inputs), not assumed from the x86 code; the resulting SB1..SB4 are
 * pinned by the RFC 5794 KATs in tests/arm/test_arm_neon_blocks.c.
 *
 * LAYOUT
 * ------
 * Sixteen blocks are held bytesliced: register r holds byte r of all sixteen
 * blocks.  In that layout the S-box is one AESE instruction per register (the
 * same function across the sixteen blocks) and the diffusion layer A is a
 * byte-wise XOR of seven registers, so a round is 16 AESE instructions plus
 * 96 XORs for SIXTEEN blocks.  The portable kernel needs 16*16 = 256 table
 * lookups plus 16*96 byte XORs for the same work.
 *
 * The byteslice transpose is the four-stage vzip butterfly plus the output
 * register permutation {0,8,4,12,1,9,5,13,2,10,6,14,3,11,7,15}; it is checked
 * against the portable scalar kernel by the parity tests in
 * tests/arm/test_arm_neon_blocks.c.
 *
 * SECURITY: this path is branch-free and touches no data-dependent table, so
 * it removes the cache-timing leakage the portable kernel documents
 * (src/soft/aria_soft.c).
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "aead_arm_internal.h"

#include <stddef.h>
#include <stdint.h>

#if defined(__ARM_FEATURE_CRYPTO) && (__ARM_FEATURE_CRYPTO != 0)
#  define AEAD_ARM_ARIA_CE 1
#else
#  define AEAD_ARM_ARIA_CE 0
#endif

#if AEAD_ARM_ARIA_CE

#  include <arm_neon.h>
#  include "aead_arm_byteslice.h"

/* ------------------------------------------------------------------ */
/* S-box building blocks                                               */
/* ------------------------------------------------------------------ */

/* ShiftRows source map: y = ShiftRows(x) has y[j] = x[sigma[j]].  Derived from
 * the AESE instruction under qemu-aarch64 (build/sp3-arm/probe/probe_sbox.c).
 * sigma     = {0,5,10,15,4,9,14,3,8,13,2,7,12,1,6,11}
 * sigma_inv = {0,0d,0a,07,04,01,0e,0b,08,05,02,0f,0c,09,06,03} */
static const uint8_t aria_sigma[16] = {
    0x00, 0x05, 0x0a, 0x0f, 0x04, 0x09, 0x0e, 0x03,
    0x08, 0x0d, 0x02, 0x07, 0x0c, 0x01, 0x06, 0x0b
};
static const uint8_t aria_sigma_inv[16] = {
    0x00, 0x0d, 0x0a, 0x07, 0x04, 0x01, 0x0e, 0x0b,
    0x08, 0x05, 0x02, 0x0f, 0x0c, 0x09, 0x06, 0x03
};

/* Affine tables (RFC 5794 2.4.2).  lo[i] = f(0x0i), hi[i] = f(0i0) ^ f(0). */
static const uint8_t aria_f2_lo[16] = {
    0x88, 0x0d, 0x37, 0xb2, 0x00, 0x85, 0xbf, 0x3a,
    0xa8, 0x2d, 0x17, 0x92, 0x20, 0xa5, 0x9f, 0x1a
};
static const uint8_t aria_f2_hi[16] = {
    0x00, 0x3e, 0xd4, 0xea, 0x84, 0xba, 0x50, 0x6e,
    0xcd, 0xf3, 0x19, 0x27, 0x49, 0x77, 0x9d, 0xa3
};
static const uint8_t aria_f2i_lo[16] = {
    0x04, 0x45, 0xee, 0xaf, 0x17, 0x56, 0xfd, 0xbc,
    0x53, 0x12, 0xb9, 0xf8, 0x40, 0x01, 0xaa, 0xeb
};
static const uint8_t aria_f2i_hi[16] = {
    0x00, 0xb6, 0x08, 0xbe, 0xd6, 0x60, 0xde, 0x68,
    0x53, 0xe5, 0x5b, 0xed, 0x85, 0x33, 0x8d, 0x3b
};

#  define ARIA_ZERO vdupq_n_u8(0)

/* Pure AES S-box (SB1): undo ShiftRows in AESE(x, 0). */
static inline uint8x16_t aria_sbox(uint8x16_t x)
{
    return aead_arm_tbl1q(vaeseq_u8(x, ARIA_ZERO), vld1q_u8(aria_sigma_inv));
}

/* Pure AES inverse S-box (SB3): undo InvShiftRows in AESD(x, 0). */
static inline uint8x16_t aria_isbox(uint8x16_t x)
{
    return aead_arm_tbl1q(vaesdq_u8(x, ARIA_ZERO), vld1q_u8(aria_sigma));
}

/* 8x8 GF(2) matrix as a two-nibble VQTB split. */
#  define ARIA_AFF(x, m15, lo, hi)                                          \
    veorq_u8(aead_arm_tbl1q((lo), vandq_u8((x), (m15))),                       \
             aead_arm_tbl1q((hi), vshrq_n_u8((x), 4)))

static inline uint8x16_t aria_s1(uint8x16_t x)
{
    return aria_sbox(x);
}

static inline uint8x16_t aria_s2(uint8x16_t x, uint8x16_t m15,
                                 uint8x16_t lo, uint8x16_t hi)
{
    return ARIA_AFF(aria_sbox(x), m15, lo, hi);
}

static inline uint8x16_t aria_s3(uint8x16_t x)
{
    return aria_isbox(x);
}

static inline uint8x16_t aria_s4(uint8x16_t x, uint8x16_t m15,
                                 uint8x16_t lo, uint8x16_t hi)
{
    return aria_isbox(ARIA_AFF(x, m15, lo, hi));
}

/* SL1 (RFC 5794 2.4.2): SB1 SB2 SB3 SB4 on byte lanes 0,1,2,3. */
static void aria_sl1(uint8x16_t r[16], uint8x16_t m15,
                     uint8x16_t f2lo, uint8x16_t f2hi,
                     uint8x16_t f2ilo, uint8x16_t f2ihi)
{
    int j;

    for (j = 0; j < 16; j += 4) {
        r[j + 0] = aria_s1(r[j + 0]);
        r[j + 1] = aria_s2(r[j + 1], m15, f2lo, f2hi);
        r[j + 2] = aria_s3(r[j + 2]);
        r[j + 3] = aria_s4(r[j + 3], m15, f2ilo, f2ihi);
    }
}

/* SL2 (RFC 5794 2.4.2): SB3 SB4 SB1 SB2 on byte lanes 0,1,2,3. */
static void aria_sl2(uint8x16_t r[16], uint8x16_t m15,
                     uint8x16_t f2lo, uint8x16_t f2hi,
                     uint8x16_t f2ilo, uint8x16_t f2ihi)
{
    int j;

    for (j = 0; j < 16; j += 4) {
        r[j + 0] = aria_s3(r[j + 0]);
        r[j + 1] = aria_s4(r[j + 1], m15, f2ilo, f2ihi);
        r[j + 2] = aria_s1(r[j + 2]);
        r[j + 3] = aria_s2(r[j + 3], m15, f2lo, f2hi);
    }
}

/* A, the diffusion layer (RFC 5794 2.4.3).  Each output byte is the XOR of
 * seven whole input bytes, so in the bytesliced layout it is a register XOR. */
#define ARIA_XOR7(d, a, b, c, e, f, g, h)                                  \
    do {                                                                    \
        uint8x16_t t_ = veorq_u8(veorq_u8((a), (b)), veorq_u8((c), (e)));   \
        (d) = veorq_u8(veorq_u8(t_, (f)), veorq_u8((g), (h)));              \
    } while (0)

static void aria_diff(uint8x16_t r[16])
{
    uint8x16_t o[16];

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
    __builtin_memcpy(r, o, sizeof(o));
}

/* Block-major <-> bytesliced: aead_arm_byteslice.h. */

/* One ARIA data-randomising layer over sixteen blocks (RFC 5794 2.3).  `rk`
 * is the encryption schedule (ek) or the decryption schedule (dk); the round
 * structure is identical for both. */
static void aria16(uint8_t *out, const uint8_t *in, const uint8_t *rk,
                   unsigned rounds)
{
    uint8x16_t r[16];
    uint8x16_t m15 = vdupq_n_u8(0x0fu);
    uint8x16_t f2lo = vld1q_u8(aria_f2_lo);
    uint8x16_t f2hi = vld1q_u8(aria_f2_hi);
    uint8x16_t f2ilo = vld1q_u8(aria_f2i_lo);
    uint8x16_t f2ihi = vld1q_u8(aria_f2i_hi);
    unsigned i;
    int j;

    for (j = 0; j < 16; j++) {
        r[j] = vld1q_u8(in + 16 * (size_t)j);
    }
    aead_arm_transpose16(r);

    for (i = 0; i + 1u < rounds; i++) {
        for (j = 0; j < 16; j++) {
            r[j] = veorq_u8(r[j],
                            vdupq_n_u8(rk[16u * i + (unsigned)j]));
        }
        if ((i & 1u) == 0u) {
            aria_sl1(r, m15, f2lo, f2hi, f2ilo, f2ihi);
        } else {
            aria_sl2(r, m15, f2lo, f2hi, f2ilo, f2ihi);
        }
        aria_diff(r);
    }
    for (j = 0; j < 16; j++) {
        r[j] = veorq_u8(r[j],
                        vdupq_n_u8(rk[16u * (rounds - 1u) + (unsigned)j]));
    }
    aria_sl2(r, m15, f2lo, f2hi, f2ilo, f2ihi);
    for (j = 0; j < 16; j++) {
        r[j] = veorq_u8(r[j],
                        vdupq_n_u8(rk[16u * rounds + (unsigned)j]));
    }

    aead_arm_transpose16(r);
    for (j = 0; j < 16; j++) {
        vst1q_u8(out + 16 * (size_t)j, r[j]);
    }
}

/*
 * Process every whole group of sixteen blocks with the accelerated kernel and
 * return the number of blocks consumed.  The caller runs the portable kernel
 * over the remainder, so this never sees a partial group.
 */
size_t aead_aria_neon_blocks(uint8_t *out, const uint8_t *in, size_t nblocks,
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

#else /* !AEAD_ARM_ARIA_CE */

/*
 * Built without -march=armv8-a+crypto: the intrinsics are unavailable, so this
 * slot is not published.  The dispatcher falls back to the portable kernel.
 */
size_t aead_aria_neon_blocks(uint8_t *out, const uint8_t *in, size_t nblocks,
                             const uint8_t *rk, unsigned rounds)
{
    (void)out;
    (void)in;
    (void)nblocks;
    (void)rk;
    (void)rounds;
    return 0u;
}

#endif /* AEAD_ARM_ARIA_CE */
