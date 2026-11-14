/*
 * sha1_ce.c -- SHA-1 (FIPS 180-4) compression using the ARMv8 Crypto
 * Extensions (FEAT_SHA1).
 *
 * Instruction semantics, verified against a scalar reference (see
 * .opencode/tmp/sha1probe.c):
 *
 *   vsha1cq_u32(abcd, e, wk)   4 rounds with Ch
 *   vsha1pq_u32(abcd, e, wk)   4 rounds with Parity
 *   vsha1mq_u32(abcd, e, wk)   4 rounds with Maj
 *   vsha1h_u32(e)              returns rol(e, 30)
 *   vsha1su0q_u32(v, w, x)     schedule: v ^= w ^ x
 *   vsha1su1q_u32(v, w)        schedule: v = rol1(v ^ w)
 *
 * The state packing is { A, B, C, D } in one 128-bit register with E in a
 * separate word -- the same shape as x86 SHA-NI, but the round update is
 * different: the instruction returns the new { A, B, C, D } and the caller must
 * supply the new E itself, which is rol(old E, 30) computed by vsha1h_u32().
 * Every group of four rounds therefore reads E via vsha1h_u32() and writes it
 * back with vsha1h_u32() after adding the message words.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_arm_internal.h"
#include "aead_arm_digest_internal.h"

/*
 * Shared with AArch32: the ARMv7-A crypto extension provides
 * vsha1cq_u32/vsha1pq_u32/vsha1mq_u32/vsha1h_u32/vsha1su0q_u32/vsha1su1q_u32
 * with the SAME signatures (the E word is a scalar uint32_t on both ABIs).
 * On ARM32 it is enabled by -mfpu=crypto-neon-fp-armv8; the runtime HWCAP2
 * SHA1 bit gates the call.
 */
#if (defined(__aarch64__) || defined(__arm__)) && defined(__ARM_FEATURE_SHA2)

#include <arm_neon.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Round constants                                                     */
/* ------------------------------------------------------------------ */

AEAD_ALIGN(16) static const uint32_t aead_ce_sha1_k[4] = {
    0x5a827999u, 0x6ed9eba1u, 0x8f1bbcdcu, 0xca62c1d6u
};

/* One group of four rounds.  `abcd` is { A, B, C, D }, `e` is the E word, `wk`
 * is { W+K, ... } for the four rounds.
 *
 * After four rounds E is rol(old A, 30).  The chain e<-d<-c<-rol(b,30) shifts
 * four positions, so the value that lands in E is the B of the first round --
 * but the instruction's returned lane 3 is that same rotated value, and the
 * simplest correct source is lane 0 of the PRE-call abcd (the old A) through
 * vsha1h_u32(), which is exactly rol(x, 30). */
#define AEAD_CE_SHA1_4ROUNDS(abcd, e, wk, fn)                                \
    do {                                                                     \
        uint32_t _e_next = vsha1h_u32(vgetq_lane_u32((abcd), 0));              \
        (abcd) = fn((abcd), (e), (wk));                                       \
        (e) = _e_next;                                                        \
    } while (0)

static void aead_ce_sha1_block(uint32_t state[5], const uint8_t *blk)
{
    uint32_t w[80];
    uint32x4_t m0, m1, m2, m3;
    uint32x4_t abcd, abcd_save;
    uint32_t e, e_save;
    uint32_t wk[4];
    unsigned i;

    /* Big-endian load of the sixteen message words. */
    m0 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(blk +  0u)));
    m1 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(blk + 16u)));
    m2 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(blk + 32u)));
    m3 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(blk + 48u)));

    vst1q_u32(w +  0u, m0);
    vst1q_u32(w +  4u, m1);
    vst1q_u32(w +  8u, m2);
    vst1q_u32(w + 12u, m3);

    /* W[i] = rol1(W[i-3] ^ W[i-8] ^ W[i-14] ^ W[i-16]) */
    for (i = 16u; i < 80u; i++) {
        w[i] = w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16];
        w[i] = (w[i] << 1) | (w[i] >> 31);
    }

    abcd = vld1q_u32(state + 0u);
    abcd_save = abcd;
    e = state[4];
    e_save = e;

    for (i = 0u; i < 20u; i += 4u) {
        wk[0] = w[i+0] + aead_ce_sha1_k[0];
        wk[1] = w[i+1] + aead_ce_sha1_k[0];
        wk[2] = w[i+2] + aead_ce_sha1_k[0];
        wk[3] = w[i+3] + aead_ce_sha1_k[0];
        AEAD_CE_SHA1_4ROUNDS(abcd, e, vld1q_u32(wk), vsha1cq_u32);
    }
    for (i = 20u; i < 40u; i += 4u) {
        wk[0] = w[i+0] + aead_ce_sha1_k[1];
        wk[1] = w[i+1] + aead_ce_sha1_k[1];
        wk[2] = w[i+2] + aead_ce_sha1_k[1];
        wk[3] = w[i+3] + aead_ce_sha1_k[1];
        AEAD_CE_SHA1_4ROUNDS(abcd, e, vld1q_u32(wk), vsha1pq_u32);
    }
    for (i = 40u; i < 60u; i += 4u) {
        wk[0] = w[i+0] + aead_ce_sha1_k[2];
        wk[1] = w[i+1] + aead_ce_sha1_k[2];
        wk[2] = w[i+2] + aead_ce_sha1_k[2];
        wk[3] = w[i+3] + aead_ce_sha1_k[2];
        AEAD_CE_SHA1_4ROUNDS(abcd, e, vld1q_u32(wk), vsha1mq_u32);
    }
    for (i = 60u; i < 80u; i += 4u) {
        wk[0] = w[i+0] + aead_ce_sha1_k[3];
        wk[1] = w[i+1] + aead_ce_sha1_k[3];
        wk[2] = w[i+2] + aead_ce_sha1_k[3];
        wk[3] = w[i+3] + aead_ce_sha1_k[3];
        AEAD_CE_SHA1_4ROUNDS(abcd, e, vld1q_u32(wk), vsha1pq_u32);
    }

    abcd = vaddq_u32(abcd, abcd_save);
    e += e_save;

    vst1q_u32(state + 0u, abcd);
    state[4] = e;
    aead_secure_zero(w, sizeof(w));
}

void aead_sha1_ce_compress(uint32_t state[5], const uint8_t block[64])
{
    aead_ce_sha1_block(state, block);
}

void aead_sha1_ce_blocks(uint32_t state[5], const uint8_t *data, size_t blocks)
{
    size_t b;

    for (b = 0u; b < blocks; b++) {
        aead_ce_sha1_block(state, data + 64u * b);
    }
}

#else /* no crypto extension in this translation unit */

void aead_sha1_ce_compress(uint32_t state[5], const uint8_t block[64])
{
    (void)state;
    (void)block;
}

void aead_sha1_ce_blocks(uint32_t state[5], const uint8_t *data, size_t blocks)
{
    (void)state;
    (void)data;
    (void)blocks;
}

#endif /* (__aarch64__ || __arm__) && __ARM_FEATURE_SHA2 */
