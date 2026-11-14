/*
 * sha256_ce.c -- SHA-256 (FIPS 180-4) compression using the ARMv8 Crypto
 * Extensions.
 *
 * Instruction semantics (verified empirically against a scalar reference, see
 * the note on lane packing below):
 *
 *   vsha256hq_u32(ABCD, EFGH, WK)   new { A, B, C, D }
 *   vsha256h2q_u32(EFGH, ABCD, WK)  new { E, F, G, H }, and it MUST see the
 *                                   ABCD from BEFORE the h call
 *
 * ONE PAIR OF THESE COMPLETES FOUR ROUNDS, not two: WK carries W+K for rounds
 * 4g..4g+3 and the h instruction consumes lanes 0..1 while h2 consumes lanes
 * 2..3.  Treating the pair as two rounds is the mistake that makes a kernel
 * produce a self-consistent but wrong digest.
 *
 * Lane packing is { A, B, C, D } / { E, F, G, H }.  This is NOT the x86 SHA-NI
 * packing ({ A, B, E, F } / { C, D, G, H }); copying the x86 load order here
 * yields a wrong digest.
 *
 * The SHA-2 extension is optional (HWCAP_SHA2).  The dispatcher selects this
 * kernel only when the CPU advertises it; the code itself is compiled with
 * -march=armv8-a+crypto and assumes the instructions exist.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_arm_internal.h"
#include "aead_arm_digest_internal.h"

/*
 * The AArch32 (ARMv7-A + crypto extension) ABI exposes the same
 * vsha256hq_u32/vsha256h2q_u32/vsha256su0q_u32/vsha256su1q_u32 intrinsics with
 * the same operand meanings, so this kernel is shared.  The gate is therefore
 * "crypto extension present" rather than "__aarch64__": on ARM32 it is enabled
 * by -mfpu=crypto-neon-fp-armv8 and the runtime HWCAP2 SHA2 bit decides
 * whether aead_arm_has_sha2() ever lets the kernel be called.
 */
#if (defined(__aarch64__) || defined(__arm__)) && defined(__ARM_FEATURE_CRYPTO)

#include <arm_neon.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Round constants                                                     */
/* ------------------------------------------------------------------ */

AEAD_ALIGN(64) static const uint32_t aead_ce_sha256_k[64] = {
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
/* Compression                                                         */
/* ------------------------------------------------------------------ */

/* Four rounds.  The temporary is required: h2 must read the OLD ABCD. */
#define AEAD_CE_SHA256_4ROUNDS(abcd, efgh, wk)                               \
    do {                                                                     \
        uint32x4_t _next_abcd = vsha256hq_u32((abcd), (efgh), (wk));          \
        (efgh) = vsha256h2q_u32((efgh), (abcd), (wk));                        \
        (abcd) = _next_abcd;                                                  \
    } while (0)

static void aead_ce_sha256_block(uint32x4_t *abcd, uint32x4_t *efgh,
                                 const uint8_t *blk)
{
    uint32x4_t m0 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(blk + 0u)));
    uint32x4_t m1 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(blk + 16u)));
    uint32x4_t m2 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(blk + 32u)));
    uint32x4_t m3 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(blk + 48u)));
    const uint32x4_t abcd_save = *abcd;
    const uint32x4_t efgh_save = *efgh;
    unsigned g;

    /* 16 groups of four rounds.  Group g consumes W[4g..4g+3] + K[4g..4g+3]. */
    AEAD_CE_SHA256_4ROUNDS(*abcd, *efgh,
                           vaddq_u32(m0, vld1q_u32(aead_ce_sha256_k + 0u)));
    AEAD_CE_SHA256_4ROUNDS(*abcd, *efgh,
                           vaddq_u32(m1, vld1q_u32(aead_ce_sha256_k + 4u)));
    AEAD_CE_SHA256_4ROUNDS(*abcd, *efgh,
                           vaddq_u32(m2, vld1q_u32(aead_ce_sha256_k + 8u)));
    AEAD_CE_SHA256_4ROUNDS(*abcd, *efgh,
                           vaddq_u32(m3, vld1q_u32(aead_ce_sha256_k + 12u)));

    for (g = 4u; g < 16u; g++) {
        /*
         * The schedule: W[4g..4g+3] = su1(su0(m0, m1), m2, m3).
         *
         * There is NO outer addition.  SHA256SU0 already computes
         * W[i-16] + s0(W[i-15]) and SHA256SU1 adds s1(W[i-2]) + W[i-7] to its
         * first operand, so the composition yields the complete schedule word.
         * Writing `m0 = vaddq_u32(m0, vsha256su1q_u32(...))` double-counts
         * W[i-16] and produces a self-consistent but wrong digest -- verified
         * by enumerating every operand permutation against a scalar reference,
         * where only this form matched.
         */
        m0 = vsha256su1q_u32(vsha256su0q_u32(m0, m1), m2, m3);
        AEAD_CE_SHA256_4ROUNDS(*abcd, *efgh,
                               vaddq_u32(m0,
                                         vld1q_u32(aead_ce_sha256_k + 4u * g)));
        {
            uint32x4_t t = m0;
            m0 = m1;
            m1 = m2;
            m2 = m3;
            m3 = t;
        }
    }

    *abcd = vaddq_u32(*abcd, abcd_save);
    *efgh = vaddq_u32(*efgh, efgh_save);
}

/* ------------------------------------------------------------------ */
/* Public entry points                                                 */
/* ------------------------------------------------------------------ */

void aead_sha256_ce_compress(uint32_t state[8], const uint8_t block[64])
{
    uint32x4_t abcd = vld1q_u32(state + 0u);
    uint32x4_t efgh = vld1q_u32(state + 4u);

    aead_ce_sha256_block(&abcd, &efgh, block);

    vst1q_u32(state + 0u, abcd);
    vst1q_u32(state + 4u, efgh);
}

void aead_sha256_ce_blocks(uint32_t state[8], const uint8_t *data,
                           size_t blocks)
{
    uint32x4_t abcd = vld1q_u32(state + 0u);
    uint32x4_t efgh = vld1q_u32(state + 4u);
    size_t b;

    for (b = 0u; b < blocks; b++) {
        aead_ce_sha256_block(&abcd, &efgh, data + 64u * b);
    }

    vst1q_u32(state + 0u, abcd);
    vst1q_u32(state + 4u, efgh);
}

#endif /* (__aarch64__ || __arm__) && __ARM_FEATURE_CRYPTO */
