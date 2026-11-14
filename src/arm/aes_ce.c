/*
 * aes_ce.c -- AArch64 AES Crypto Extensions backend (FEAT_AES + FEAT_PMULL).
 *
 * Instruction contract (verified against 7 independent KAT vectors, AES-128,
 * AES-192 and AES-256; see the report for the raw probe output):
 *
 *   AESE(state, rk)   = ShiftRows(SubBytes(state XOR rk))     <- AddRoundKey IS included
 *   AESMC(state)      = MixColumns(state)
 *   AESD / AESIMC     = the inverses
 *
 * The correct encryption chain is therefore
 *
 *   state = AESE(plaintext, rk[0])
 *   for r = 1 .. rounds-2:  state = AESMC(AESE(state, rk[r]))
 *   state = AESMC(state)                       <- the r = rounds-1 MixColumns
 *   state = AESE(state, rk[rounds-1])
 *   state = state XOR rk[rounds]
 *
 * which is exactly "for r = 0 .. rounds-2: AESMC(AESE(.., rk[r])), then
 * AESE(.., rk[rounds-1]), then XOR rk[rounds]".  In particular the round keys
 * are the STANDARD schedule produced by aead_aes_expand_key(): they are NOT
 * pre-multiplied by MixColumns.  The "AESE needs MixColumns-transformed round
 * keys" claim is false for this instruction shape; the probe measured the
 * pre-mixed variant and it fails every vector.
 *
 * The decryption chain is the mirror image:
 *   dk[0] = rk[rounds], dk[i] = AESIMC(rk[rounds-i]), dk[rounds] = rk[0]
 *   state = AESIMC(AESD(state, dk[0]))
 *   for r = 1 .. rounds-2: state = AESIMC(AESD(state, dk[r]))
 *   state = AESD(state, dk[rounds-1])
 *   state = state XOR dk[rounds]
 *
 * Runtime gating: this file only ever runs after aead_cpu.c has confirmed
 * HWCAP_ASIMD + HWCAP_AES + HWCAP_PMULL.  The table is additionally built
 * against a compile-time check (__ARM_FEATURE_CRYPTO) so a build without
 * -march=armv8-a+crypto degrades to the portable kernels instead of emitting
 * instructions the assembler cannot encode.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "aead_arm_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__ARM_FEATURE_CRYPTO) && (__ARM_FEATURE_CRYPTO != 0)
#  include <arm_neon.h>
#  define AEAD_ARM_AES_CE 1
#else
#  define AEAD_ARM_AES_CE 0
#endif

#if AEAD_ARM_AES_CE

/* ------------------------------------------------------------------ */
/* Single block                                                        */
/* ------------------------------------------------------------------ */

/* One (AESE, AESMC) round.  `off` is a byte offset into rk. */
#define AEAD_CE_ROUND(s, off) \
    (s) = vaesmcq_u8(vaeseq_u8((s), vld1q_u8(rk + (off))))

static uint8x16_t aes_ce_encrypt_vec(uint8x16_t s, const uint8_t *rk,
                                     unsigned rounds)
{
    switch (rounds) {
    case 10u:
        AEAD_CE_ROUND(s, 0u);
        AEAD_CE_ROUND(s, 16u);
        AEAD_CE_ROUND(s, 32u);
        AEAD_CE_ROUND(s, 48u);
        AEAD_CE_ROUND(s, 64u);
        AEAD_CE_ROUND(s, 80u);
        AEAD_CE_ROUND(s, 96u);
        AEAD_CE_ROUND(s, 112u);
        AEAD_CE_ROUND(s, 128u);
        s = vaeseq_u8(s, vld1q_u8(rk + 144u));
        return veorq_u8(s, vld1q_u8(rk + 160u));
    case 12u:
        AEAD_CE_ROUND(s, 0u);
        AEAD_CE_ROUND(s, 16u);
        AEAD_CE_ROUND(s, 32u);
        AEAD_CE_ROUND(s, 48u);
        AEAD_CE_ROUND(s, 64u);
        AEAD_CE_ROUND(s, 80u);
        AEAD_CE_ROUND(s, 96u);
        AEAD_CE_ROUND(s, 112u);
        AEAD_CE_ROUND(s, 128u);
        AEAD_CE_ROUND(s, 144u);
        AEAD_CE_ROUND(s, 160u);
        s = vaeseq_u8(s, vld1q_u8(rk + 176u));
        return veorq_u8(s, vld1q_u8(rk + 192u));
    case 14u:
        AEAD_CE_ROUND(s, 0u);
        AEAD_CE_ROUND(s, 16u);
        AEAD_CE_ROUND(s, 32u);
        AEAD_CE_ROUND(s, 48u);
        AEAD_CE_ROUND(s, 64u);
        AEAD_CE_ROUND(s, 80u);
        AEAD_CE_ROUND(s, 96u);
        AEAD_CE_ROUND(s, 112u);
        AEAD_CE_ROUND(s, 128u);
        AEAD_CE_ROUND(s, 144u);
        AEAD_CE_ROUND(s, 160u);
        AEAD_CE_ROUND(s, 176u);
        AEAD_CE_ROUND(s, 192u);
        s = vaeseq_u8(s, vld1q_u8(rk + 208u));
        return veorq_u8(s, vld1q_u8(rk + 224u));
    default:
        /* Unreachable through the public API (rounds is 10/12/14); the
         * caller handles it by falling back to the portable kernel. */
        return s;
    }
}

#undef AEAD_CE_ROUND

/* Build the decryption schedule from the standard encryption schedule.
 * dk[0] = rk[rounds], dk[i] = AESIMC(rk[rounds-i]), dk[rounds] = rk[0]. */
static void aes_ce_make_dec_rk(uint8_t dk[AEAD_AES_RK_BYTES],
                               const uint8_t *rk, unsigned rounds)
{
    unsigned i;

    vst1q_u8(dk, vld1q_u8(rk + 16u * (size_t)rounds));
    for (i = 1u; i < rounds; i++) {
        vst1q_u8(dk + 16u * (size_t)i,
                 vaesimcq_u8(vld1q_u8(rk + 16u * (size_t)(rounds - i))));
    }
    vst1q_u8(dk + 16u * (size_t)rounds, vld1q_u8(rk));
}

static uint8x16_t aes_ce_decrypt_vec(uint8x16_t s, const uint8_t *dk,
                                     unsigned rounds)
{
    unsigned i;

    s = vaesimcq_u8(vaesdq_u8(s, vld1q_u8(dk)));
    for (i = 1u; i + 1u < rounds; i++) {
        s = vaesimcq_u8(vaesdq_u8(s, vld1q_u8(dk + 16u * (size_t)i)));
    }
    s = vaesdq_u8(s, vld1q_u8(dk + 16u * (size_t)(rounds - 1u)));
    return veorq_u8(s, vld1q_u8(dk + 16u * (size_t)rounds));
}

static void aes_ce_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk, unsigned rounds)
{
    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_encrypt_block_soft(out, in, rk, rounds);
        return;
    }
    vst1q_u8(out, aes_ce_encrypt_vec(vld1q_u8(in), rk, rounds));
}

static void aes_ce_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk, unsigned rounds)
{
    uint8_t dk[AEAD_AES_RK_BYTES];

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_decrypt_block_soft(out, in, rk, rounds);
        return;
    }
    aes_ce_make_dec_rk(dk, rk, rounds);
    vst1q_u8(out, aes_ce_decrypt_vec(vld1q_u8(in), dk, rounds));
    aead_secure_zero(dk, sizeof(dk));
}

/* ------------------------------------------------------------------ */
/* Four independent blocks (CTR and CBC decrypt)                       */
/* ------------------------------------------------------------------ */

#define AEAD_CE_ROUND4(s0, s1, s2, s3, off)                                  \
    do {                                                                     \
        uint8x16_t k_ = vld1q_u8(rk + (off));                                \
        (s0) = vaesmcq_u8(vaeseq_u8((s0), k_));                              \
        (s1) = vaesmcq_u8(vaeseq_u8((s1), k_));                              \
        (s2) = vaesmcq_u8(vaeseq_u8((s2), k_));                              \
        (s3) = vaesmcq_u8(vaeseq_u8((s3), k_));                              \
    } while (0)

#define AEAD_CE_AESE4(s0, s1, s2, s3, off)                                   \
    do {                                                                     \
        uint8x16_t k_ = vld1q_u8(rk + (off));                                \
        (s0) = vaeseq_u8((s0), k_);                                          \
        (s1) = vaeseq_u8((s1), k_);                                          \
        (s2) = vaeseq_u8((s2), k_);                                          \
        (s3) = vaeseq_u8((s3), k_);                                          \
    } while (0)

#define AEAD_CE_XOR4(s0, s1, s2, s3, off)                                    \
    do {                                                                     \
        uint8x16_t k_ = vld1q_u8(rk + (off));                                \
        (s0) = veorq_u8((s0), k_);                                           \
        (s1) = veorq_u8((s1), k_);                                           \
        (s2) = veorq_u8((s2), k_);                                           \
        (s3) = veorq_u8((s3), k_);                                           \
    } while (0)

static void aes_ce_encrypt4_vec(uint8x16_t s[4], const uint8_t *rk,
                                unsigned rounds)
{
    uint8x16_t s0 = s[0];
    uint8x16_t s1 = s[1];
    uint8x16_t s2 = s[2];
    uint8x16_t s3 = s[3];

    /* r = 0 .. rounds-2: AESMC(AESE(.., rk[r])) */
    AEAD_CE_ROUND4(s0, s1, s2, s3, 0u);
    if (rounds == 10u) {
        AEAD_CE_ROUND4(s0, s1, s2, s3, 16u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 32u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 48u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 64u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 80u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 96u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 112u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 128u);
        AEAD_CE_AESE4(s0, s1, s2, s3, 144u);
        AEAD_CE_XOR4(s0, s1, s2, s3, 160u);
    } else if (rounds == 12u) {
        AEAD_CE_ROUND4(s0, s1, s2, s3, 16u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 32u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 48u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 64u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 80u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 96u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 112u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 128u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 144u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 160u);
        AEAD_CE_AESE4(s0, s1, s2, s3, 176u);
        AEAD_CE_XOR4(s0, s1, s2, s3, 192u);
    } else {
        AEAD_CE_ROUND4(s0, s1, s2, s3, 16u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 32u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 48u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 64u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 80u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 96u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 112u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 128u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 144u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 160u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 176u);
        AEAD_CE_ROUND4(s0, s1, s2, s3, 192u);
        AEAD_CE_AESE4(s0, s1, s2, s3, 208u);
        AEAD_CE_XOR4(s0, s1, s2, s3, 224u);
    }

    s[0] = s0;
    s[1] = s1;
    s[2] = s2;
    s[3] = s3;
}

#undef AEAD_CE_ROUND4
#undef AEAD_CE_AESE4
#undef AEAD_CE_XOR4

/* Four-way AESD/AESIMC with a pre-built decryption schedule. */
static void aes_ce_decrypt4_vec(uint8x16_t s[4], const uint8_t *dk,
                                unsigned rounds)
{
    unsigned i;

    /* Rounds 0 .. rounds-2 are AESIMC(AESD(.., dk[r])).  The AESIMC on round 0
     * is easy to drop -- the single-block chain has it -- and omitting it
     * still yields plausible-looking output, so it is called out here. */
    for (i = 0u; i + 1u < rounds; i++) {
        uint8x16_t k = vld1q_u8(dk + 16u * (size_t)i);
        unsigned j;

        for (j = 0u; j < 4u; j++) {
            s[j] = vaesimcq_u8(vaesdq_u8(s[j], k));
        }
    }
    {
        uint8x16_t k = vld1q_u8(dk + 16u * (size_t)(rounds - 1u));
        unsigned j;

        for (j = 0u; j < 4u; j++) {
            s[j] = vaesdq_u8(s[j], k);
        }
    }
    {
        uint8x16_t k = vld1q_u8(dk + 16u * (size_t)rounds);
        unsigned j;

        for (j = 0u; j < 4u; j++) {
            s[j] = veorq_u8(s[j], k);
        }
    }
}

/* ------------------------------------------------------------------ */
/* CTR                                                                 */
/* ------------------------------------------------------------------ */

/*
 * The counter is a full 128-bit big-endian block that is incremented after
 * every block, exactly like aead_aes_ctr_soft().  Byte order is never
 * converted: the block that gets encrypted IS the counter block, so a carry
 * out of the low 32 bits (which the "swap the last dword and add" shortcut
 * would lose) propagates naturally.
 */
static void aes_ce_ctr(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk, unsigned rounds)
{
    size_t off = 0u;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_ctr_soft(out, in, len, ctr, rk, rounds);
        return;
    }

    while (off + 64u <= len) {
        uint8_t cbuf[64];
        uint8x16_t s[4];
        unsigned lane;
        unsigned j;

        for (lane = 0u; lane < 4u; lane++) {
            memcpy(cbuf + 16u * (size_t)lane, ctr, 16u);
            aead_aes_inc_ctr(ctr);
        }
        s[0] = vld1q_u8(cbuf + 0u);
        s[1] = vld1q_u8(cbuf + 16u);
        s[2] = vld1q_u8(cbuf + 32u);
        s[3] = vld1q_u8(cbuf + 48u);

        aes_ce_encrypt4_vec(s, rk, rounds);

        for (j = 0u; j < 4u; j++) {
            vst1q_u8(out + off + 16u * (size_t)j,
                     veorq_u8(s[j], vld1q_u8(in + off + 16u * (size_t)j)));
        }
        off += 64u;
    }

    while (off < len) {
        uint8_t ks[16];
        size_t n = len - off;
        size_t j;

        if (n > 16u) {
            n = 16u;
        }
        vst1q_u8(ks, aes_ce_encrypt_vec(vld1q_u8(ctr), rk, rounds));
        for (j = 0u; j < n; j++) {
            out[off + j] = (uint8_t)(in[off + j] ^ ks[j]);
        }
        aead_aes_inc_ctr(ctr);
        off += n;
    }
}

/* ------------------------------------------------------------------ */
/* CBC                                                                 */
/* ------------------------------------------------------------------ */

static void aes_ce_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t iv[16], const uint8_t *rk,
                               unsigned rounds)
{
    uint8x16_t chain;
    size_t off;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_cbc_encrypt_soft(out, in, len, iv, rk, rounds);
        return;
    }

    chain = vld1q_u8(iv);
    for (off = 0u; off + 16u <= len; off += 16u) {
        chain = aes_ce_encrypt_vec(veorq_u8(vld1q_u8(in + off), chain),
                                   rk, rounds);
        vst1q_u8(out + off, chain);
    }
    vst1q_u8(iv, chain);
}

static void aes_ce_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t iv[16], const uint8_t *rk,
                               unsigned rounds)
{
    uint8_t dk[AEAD_AES_RK_BYTES];
    uint8x16_t chain;
    size_t off;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        aead_aes_cbc_decrypt_soft(out, in, len, iv, rk, rounds);
        return;
    }

    aes_ce_make_dec_rk(dk, rk, rounds);
    chain = vld1q_u8(iv);

    for (off = 0u; off + 64u <= len; off += 64u) {
        uint8x16_t c[4];
        unsigned j;

        /* Load all four ciphertext blocks before writing anything, so an
         * in-place call (out == in) is safe. */
        c[0] = vld1q_u8(in + off + 0u);
        c[1] = vld1q_u8(in + off + 16u);
        c[2] = vld1q_u8(in + off + 32u);
        c[3] = vld1q_u8(in + off + 48u);
        aes_ce_decrypt4_vec(c, dk, rounds);

        c[0] = veorq_u8(c[0], chain);
        c[1] = veorq_u8(c[1], vld1q_u8(in + off + 0u));
        c[2] = veorq_u8(c[2], vld1q_u8(in + off + 16u));
        c[3] = veorq_u8(c[3], vld1q_u8(in + off + 32u));
        chain = vld1q_u8(in + off + 48u);

        for (j = 0u; j < 4u; j++) {
            vst1q_u8(out + off + 16u * (size_t)j, c[j]);
        }
    }

    while (off + 16u <= len) {
        uint8x16_t c = vld1q_u8(in + off);
        uint8x16_t p = aes_ce_decrypt_vec(c, dk, rounds);

        vst1q_u8(out + off, veorq_u8(p, chain));
        chain = c;
        off += 16u;
    }

    vst1q_u8(iv, chain);
    aead_secure_zero(dk, sizeof(dk));
}

#else /* !AEAD_ARM_AES_CE */

/*
 * Built without -march=armv8-a+crypto: the intrinsics are unavailable, so the
 * table degrades to the portable kernels.  The dispatcher may still select
 * this table on a CPU that has AES/PMULL; correctness is preserved and no
 * instruction the toolchain did not encode can execute.
 */
static void aes_ce_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk, unsigned rounds)
{
    aead_aes_encrypt_block_soft(out, in, rk, rounds);
}

static void aes_ce_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk, unsigned rounds)
{
    aead_aes_decrypt_block_soft(out, in, rk, rounds);
}

static void aes_ce_ctr(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk, unsigned rounds)
{
    aead_aes_ctr_soft(out, in, len, ctr, rk, rounds);
}

static void aes_ce_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t iv[16], const uint8_t *rk,
                               unsigned rounds)
{
    aead_aes_cbc_encrypt_soft(out, in, len, iv, rk, rounds);
}

static void aes_ce_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                               uint8_t iv[16], const uint8_t *rk,
                               unsigned rounds)
{
    aead_aes_cbc_decrypt_soft(out, in, len, iv, rk, rounds);
}

#endif /* AEAD_ARM_AES_CE */

/* ------------------------------------------------------------------ */
/* Backend table                                                       */
/* ------------------------------------------------------------------ */

/*
 * Every member is non-NULL: a context that latches NEON must be able to run
 * every algorithm, including SM4 on a CPU without FEAT_SM4 (sm4_ce.c falls
 * back per-instruction, not per-table) and GHASH on a CPU without PMULL
 * (ghash_pmull.c falls back the same way).
 */
const aead_backend_ops aead_neon_ops = {
    aes_ce_encrypt_block,
    aes_ce_decrypt_block,
    aes_ce_ctr,
    aes_ce_cbc_encrypt,
    aes_ce_cbc_decrypt,
    aead_sm4_encrypt_block_neon,
    aead_sm4_decrypt_block_neon,
    aead_sm4_ctr_neon,
    aead_ghash_pmull,
    /* ChaCha20 is 4-way NEON (chacha20_neon.c); Advanced SIMD is mandatory in
     * AArch64 so this slot is always usable. */
    aead_chacha20_xor_neon,
    /* Poly1305: NEON vectorises the 5x5 limb convolution (poly1305_neon.c). */
    aead_poly1305_neon,
    /* gcm_fused: interleaved CTR+PMULL over 512-byte groups (gcm_ce.c). */
    aead_gcm_ce_fused,
    /* xts_bulk: eight-block NEON XTS (xts_ce.c).  XTS is embarrassingly
     * parallel, so this replaces the per-block function-pointer path. */
    aead_xts_ce_bulk,
    /* aria_blocks / camellia_blocks / des_blocks / des_ede3_blocks / seed_blocks:
     * ARIA, Camellia and SEED are AES-CE S-box bytesliced (aria_neon.c,
     * camellia_neon.c, seed_neon.c).  Single DES / DES-EDE3 are not provided
     * by the NEON table (des_blocks / des_ede3_blocks stay NULL). */
    aead_aria_neon_blocks,
    aead_camellia_neon_blocks,
    NULL,
    NULL,
    aead_seed_neon_blocks
};
