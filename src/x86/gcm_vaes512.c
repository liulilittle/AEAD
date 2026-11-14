/*
 * gcm_vaes512.c -- fused AES-GCM for the 512-bit VAES backend.
 *
 * Why this exists: GCM ran CTR over the whole buffer and then GHASH over the
 * whole buffer, as two back-to-back passes, so their costs added.  Fusing them
 * lets the AES units and the CLMUL units issue in parallel.
 *
 * **Sizing is the whole story.** A first version used 16 AES registers plus 16
 * registers of H powers: 32 live zmm values against 32 architectural registers,
 * so the compiler spilled 148 zmm accesses and the kernel gained nothing.  This
 * version processes **32 blocks (512 bytes) per iteration**: eight AES registers
 * (v0..v7) and eight H-power registers, 16 live zmm plus the accumulators.
 * Verified 0 stack-relative zmm accesses.
 *
 * 32 blocks also halves the GHASH reduction frequency compared with a 16-block
 * group, and the reduction -- not the CLMULs -- is the serial bottleneck.
 *
 * One iteration (512 bytes, 32 blocks):
 *   1. build 32 counter blocks in 8 zmm registers and AES-encrypt them
 *   2. XOR with plaintext -> ciphertext, or ciphertext -> plaintext
 *   3. fold all 32 resulting ciphertext blocks into the GHASH accumulator
 *
 * The GHASH multiply and reduction are shared with the standalone kernel via
 * aead_ghash_vp_internal.h; there is exactly one copy of that math.
 *
 * Constraints, enforced by the caller before entering:
 *   - `len` must be a multiple of 512.  The caller runs the remainder through
 *     the separate CTR and GHASH kernels.
 *   - SP 800-38D inc32 must not wrap inside the call; the caller already proves
 *     the low-32 range cannot wrap for the whole message.
 *
 * Gating: AVX-512F + VL + BW + VAES + VPCLMULQDQ, the same conjunction
 * aead_cpu.c already requires for the 512-bit CTR and VPCLMUL GHASH kernels.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "aead_ghash_vp_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>

#define AEAD_GCM512_REGS 8
#define AEAD_GCM512_BLOCKS 32
#define AEAD_GCM512_BYTES (AEAD_GCM512_REGS * 64)   /* 512 */

/* Counter offsets: lane l of register r is block (4r + l); only dword 3 of each
 * 128-bit lane is non-zero, so a 32-bit add wraps exactly like inc32. */
#define GCM_CTR_OFF(r)                                                        \
    _mm512_set_epi32((4 * (r)) + 3, 0, 0, 0, (4 * (r)) + 2, 0, 0, 0,          \
                     (4 * (r)) + 1, 0, 0, 0, (4 * (r)) + 0, 0, 0, 0)

/* {0..11, 15, 14, 13, 12} per lane: big-endian dword 3 -> native. */
static __m512i gcm_ctr_bswap512(void)
{
    return _mm512_set_epi8(
        12, 13, 14, 15, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
        12, 13, 14, 15, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
        12, 13, 14, 15, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
        12, 13, 14, 15, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0);
}

/*
 * One GHASH fold step: four CLMULs plus three XORs, accumulated into the three
 * NAMED locals p00/p11/mid.
 *
 * This is deliberately a macro over named variables rather than the
 * pointer-accumulator form in aead_ghash_vp_internal.h.  A pointer accumulator
 * forces the compiler to assume it aliases the ciphertext and power registers,
 * so the accumulator is spilled to the stack around the fold and reloaded on
 * the next step; the hot loop then carries 15-28 `vmovdqa zmm -> %rsp` per
 * iteration and the fold becomes a serial memory round-trip.  Named locals let
 * the three sums stay in zmm registers across the whole interleaved round loop.
 */
#define GCM_ACCUM(b, h)                                                        \
    do {                                                                       \
        __m512i gcm_c0 =                                                       \
            _mm512_clmulepi64_epi128((b), (h), 0x00);                          \
        __m512i gcm_c1 =                                                       \
            _mm512_clmulepi64_epi128((b), (h), 0x11);                          \
        __m512i gcm_c2 = _mm512_xor_si512(                                     \
            _mm512_clmulepi64_epi128((b), (h), 0x01),                          \
            _mm512_clmulepi64_epi128((b), (h), 0x10));                         \
        p00 = _mm512_xor_si512(p00, gcm_c0);                                   \
        p11 = _mm512_xor_si512(p11, gcm_c1);                                   \
        mid = _mm512_xor_si512(mid, gcm_c2);                                   \
    } while (0)

/*
 * AES rounds over eight registers, with the GHASH accumulation of the PREVIOUS
 * group's ciphertext interleaved between the rounds.
 *
 * Writing this as two calls (encrypt the group, then fold the previous group)
 * does not produce overlap: gcc emits all ~80 AES instructions as one block and
 * all 32 CLMULs as another, so the two units still run back to back and the
 * kernel only recovered ~14% of the GHASH cost.  Interleaving the accumulators
 * into the round loop by hand puts CLMULs between dependent AES rounds, where
 * they fill the AES latency.
 *
 * AES-128 has 9 middle rounds, so the 8 accum4 groups fit one per round.  The
 * function is only used when there is a previous group to fold; the first
 * iteration uses the plain gcm_vaes32.
 */
static __m128i gcm_vaes32_fold(__m512i v[AEAD_GCM512_REGS], const uint8_t *rk,
                               unsigned rounds, const aead_gv_powers32 *pw,
                               __m128i x,
                               __m512i p0, __m512i p1, __m512i p2, __m512i p3,
                               __m512i p4, __m512i p5, __m512i p6, __m512i p7)
{
    __m512i k = _mm512_broadcast_i32x4(
        _mm_loadu_si128((const __m128i *)(const void *)rk));
    __m512i p00 = _mm512_setzero_si512();
    __m512i p11 = _mm512_setzero_si512();
    __m512i mid = _mm512_setzero_si512();
    unsigned r;

    v[0] = _mm512_xor_si512(v[0], k);
    v[1] = _mm512_xor_si512(v[1], k);
    v[2] = _mm512_xor_si512(v[2], k);
    v[3] = _mm512_xor_si512(v[3], k);
    v[4] = _mm512_xor_si512(v[4], k);
    v[5] = _mm512_xor_si512(v[5], k);
    v[6] = _mm512_xor_si512(v[6], k);
    v[7] = _mm512_xor_si512(v[7], k);

    /* Round 1 also injects the running accumulator into lane 0 of prev[0]. */
    GCM_ACCUM(_mm512_xor_si512(p0, _mm512_castsi128_si512(x)), pw->lane[0]);

    for (r = 1u; r < rounds; r++) {
        k = _mm512_broadcast_i32x4(_mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * r)));
        v[0] = _mm512_aesenc_epi128(v[0], k);
        v[1] = _mm512_aesenc_epi128(v[1], k);
        v[2] = _mm512_aesenc_epi128(v[2], k);
        v[3] = _mm512_aesenc_epi128(v[3], k);
        v[4] = _mm512_aesenc_epi128(v[4], k);
        v[5] = _mm512_aesenc_epi128(v[5], k);
        v[6] = _mm512_aesenc_epi128(v[6], k);
        v[7] = _mm512_aesenc_epi128(v[7], k);
        /*
         * Constant indices, not `prev[r]`/`pw->lane[r]`: a loop-variable index
         * forces both arrays into memory.  Each fold step is issued right after
         * an AES round so the CLMULs fill that round's latency.
         */
        switch (r) {
        case 1u: GCM_ACCUM(p1, pw->lane[1]); break;
        case 2u: GCM_ACCUM(p2, pw->lane[2]); break;
        case 3u: GCM_ACCUM(p3, pw->lane[3]); break;
        case 4u: GCM_ACCUM(p4, pw->lane[4]); break;
        case 5u: GCM_ACCUM(p5, pw->lane[5]); break;
        case 6u: GCM_ACCUM(p6, pw->lane[6]); break;
        case 7u: GCM_ACCUM(p7, pw->lane[7]); break;
        default: break;
        }
    }
    k = _mm512_broadcast_i32x4(_mm_loadu_si128(
        (const __m128i *)(const void *)(rk + 16u * rounds)));
    v[0] = _mm512_aesenclast_epi128(v[0], k);
    v[1] = _mm512_aesenclast_epi128(v[1], k);
    v[2] = _mm512_aesenclast_epi128(v[2], k);
    v[3] = _mm512_aesenclast_epi128(v[3], k);
    v[4] = _mm512_aesenclast_epi128(v[4], k);
    v[5] = _mm512_aesenclast_epi128(v[5], k);
    v[6] = _mm512_aesenclast_epi128(v[6], k);
    v[7] = _mm512_aesenclast_epi128(v[7], k);

    return aead_gv_finish256(p00, p11, mid);
}

/* AES rounds over eight registers, no GHASH interleaved. */
static void gcm_vaes32(__m512i v[AEAD_GCM512_REGS], const uint8_t *rk,
                       unsigned rounds)
{
    __m512i k = _mm512_broadcast_i32x4(
        _mm_loadu_si128((const __m128i *)(const void *)rk));
    unsigned r;

    v[0] = _mm512_xor_si512(v[0], k);
    v[1] = _mm512_xor_si512(v[1], k);
    v[2] = _mm512_xor_si512(v[2], k);
    v[3] = _mm512_xor_si512(v[3], k);
    v[4] = _mm512_xor_si512(v[4], k);
    v[5] = _mm512_xor_si512(v[5], k);
    v[6] = _mm512_xor_si512(v[6], k);
    v[7] = _mm512_xor_si512(v[7], k);
    for (r = 1u; r < rounds; r++) {
        k = _mm512_broadcast_i32x4(_mm_loadu_si128(
            (const __m128i *)(const void *)(rk + 16u * r)));
        v[0] = _mm512_aesenc_epi128(v[0], k);
        v[1] = _mm512_aesenc_epi128(v[1], k);
        v[2] = _mm512_aesenc_epi128(v[2], k);
        v[3] = _mm512_aesenc_epi128(v[3], k);
        v[4] = _mm512_aesenc_epi128(v[4], k);
        v[5] = _mm512_aesenc_epi128(v[5], k);
        v[6] = _mm512_aesenc_epi128(v[6], k);
        v[7] = _mm512_aesenc_epi128(v[7], k);
    }
    k = _mm512_broadcast_i32x4(_mm_loadu_si128(
        (const __m128i *)(const void *)(rk + 16u * rounds)));
    v[0] = _mm512_aesenclast_epi128(v[0], k);
    v[1] = _mm512_aesenclast_epi128(v[1], k);
    v[2] = _mm512_aesenclast_epi128(v[2], k);
    v[3] = _mm512_aesenclast_epi128(v[3], k);
    v[4] = _mm512_aesenclast_epi128(v[4], k);
    v[5] = _mm512_aesenclast_epi128(v[5], k);
    v[6] = _mm512_aesenclast_epi128(v[6], k);
    v[7] = _mm512_aesenclast_epi128(v[7], k);
}
/*
 * Fused encrypt/decrypt of `len` bytes (multiple of 512).
 *
 * `ctr` is the counter block for the first block and is advanced in place.
 * `acc` is the running GHASH state in plain byte order, updated in place.
 * `h` is the hash subkey.  GHASH consumes the ciphertext, so on decrypt the
 * fold happens before the overwrite and `in == out` is safe.
 */
void aead_gcm_vaes512(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t ctr[16], const uint8_t *rk, unsigned rounds,
                      int decrypt, uint8_t acc[16], const uint8_t *h)
{
    const __m512i bs = gcm_ctr_bswap512();
    aead_gv_powers32 pw;
    __m128i x;
    size_t off = 0u;
    /*
     * Software pipeline: fold the PREVIOUS group while the CURRENT group's AES
     * rounds execute.  The fold depends only on `prev`, already final, so its
     * CLMULs can issue while the AES rounds are in flight.  Folding the current
     * group instead creates a serial dependency and measured no better than
     * two separate passes.
     */
    /*
     * The previous group's reflected ciphertext, in NAMED variables rather than
     * an array.  `prev[AEAD_GCM512_REGS]` is passed to gcm_vaes32_fold() as
     * `const __m512i prev[AEAD_GCM512_REGS]`, which decays to a pointer; gcc must
     * then assume that pointer may alias `v`, so it stores and reloads all eight
     * registers around the call.  Naming them lets the compiler keep them live.
     * The decrypt/encrypt store loops below are unchanged.
     */
    /*
     * Zero-initialised.  They are only ever READ when have_prev is set, and
     * have_prev is set only after all eight have been assigned from the
     * previous group, so the initial values are never used (verified: the
     * 114-check fused-GCM suite passes on all six backends, and gcc's
     * -Wmaybe-uninitialized is silent).  MSVC's flow analysis cannot relate the
     * flag to the assignments across the loop and reports C4701, so the
     * initialiser is here to make that analysis agree.  It costs eight vpxor
     * instructions once per call, outside the block loop.
     */
    __m512i p0 = _mm512_setzero_si512();
    __m512i p1 = _mm512_setzero_si512();
    __m512i p2 = _mm512_setzero_si512();
    __m512i p3 = _mm512_setzero_si512();
    __m512i p4 = _mm512_setzero_si512();
    __m512i p5 = _mm512_setzero_si512();
    __m512i p6 = _mm512_setzero_si512();
    __m512i p7 = _mm512_setzero_si512();
    int have_prev = 0;

    if (len < AEAD_GCM512_BYTES) {
        return;     /* caller keeps the tail; nothing fused to do */
    }

    aead_gv_powers32_init(&pw, h);
    x = aead_gv_rev128(
        _mm_loadu_si128((const __m128i *)(const void *)acc));

    while (off + AEAD_GCM512_BYTES <= len) {
        __m512i base = _mm512_broadcast_i32x4(_mm_shuffle_epi8(
            _mm_loadu_si128((const __m128i *)(const void *)ctr),
            _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15, 14, 13,
                          12)));
        __m512i v[AEAD_GCM512_REGS];

        v[0] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(0)), bs);
        v[1] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(1)), bs);
        v[2] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(2)), bs);
        v[3] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(3)), bs);
        v[4] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(4)), bs);
        v[5] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(5)), bs);
        v[6] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(6)), bs);
        v[7] = _mm512_shuffle_epi8(_mm512_add_epi32(base, GCM_CTR_OFF(7)), bs);

        if (have_prev) {
            /*
             * Fold the previous group's ciphertext into x while this group's
             * AES rounds run: the two instruction streams are independent, so
             * the CLMULs fill the AES latency instead of following it.
             */
            x = gcm_vaes32_fold(v, rk, rounds, &pw, x,
                                p0, p1, p2, p3, p4, p5, p6, p7);
        } else {
            gcm_vaes32(v, rk, rounds);
        }

        /*
         * Unrolled by hand, for the same reason the counter blocks above are:
         * `for (i = 0; i < 8; i++) v[i] = ...` makes both v[] and prev[] memory
         * arrays, so gcc keeps the whole 8-register block on the stack and the
         * fused kernel degenerates into two serial passes.  Measured overlap of
         * AES with GHASH was 3-4% with the loops, against OpenSSL's 41%.
         */
        if (decrypt) {
            __m512i b0 = _mm512_loadu_si512((const void *)(in + off));
            __m512i b1 = _mm512_loadu_si512((const void *)(in + off + 64u));
            __m512i b2 = _mm512_loadu_si512((const void *)(in + off + 128u));
            __m512i b3 = _mm512_loadu_si512((const void *)(in + off + 192u));
            __m512i b4 = _mm512_loadu_si512((const void *)(in + off + 256u));
            __m512i b5 = _mm512_loadu_si512((const void *)(in + off + 320u));
            __m512i b6 = _mm512_loadu_si512((const void *)(in + off + 384u));
            __m512i b7 = _mm512_loadu_si512((const void *)(in + off + 448u));

            p0 = aead_gv_rev512(b0);
            p1 = aead_gv_rev512(b1);
            p2 = aead_gv_rev512(b2);
            p3 = aead_gv_rev512(b3);
            p4 = aead_gv_rev512(b4);
            p5 = aead_gv_rev512(b5);
            p6 = aead_gv_rev512(b6);
            p7 = aead_gv_rev512(b7);

            _mm512_storeu_si512((void *)(out + off),
                                _mm512_xor_si512(b0, v[0]));
            _mm512_storeu_si512((void *)(out + off + 64u),
                                _mm512_xor_si512(b1, v[1]));
            _mm512_storeu_si512((void *)(out + off + 128u),
                                _mm512_xor_si512(b2, v[2]));
            _mm512_storeu_si512((void *)(out + off + 192u),
                                _mm512_xor_si512(b3, v[3]));
            _mm512_storeu_si512((void *)(out + off + 256u),
                                _mm512_xor_si512(b4, v[4]));
            _mm512_storeu_si512((void *)(out + off + 320u),
                                _mm512_xor_si512(b5, v[5]));
            _mm512_storeu_si512((void *)(out + off + 384u),
                                _mm512_xor_si512(b6, v[6]));
            _mm512_storeu_si512((void *)(out + off + 448u),
                                _mm512_xor_si512(b7, v[7]));
        } else {
            v[0] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off)), v[0]);
            v[1] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 64u)), v[1]);
            v[2] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 128u)), v[2]);
            v[3] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 192u)), v[3]);
            v[4] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 256u)), v[4]);
            v[5] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 320u)), v[5]);
            v[6] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 384u)), v[6]);
            v[7] = _mm512_xor_si512(
                _mm512_loadu_si512((const void *)(in + off + 448u)), v[7]);

            p0 = aead_gv_rev512(v[0]);
            p1 = aead_gv_rev512(v[1]);
            p2 = aead_gv_rev512(v[2]);
            p3 = aead_gv_rev512(v[3]);
            p4 = aead_gv_rev512(v[4]);
            p5 = aead_gv_rev512(v[5]);
            p6 = aead_gv_rev512(v[6]);
            p7 = aead_gv_rev512(v[7]);

            _mm512_storeu_si512((void *)(out + off), v[0]);
            _mm512_storeu_si512((void *)(out + off + 64u), v[1]);
            _mm512_storeu_si512((void *)(out + off + 128u), v[2]);
            _mm512_storeu_si512((void *)(out + off + 192u), v[3]);
            _mm512_storeu_si512((void *)(out + off + 256u), v[4]);
            _mm512_storeu_si512((void *)(out + off + 320u), v[5]);
            _mm512_storeu_si512((void *)(out + off + 384u), v[6]);
            _mm512_storeu_si512((void *)(out + off + 448u), v[7]);
        }
        have_prev = 1;

        {
            uint32_t n32 = aead_load_be32(ctr + 12);
            aead_store_be32(ctr + 12,
                            (uint32_t)(n32 + (uint32_t)AEAD_GCM512_BLOCKS));
        }
        off += AEAD_GCM512_BYTES;
    }

    /* Drain the final group. */
    if (have_prev) {
        x = aead_gv_fold32(&pw, x, p0, p1, p2, p3, p4, p5, p6, p7);
    }

    _mm_storeu_si128((__m128i *)(void *)acc, aead_gv_rev128(x));
}
