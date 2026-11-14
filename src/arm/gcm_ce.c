/*
 * gcm_ce.c -- fused AES-GCM bulk transform for AArch64 (FEAT_AES + FEAT_PMULL).
 *
 * Why this exists: without a fused kernel the GCM layer runs AES-CTR over the
 * whole buffer and then GHASH over the whole buffer as two separate passes.
 * That leaves the AES and the CLMUL pipelines each idle half the time, because
 * they are independent units.  This kernel interleaves them: the GHASH of the
 * ciphertext produced by sub-group k-1 is computed while sub-group k's AES
 * rounds are in flight, so the PMULL work fills the AES latency instead of
 * following it.
 *
 * A group is 512 bytes = 32 blocks, processed as four sub-groups of eight
 * blocks.  Eight blocks is two AES chains of four, which is deep enough to keep
 * AESE/AESMC busy, and it matches the 512-byte granularity the x86 VAES kernel
 * uses.
 *
 * GHASH consumes the CIPHERTEXT, so on decrypt the fold must happen before the
 * plaintext overwrites the buffer; `in == out` is handled by reading the
 * ciphertext into registers before storing.
 *
 * Contract (mirrors aead_gcm_fused_fn): `len` is a multiple of 512, `ctr` is
 * the counter block for the first block and is advanced in place, `acc` is the
 * running GHASH state in plain byte order and is updated in place, `h` is the
 * hash subkey, `decrypt` selects E or D for the data transform.  The caller has
 * already proved the low-32-bit counter cannot wrap inside the call.
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "aead_arm_internal.h"
#include "aead_arm_ghash_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__ARM_FEATURE_CRYPTO) && (__ARM_FEATURE_CRYPTO != 0)
#  define AEAD_ARM_GCM_CE 1
#else
#  define AEAD_ARM_GCM_CE 0
#endif

#if AEAD_ARM_GCM_CE

#define GCM_CE_SUB     8u                     /* blocks per sub-group */
#define GCM_CE_SUBBYTES (GCM_CE_SUB * 16u)    /* 128 */
#define GCM_CE_GROUP   (4u * GCM_CE_SUBBYTES) /* 512 */
#define GCM_CE_SUBS    4u                     /* sub-groups per group */

/* AES encryption of four blocks with the standard round-key schedule.  The
 * chain matches aes_ce.c exactly: AESMC(AESE(..)) for rounds 0..rounds-2,
 * then AESE(.., rk[rounds-1]), then XOR rk[rounds]. */
static void gcm_ce_encrypt4(uint8x16_t s[4], const uint8_t *rk, unsigned rounds)
{
    uint8x16_t s0 = s[0], s1 = s[1], s2 = s[2], s3 = s[3];
    unsigned r;

    for (r = 0u; r + 1u < rounds; r++) {
        uint8x16_t k = vld1q_u8(rk + 16u * (size_t)r);

        s0 = vaesmcq_u8(vaeseq_u8(s0, k));
        s1 = vaesmcq_u8(vaeseq_u8(s1, k));
        s2 = vaesmcq_u8(vaeseq_u8(s2, k));
        s3 = vaesmcq_u8(vaeseq_u8(s3, k));
    }
    {
        uint8x16_t k = vld1q_u8(rk + 16u * (size_t)(rounds - 1u));

        s0 = vaeseq_u8(s0, k);
        s1 = vaeseq_u8(s1, k);
        s2 = vaeseq_u8(s2, k);
        s3 = vaeseq_u8(s3, k);
    }
    {
        uint8x16_t k = vld1q_u8(rk + 16u * (size_t)rounds);

        s0 = veorq_u8(s0, k);
        s1 = veorq_u8(s1, k);
        s2 = veorq_u8(s2, k);
        s3 = veorq_u8(s3, k);
    }
    s[0] = s0; s[1] = s1; s[2] = s2; s[3] = s3;
}

/*
 * Fold eight already-byte-reversed ciphertext blocks into X.
 *
 * Four blocks are aggregated per reduction with the precomputed powers
 * [H^4, H^3, H^2, H] exactly as ghash_pmull.c does, so the two kernels cannot
 * disagree on the algebra.
 */
static uint8x16_t gcm_ce_fold8(uint8x16_t X, const uint8x16_t b[GCM_CE_SUB],
                               uint8x16_t Hs, uint8x16_t p2, uint8x16_t p3,
                               uint8x16_t p4)
{
    X = veorq_u8(X, b[0]);
    X = veorq_u8(aead_arm_gmul_hs(X, p4), aead_arm_gmul_hs(b[1], p3));
    X = veorq_u8(X, aead_arm_gmul_hs(b[2], p2));
    X = veorq_u8(X, aead_arm_gmul_hs(b[3], Hs));

    X = veorq_u8(X, b[4]);
    X = veorq_u8(aead_arm_gmul_hs(X, p4), aead_arm_gmul_hs(b[5], p3));
    X = veorq_u8(X, aead_arm_gmul_hs(b[6], p2));
    X = veorq_u8(X, aead_arm_gmul_hs(b[7], Hs));
    return X;
}

void aead_gcm_ce_fused(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk, unsigned rounds,
                       int decrypt, uint8_t acc[16], const uint8_t *h)
{
    uint8x16_t Hs, p2, p3, p4, X;
    size_t off = 0u;

    if (rounds != 10u && rounds != 12u && rounds != 14u) {
        return;     /* not an AES shape this kernel knows */
    }

    if (!aead_cpu_has(AEAD_CPU_NEON | AEAD_CPU_ARM_PMULL)) {
        /* Cannot happen through the dispatcher (NEON requires PMULL), but a
         * direct call must not execute an instruction the CPU lacks. */
        if (decrypt) {
            aead_ghash_soft(acc, h, in, len);
            aead_aes_ctr_soft(out, in, len, ctr, rk, rounds);
        } else {
            aead_aes_ctr_soft(out, in, len, ctr, rk, rounds);
            aead_ghash_soft(acc, h, out, len);
        }
        return;
    }

    {
        uint8x16_t Hr = aead_arm_bswap128(vld1q_u8(h));

        Hs = vreinterpretq_u8_u64(
            aead_arm_hshift_x(vreinterpretq_u64_u8(Hr)));
        p2 = aead_arm_gmul_hs(Hs, Hs);
        p3 = aead_arm_gmul_hs(p2, Hs);
        p4 = aead_arm_gmul_hs(p3, Hs);
        X = aead_arm_bswap128(vld1q_u8(acc));
    }

    while (off + GCM_CE_GROUP <= len) {
        uint8x16_t prev[GCM_CE_SUB];
        int have_prev = 0;
        unsigned sub;

        /*
         * Sub-group k's GHASH is folded while sub-group k+1's AES rounds run.
         * That means the LAST sub-group of the group is still pending when the
         * loop exits, so it is folded once after the loop -- and only once.
         * Folding it inside the loop as well would double-count it and skip
         * the first sub-group, which is exactly the off-by-one this kernel had
         * on its first attempt.
         */
        for (sub = 0u; sub < GCM_CE_SUBS; sub++) {
            uint8_t cbuf[GCM_CE_SUBBYTES];
            uint8x16_t ks[GCM_CE_SUB];
            uint8x16_t cur[GCM_CE_SUB];
            const uint8_t *src = in + off + sub * GCM_CE_SUBBYTES;
            uint8_t *dst = out + off + sub * GCM_CE_SUBBYTES;
            unsigned i;

            for (i = 0u; i < GCM_CE_SUB; i++) {
                memcpy(cbuf + 16u * (size_t)i, ctr, 16u);
                aead_aes_inc_ctr(ctr);
            }
            for (i = 0u; i < GCM_CE_SUB; i += 4u) {
                uint8x16_t s[4];

                s[0] = vld1q_u8(cbuf + 16u * (size_t)(i + 0u));
                s[1] = vld1q_u8(cbuf + 16u * (size_t)(i + 1u));
                s[2] = vld1q_u8(cbuf + 16u * (size_t)(i + 2u));
                s[3] = vld1q_u8(cbuf + 16u * (size_t)(i + 3u));
                gcm_ce_encrypt4(s, rk, rounds);
                ks[i + 0u] = s[0];
                ks[i + 1u] = s[1];
                ks[i + 2u] = s[2];
                ks[i + 3u] = s[3];
            }

            /*
             * Fold the PREVIOUS sub-group while this one's AES output is still
             * in registers.  The two are independent, so the CLMULs fill the
             * AES latency instead of following it.
             */
            if (have_prev) {
                X = gcm_ce_fold8(X, prev, Hs, p2, p3, p4);
            }

            for (i = 0u; i < GCM_CE_SUB; i++) {
                uint8x16_t c = vld1q_u8(src + 16u * (size_t)i);

                /*
                 * Capture the ciphertext BEFORE storing: `in == out` is legal,
                 * so after the store `src` holds the plaintext and reading it
                 * again would fold the wrong bytes.
                 *
                 * GHASH authenticates the CIPHERTEXT: on encrypt that is `cur`
                 * (what we produced), on decrypt it is `c` (what we read).
                 * Folding `cur` unconditionally is the bug that makes seal
                 * correct and open fail with AUTH_FAILED, because on decrypt
                 * cur is the plaintext.
                 */
                cur[i] = veorq_u8(c, ks[i]);
                prev[i] = aead_arm_bswap128(decrypt ? c : cur[i]);
                vst1q_u8(dst + 16u * (size_t)i, cur[i]);
            }
            have_prev = 1;
            aead_secure_zero(cbuf, sizeof(cbuf));
        }
        X = gcm_ce_fold8(X, prev, Hs, p2, p3, p4);

        off += GCM_CE_GROUP;
    }

    vst1q_u8(acc, aead_arm_bswap128(X));
    aead_secure_zero(&Hs, sizeof(Hs));
}

#else /* no crypto extension in this translation unit */

void aead_gcm_ce_fused(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk, unsigned rounds,
                       int decrypt, uint8_t acc[16], const uint8_t *h)
{
    (void)out; (void)in; (void)len; (void)ctr;
    (void)rk; (void)rounds; (void)decrypt; (void)acc; (void)h;
}

#endif /* __ARM_FEATURE_CRYPTO */
