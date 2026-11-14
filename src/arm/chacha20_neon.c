/*
 * chacha20_neon.c -- 4-way ChaCha20 keystream XOR for AArch64 Advanced SIMD.
 *
 * LAYOUT
 * ------
 * Word-parallel, four blocks per iteration: w[j] is one uint32x4_t holding word
 * j of four consecutive blocks (lane = block index).  A quarter-round is then
 * pure add/xor/rotate with no shuffles, and AArch64 has 32 v registers, so all
 * 16 working words, the 16-word initial state and the transpose temporaries fit
 * without spilling.  Cycles/byte scales as 96 vector ops per double-round over
 * four blocks, i.e. 0.375 ops/byte for the permutation itself.
 *
 * AArch64 has no 32-bit rotate instruction in the vector unit, so each
 * rotation is (x << n) | (x >> (32-n)), which the compiler turns into
 * SHL/ORR/SRI or USRA pairs; that is the cheapest available form.
 *
 * The transpose is the same two-stage form as the AVX-512 kernel: an in-lane
 * 4x4 dword transpose per word quad, then a 4x4 transpose of the four 32-bit
 * lanes of each block across the four quads.  AArch64's TRN1/TRN2 and ZIP1/ZIP2
 * express those directly, so 32 ops per 256 bytes (0.125 ops/byte).
 *
 * TAIL
 * ----
 * Fewer than four blocks go to the portable kernel, so the vector loop stays
 * branch-free.
 *
 * GATING
 * ------
 * Advanced SIMD is mandatory in AArch64 (HWCAP_ASIMD), so there is no extra
 * runtime check: the file is only compiled for AArch64 and every instruction
 * used here is baseline AArch64.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_arm_internal.h"
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

/*
 * Shared with AArch32: the 4-way kernel uses only Advanced SIMD arithmetic,
 * loads/stores and the transpose above, all of which ARMv7 NEON provides.  The
 * AArch64-only zip/trn spellings are isolated in AEAD_CC20_TR4.  On ARM32 the
 * toolchain file selects -mfpu=neon, so the kernel is baseline-clean there.
 */
#if (defined(__aarch64__) || defined(__arm__)) && defined(__ARM_NEON)

#include <arm_neon.h>

#define AEAD_CC20_ROL32X4(a, n)                                               \
    vorrq_u32(vshlq_n_u32((a), (n)), vshrq_n_u32((a), 32 - (n)))

#define AEAD_CC20_QR(a, b, c, d)                                              \
    do {                                                                      \
        (a) = vaddq_u32((a), (b));                                            \
        (d) = veorq_u32((d), (a));                                            \
        (d) = AEAD_CC20_ROL32X4((d), 16);                                     \
        (c) = vaddq_u32((c), (d));                                            \
        (b) = veorq_u32((b), (c));                                            \
        (b) = AEAD_CC20_ROL32X4((b), 12);                                     \
        (a) = vaddq_u32((a), (b));                                            \
        (d) = veorq_u32((d), (a));                                            \
        (d) = AEAD_CC20_ROL32X4((d), 8);                                      \
        (c) = vaddq_u32((c), (d));                                            \
        (b) = veorq_u32((b), (c));                                            \
        (b) = AEAD_CC20_ROL32X4((b), 7);                                      \
    } while (0)

/*
 * 4x4 dword transpose of (a, b, c, d) -> (a, b, c, d): afterwards a holds
 * element 0 of all four inputs, b element 1, c element 2, d element 3.
 *
 * TRN1/TRN2 interleave 32-bit elements AND keep the two 64-bit halves
 * separate, so TRN1 gives elements {0,2} and TRN2 gives {1,3}.  The matching
 * 64-bit ZIP1/ZIP2 then joins the halves:
 *   a = zip1(trn1(a,b), trn1(c,d)) = [a0,b0,c0,d0]
 *   b = zip1(trn2(a,b), trn2(c,d)) = [a1,b1,c1,d1]
 *   c = zip2(trn1(a,b), trn1(c,d)) = [a2,b2,c2,d2]
 *   d = zip2(trn2(a,b), trn2(c,d)) = [a3,b3,c3,d3]
 * Pairing zip1 with trn1 twice (the "obvious" mapping) yields [a2,b2,c2,d2] in
 * the second register and mis-orders every block after the first.
 *
 * AArch32 spellings.  ARMv7 has no vtrn1q_u32/vtrn2q_u32 (the AArch64 pair
 * that returns one register each); it has vtrnq_u32 returning both halves in a
 * uint32x4x2_t.  It also has no vzip1q_u64/vzip2q_u64, but a 64-bit zip is just
 * "the low (or high) two dwords of each operand", which vcombine_u32 of
 * vget_low_u32 / vget_high_u32 expresses exactly.  Both substitutions are
 * measured against the AArch64 kernel output, not assumed.
 */
#if defined(__aarch64__)
#  define AEAD_CC20_TRN_PAIR(t0, t1, a, b)                                    \
    do {                                                                      \
        (t0) = vtrn1q_u32((a), (b));                                          \
        (t1) = vtrn2q_u32((a), (b));                                          \
    } while (0)
#  define AEAD_CC20_ZIP1(t0, t2)                                              \
    vreinterpretq_u32_u64(vzip1q_u64(vreinterpretq_u64_u32(t0),               \
                                     vreinterpretq_u64_u32(t2)))
#  define AEAD_CC20_ZIP2(t0, t2)                                              \
    vreinterpretq_u32_u64(vzip2q_u64(vreinterpretq_u64_u32(t0),               \
                                     vreinterpretq_u64_u32(t2)))
#else
#  define AEAD_CC20_TRN_PAIR(t0, t1, a, b)                                    \
    do {                                                                      \
        uint32x4x2_t _trn = vtrnq_u32((a), (b));                              \
        (t0) = _trn.val[0];                                                   \
        (t1) = _trn.val[1];                                                   \
    } while (0)
#  define AEAD_CC20_ZIP1(t0, t2)                                              \
    vcombine_u32(vget_low_u32(t0), vget_low_u32(t2))
#  define AEAD_CC20_ZIP2(t0, t2)                                              \
    vcombine_u32(vget_high_u32(t0), vget_high_u32(t2))
#endif

#define AEAD_CC20_TR4(a, b, c, d, t0, t1, t2, t3)                             \
    do {                                                                      \
        AEAD_CC20_TRN_PAIR(t0, t1, a, b);                                     \
        AEAD_CC20_TRN_PAIR(t2, t3, c, d);                                     \
        (a) = AEAD_CC20_ZIP1(t0, t2);                                         \
        (b) = AEAD_CC20_ZIP1(t1, t3);                                         \
        (c) = AEAD_CC20_ZIP2(t0, t2);                                         \
        (d) = AEAD_CC20_ZIP2(t1, t3);                                         \
    } while (0)

static void aead_chacha20_4way(uint8_t *out, const uint8_t *in,
                               const uint8_t key[32], const uint8_t nonce[12],
                               uint32_t counter)
{
    uint32x4_t init[16];
    uint32x4_t w[16];
    uint32x4_t t0;
    uint32x4_t t1;
    uint32x4_t t2;
    uint32x4_t t3;
    unsigned r;
    unsigned j;

    init[0] = vdupq_n_u32(0x61707865u);
    init[1] = vdupq_n_u32(0x3320646eu);
    init[2] = vdupq_n_u32(0x79622d32u);
    init[3] = vdupq_n_u32(0x6b206574u);
    for (j = 0u; j < 8u; j++) {
        init[4u + j] = vdupq_n_u32(aead_load_le32(key + 4u * j));
    }
    {
        uint32_t c[4];

        c[0] = counter + 0u;
        c[1] = counter + 1u;
        c[2] = counter + 2u;
        c[3] = counter + 3u;
        init[12] = vld1q_u32(c);
    }
    init[13] = vdupq_n_u32(aead_load_le32(nonce + 0u));
    init[14] = vdupq_n_u32(aead_load_le32(nonce + 4u));
    init[15] = vdupq_n_u32(aead_load_le32(nonce + 8u));
    for (j = 0u; j < 16u; j++) {
        w[j] = init[j];
    }

    for (r = 0u; r < 10u; r++) {
        AEAD_CC20_QR(w[0], w[4], w[8],  w[12]);
        AEAD_CC20_QR(w[1], w[5], w[9],  w[13]);
        AEAD_CC20_QR(w[2], w[6], w[10], w[14]);
        AEAD_CC20_QR(w[3], w[7], w[11], w[15]);
        AEAD_CC20_QR(w[0], w[5], w[10], w[15]);
        AEAD_CC20_QR(w[1], w[6], w[11], w[12]);
        AEAD_CC20_QR(w[2], w[7], w[8],  w[13]);
        AEAD_CC20_QR(w[3], w[4], w[9],  w[14]);
    }
    for (j = 0u; j < 16u; j++) {
        w[j] = vaddq_u32(w[j], init[j]);
    }

    /* In-lane dword transpose per word quad. */
    AEAD_CC20_TR4(w[0], w[1], w[2], w[3], t0, t1, t2, t3);
    AEAD_CC20_TR4(w[4], w[5], w[6], w[7], t0, t1, t2, t3);
    AEAD_CC20_TR4(w[8], w[9], w[10], w[11], t0, t1, t2, t3);
    AEAD_CC20_TR4(w[12], w[13], w[14], w[15], t0, t1, t2, t3);

    /* Block p (0..3) is (w[p], w[4+p], w[8+p], w[12+p]). */
    for (j = 0u; j < 4u; j++) {
        uint8_t *o = out + 64u * j;
        const uint8_t *p = in + 64u * j;

        vst1q_u32((uint32_t *)(void *)o,
                  veorq_u32(w[j], vld1q_u32((const uint32_t *)(const void *)p)));
        vst1q_u32((uint32_t *)(void *)(o + 16u),
                  veorq_u32(w[4u + j],
                            vld1q_u32((const uint32_t *)(const void *)(p + 16u))));
        vst1q_u32((uint32_t *)(void *)(o + 32u),
                  veorq_u32(w[8u + j],
                            vld1q_u32((const uint32_t *)(const void *)(p + 32u))));
        vst1q_u32((uint32_t *)(void *)(o + 48u),
                  veorq_u32(w[12u + j],
                            vld1q_u32((const uint32_t *)(const void *)(p + 48u))));
    }
}

void aead_chacha20_xor_neon(uint8_t *out, const uint8_t *in, size_t len,
                            const uint8_t key[32], const uint8_t nonce[12],
                            uint32_t counter)
{
    size_t off = 0u;

    while (len - off >= 256u) {
        aead_chacha20_4way(out + off, in + off, key, nonce, counter);
        counter += 4u;
        off += 256u;
    }
    if (off < len) {
        aead_chacha20_xor(out + off, in + off, len - off, key, nonce, counter);
    }
}

#else /* not ARM NEON */

void aead_chacha20_xor_neon(uint8_t *out, const uint8_t *in, size_t len,
                            const uint8_t key[32], const uint8_t nonce[12],
                            uint32_t counter)
{
    aead_chacha20_xor(out, in, len, key, nonce, counter);
}

#endif
