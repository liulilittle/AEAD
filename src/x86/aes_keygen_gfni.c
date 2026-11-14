/*
 * aes_keygen_gfni.c -- AES-128/192/256 key schedule from the GFNI S-box.
 *
 * The portable schedule (src/soft/aes_soft.c) computes SubBytes
 * arithmetically: M73 forbids a table on the portable AES path, and that is
 * the right choice for a fallback.  But the same table-free code runs on
 * every key setup even when AES-NI is present, and it cost ~10k TSC cycles
 * for AES-128 -- the largest single term in aead_key_init() (audit finding
 * "(3)a").  Accelerated key setup is therefore not optional for the latency
 * of a fresh-context seal.
 *
 * This file is the accelerated counterpart.  GFNI's GF2P8AFFINEINV computes
 * the AES S-box -- the GF(2^8) inverse plus the affine transform -- for a
 * whole 128-bit vector in one instruction.  The recurrence below is exactly
 * the portable one (FIPS-197), with SubWord replaced by that instruction, so
 * the output is byte-identical to aead_aes_expand_key(); the accelerated
 * block kernels all consume the standard schedule, which is why the schedule
 * is shared rather than duplicated per backend.
 *
 * The S-box constant.  GF2P8AFFINEINV's matrix operand is the AES affine
 * matrix, whose rows are the circulant rotations of 0xF1 (bit 0 = LSB), in
 * big-endian byte order (row 0 in the most significant byte):
 *
 *     rows F1 E3 C7 8F 1F 3E 7C F8   ->   0xF1E3C78F1F3E7CF8
 *
 * Two GFNI instructions (the affine transform and the immediate 0x63) then
 * reproduce S(x) for all 256 inputs; the probe that pinned this constant
 * checks every entry, not a sample.
 *
 * Compile flags: -mgfni -mavx2 -msse4.1 (the `_gfni.c` suffix rule in
 * CMakeLists.txt).  The function is only reached when the GFNI backend is
 * available, so it never executes on a CPU that lacks the instruction.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* AES affine matrix, big-endian row order, for GF2P8AFFINEINV. */
#define AEAD_GFNI_SBOX_MAT 0xF1E3C78F1F3E7CF8ULL

static __m128i aes_sbox128(__m128i v)
{
    return _mm_gf2p8affineinv_epi64_epi8(
        v, _mm_set1_epi64x((long long)AEAD_GFNI_SBOX_MAT), 0x63);
}

/* Apply the AES S-box to the four bytes of `w` (byte 0 = LSB), preserving the
 * byte order.  The three high bytes of the vector are S-boxed too, but they
 * are discarded on extract. */
static uint32_t aes_hw_subword(uint32_t w)
{
    __m128i v = _mm_cvtsi32_si128((int)w);

    v = aes_sbox128(v);
    return (uint32_t)_mm_cvtsi128_si32(v);
}

void aead_aes_expand_key_gfni(uint8_t *rk, const uint8_t *key, size_t key_len,
                              unsigned *rounds)
{
    static const uint8_t rcon[11] = {
        0x00u, 0x01u, 0x02u, 0x04u, 0x08u, 0x10u,
        0x20u, 0x40u, 0x80u, 0x1bu, 0x36u
    };
    unsigned nk = (unsigned)(key_len / 4u);   /* 4, 6 or 8 */
    unsigned nr = nk + 6u;                    /* 10, 12 or 14 */
    unsigned total = 4u * (nr + 1u);          /* 44, 52 or 60 words */
    unsigned i;

    for (i = 0u; i < (unsigned)key_len; i++) {
        rk[i] = key[i];
    }

    for (i = nk; i < total; i++) {
        uint32_t t = aead_load_le32(rk + (i - 1u) * 4u);

        if (i % nk == 0u) {
            /* RotWord then SubWord, with the round constant in byte 0. */
            t = aes_hw_subword((t >> 8) | (t << 24));
            t ^= (uint32_t)rcon[i / nk];
        } else if (nk > 6u && (i % nk) == 4u) {
            t = aes_hw_subword(t);
        }

        aead_store_le32(rk + i * 4u,
                        aead_load_le32(rk + (i - nk) * 4u) ^ t);
    }

    *rounds = nr;
}
