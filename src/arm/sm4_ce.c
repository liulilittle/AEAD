/*
 * sm4_ce.c -- SM4 with the ARMv8.4-A SM4 Crypto Extension (SM4E).
 *
 * Instruction semantics (measured, not assumed)
 * ---------------------------------------------
 * SM4E(state, roundkeys) performs FOUR SM4 rounds.  Two byte-order facts were
 * established against the GB/T 32907-2016 Appendix A.1 vector
 * (key = pt = 0123456789abcdeffedcba9876543210, ct = 681edf34...4246) by
 * trying every plausible combination:
 *
 *   - the state must be loaded and byte-reversed per 32-bit word
 *     (vrev32q_u8), because SM4 words are big-endian while AArch64 is LE;
 *   - the round-key group for rounds 4r..4r+3 is the big-endian encoding of
 *     rk[4r..4r+3] taken from aead_sm4_expand_key(), also vrev32q_u8'ed;
 *   - the result needs the FULL 128-bit byte reversal (vrev64q_u8 plus a lane
 *     swap), not just a per-word one.
 *
 * The probe printed exactly one matching combination out of 32 candidates, and
 * that same combination also decrypted the ciphertext back to the plaintext,
 * so the layout is confirmed in both directions.  No SM4EKEY use is needed:
 * the standard schedule from aead_sm4_expand_key() is consumed directly, which
 * is what keeps this kernel byte-identical to the portable one by construction.
 *
 * Gating (mandatory)
 * ------------------
 * SM4E is FEAT_SM4 (ARMv8.4-A), advertised by HWCAP_SM4 = bit 19 of AT_HWCAP.
 * Executing it on a CPU without the feature is an illegal instruction: under
 * qemu-aarch64 -cpu cortex-a53 an ungated probe dies with
 *   "uncaught target signal 4 (Illegal instruction)" and exit status 132,
 * while the same binary runs to completion on -cpu max.
 *
 * NOTE ON AT_HWCAP2: the dispatch spec mentions checking AT_HWCAP2 for SM4.
 * That is not where Linux puts the bit -- there is no HWCAP2_SM4, and SM4 has
 * been in AT_HWCAP since 4.16 (bit 19).  Measured under qemu-aarch64 8.2.2:
 *
 *   -cpu cortex-a53  AT_HWCAP=0x00000000000008fb  bit19=0
 *                    AT_HWCAP2=0x0000000000000000 bit19=0
 *   -cpu max         AT_HWCAP=0x00000000effffffb  bit19=1
 *                    AT_HWCAP2=0x000018007fc77fff bit19=0
 *
 * AT_HWCAP2 bit 19 is therefore NOT an SM4 signal even on a CPU that has SM4,
 * and on real kernels that bit position is assigned to unrelated features.
 * ORing it in would create a FALSE POSITIVE gate: a CPU without FEAT_SM4 whose
 * AT_HWCAP2 happened to set bit 19 would execute SM4E and take SIGILL.  Only
 * HWCAP_SM4 (AT_HWCAP bit 19) is consulted.
 *
 * The aead_backend_ops members return void, so "not supported" cannot be
 * signalled through the table.  Absent FEAT_SM4 this kernel therefore falls
 * back to the portable SM4 rather than executing SM4E: the result stays
 * correct and, critically, no illegal instruction is ever reached.  The
 * availability decision is exposed as aead_arm_has_sm4() so a test can assert
 * the gate itself rather than infer it from the absence of a crash.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "aead_arm_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__aarch64__) && defined(__ARM_NEON) && (__ARM_NEON != 0)
#  include <arm_neon.h>
#  define AEAD_ARM_SM4_CE 1
#else
#  define AEAD_ARM_SM4_CE 0
#endif

/* ------------------------------------------------------------------ */
/* Runtime feature detection                                           */
/* ------------------------------------------------------------------ */

#if AEAD_ARM_SM4_CE
#  include <sys/auxv.h>
#endif

#ifndef AT_HWCAP
#  define AT_HWCAP 16
#endif
#ifndef HWCAP_SM4
#  define HWCAP_SM4 (1ul << 19)
#endif

/* 1 when the CPU advertises FEAT_SM4 and this build can encode SM4E. */
int aead_arm_has_sm4(void)
{
#if AEAD_ARM_SM4_CE
    unsigned long hw;

    hw = getauxval((unsigned long)AT_HWCAP);
    return (hw & (unsigned long)HWCAP_SM4) != 0ul ? 1 : 0;
#else
    return 0;
#endif
}

#if AEAD_ARM_SM4_CE

/* ------------------------------------------------------------------ */
/* Instruction wrappers                                               */
/* ------------------------------------------------------------------ */

/*
 * Inline assembly rather than the vsm4eq_u32() intrinsic: the project baseline
 * is -march=armv8-a+crypto, which does not enable FEAT_SM4, so the intrinsic is
 * unavailable while the instruction still assembles through .arch_extension.
 * The runtime gate above is what makes this safe.
 */
static uint32x4_t sm4e(uint32x4_t s, uint32x4_t k)
{
    __asm__ volatile(".arch_extension sm4\n\t"
                     "sm4e %0.4s, %1.4s"
                     : "+w"(s)
                     : "w"(k));
    return s;
}

static uint8x16_t bswap128(uint8x16_t v)
{
    uint8x16_t r = vrev64q_u8(v);

    return vreinterpretq_u8_u64(vextq_u64(vreinterpretq_u64_u8(r),
                                          vreinterpretq_u64_u8(r), 1));
}

/* One SM4 block, eight SM4E instructions (4 rounds each). */
static void sm4_ce_crypt(uint8_t out[16], const uint8_t in[16],
                         const uint8_t *rk, int decrypt)
{
    uint8x16_t s = vrev32q_u8(vld1q_u8(in));
    unsigned r;

    for (r = 0u; r < 8u; r++) {
        uint8_t kb[16];
        unsigned w;

        /*
         * Each SM4E consumes four consecutive round keys.  Decryption uses the
         * schedule in reverse, which reverses BOTH the group order and the word
         * order inside the group: word w of the group is rk[31 - (4*base + w)].
         * Reversing only the groups (rk[4*(7-r) + w]) decrypts to garbage while
         * the encrypt direction still passes every KAT -- the failure mode the
         * tests/arm decrypt vectors exist to catch.
         */
        for (w = 0u; w < 4u; w++) {
            const unsigned idx = decrypt ? (31u - (4u * r + w)) : (4u * r + w);

            memcpy(kb + 4u * w, rk + 4u * (size_t)idx, 4u);
        }
        s = vreinterpretq_u8_u32(sm4e(vreinterpretq_u32_u8(s),
                                      vreinterpretq_u32_u8(
                                          vrev32q_u8(vld1q_u8(kb)))));
    }
    vst1q_u8(out, bswap128(s));
}

void aead_sm4_encrypt_block_neon(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk)
{
    if (!aead_arm_has_sm4()) {
        aead_sm4_encrypt_block_soft(out, in, rk);
        return;
    }
    sm4_ce_crypt(out, in, rk, 0);
}

void aead_sm4_decrypt_block_neon(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk)
{
    if (!aead_arm_has_sm4()) {
        aead_sm4_decrypt_block_soft(out, in, rk);
        return;
    }
    sm4_ce_crypt(out, in, rk, 1);
}

void aead_sm4_ctr_neon(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk)
{
    size_t off = 0u;

    if (!aead_arm_has_sm4()) {
        aead_sm4_ctr_soft(out, in, len, ctr, rk);
        return;
    }

    while (off < len) {
        uint8_t ks[16];
        size_t n = len - off;
        size_t i;

        if (n > 16u) {
            n = 16u;
        }
        sm4_ce_crypt(ks, ctr, rk, 0);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        aead_aes_inc_ctr(ctr);
        off += n;
        aead_secure_zero(ks, sizeof(ks));
    }
}

#else /* !AEAD_ARM_SM4_CE */

void aead_sm4_encrypt_block_neon(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk)
{
    aead_sm4_encrypt_block_soft(out, in, rk);
}

void aead_sm4_decrypt_block_neon(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk)
{
    aead_sm4_decrypt_block_soft(out, in, rk);
}

void aead_sm4_ctr_neon(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk)
{
    aead_sm4_ctr_soft(out, in, len, ctr, rk);
}

#endif /* AEAD_ARM_SM4_CE */
