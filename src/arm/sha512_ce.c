/*
 * sha512_ce.c -- SHA-512 (FIPS 180-4) compression using the ARMv8.2 SHA-512
 * extension.
 *
 * The extension has four instructions.  Their semantics were determined
 * empirically against a scalar reference (see the probe programs in
 * .opencode/tmp) because the Arm usage example K10.2.1 relies on a register
 * rotation that is easy to transcribe incorrectly, and a wrong transcription
 * yields a self-consistent but wrong digest:
 *
 *   SHA512H(w, x, y):   hi = Ch(y.hi, x.lo, x.hi) + S1(y.hi) + w.hi
 *                       lo = Ch(hi + y.lo, y.hi, x.lo) + S1(hi + y.lo) + w.lo
 *   SHA512H2(w, x, y):  hi = Maj(x.lo, y.hi, y.lo) + S0(y.lo) + w.hi
 *                       lo = Maj(hi, y.lo, y.hi) + S0(hi) + w.lo
 *   SHA512SU0(a, b):    { a.lo + s0(a.hi), a.hi + s0(b.lo) }
 *   SHA512SU1(a, b, c): { a.lo + c.lo + s1(b.lo), a.hi + c.hi + s1(b.hi) }
 *
 * Two rounds per instruction pair:
 *   T1_0 = h + S1(e) + Ch(e,f,g) + Kw0 ;  e'  = d + T1_0
 *   a'   = T1_0 + S0(a) + Maj(a,b,c)
 *   T1_1 = g + S1(e') + Ch(e',e,f) + Kw1 ; e'' = c + T1_1
 *   a''  = T1_1 + S0(a') + Maj(a',a,b)
 *   new state: a=a'', b=a', c=a, d=b, e=e'', f=e', g=e, h=f
 *
 * The kernel is a drop-in replacement for the portable compression function and
 * is only called when HWCAP_SHA512 is set.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_arm_internal.h"
#include "aead_arm_digest_internal.h"
#include "../../include/aead/aead_common.h"

/* gcc gates FEAT_SHA512 behind +sha3 (not +crypto), and that march does not
 * define __ARM_FEATURE_CRYPTO -- it defines __ARM_FEATURE_SHA512.  Gate on the
 * feature we actually need, or the whole file compiles to the empty stub. */
#if defined(__aarch64__) && defined(__ARM_FEATURE_SHA512)

#include <arm_neon.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* SHA-512 round constants                                             */
/* ------------------------------------------------------------------ */

AEAD_ALIGN(64) static const uint64_t aead_ce_sha512_k[80] = {
    0x428a2f98d728ae22ull, 0x7137449123ef65cdull,
    0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull,
    0x3956c25bf348b538ull, 0x59f111f1b605d019ull,
    0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull,
    0xd807aa98a3030242ull, 0x12835b0145706fbeull,
    0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull,
    0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull,
    0x9bdc06a725c71235ull, 0xc19bf174cf692694ull,
    0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull,
    0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull,
    0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull,
    0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull,
    0x983e5152ee66dfabull, 0xa831c66d2db43210ull,
    0xb00327c898fb213full, 0xbf597fc7beef0ee4ull,
    0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull,
    0x06ca6351e003826full, 0x142929670a0e6e70ull,
    0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull,
    0x4d2c6dfc5ac42aedull, 0x53380d139d95b3dfull,
    0x650a73548baf63deull, 0x766a0abb3c77b2a8ull,
    0x81c2c92e47edaee6ull, 0x92722c851482353bull,
    0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull,
    0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull,
    0xd192e819d6ef5218ull, 0xd69906245565a910ull,
    0xf40e35855771202aull, 0x106aa07032bbd1b8ull,
    0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull,
    0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull,
    0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull,
    0x5b9cca4f7763e373ull, 0x682e6ff3d6b2b8a3ull,
    0x748f82ee5defb2fcull, 0x78a5636f43172f60ull,
    0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull,
    0x90befffa23631e28ull, 0xa4506cebde82bde9ull,
    0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull,
    0xca273eceea26619cull, 0xd186b8c721c0c207ull,
    0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull,
    0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull,
    0x113f9804bef90daeull, 0x1b710b35131c471bull,
    0x28db77f523047d84ull, 0x32caab7b40c72493ull,
    0x3c9ebe0a15c9bebcull, 0x431d67c49c100d4cull,
    0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull,
    0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull
};

/* ------------------------------------------------------------------ */
/* SHA-512 compression                                                 */
/* ------------------------------------------------------------------ */

static void aead_ce_sha512_block(uint64_t s[8], const uint64_t W[80])
{
    uint64_t a = s[0], b = s[1], c = s[2], d = s[3];
    uint64_t e = s[4], f = s[5], g = s[6], h = s[7];
    unsigned r;

    for (r = 0u; r < 40u; r++) {
        uint64_t t[2], ap, app, ep, epp;

        /* T1_0 in t[1], T1_1 in t[0].
         * w = { g + K1 + W1, h + K0 + W0 }, x = { f, g }, y = { d, e } */
        vst1q_u64(t, vsha512hq_u64(
            vld1q_u64(((uint64_t[2]){
                g + aead_ce_sha512_k[2u * r + 1u] + W[2u * r + 1u],
                h + aead_ce_sha512_k[2u * r]      + W[2u * r] })),
            vld1q_u64(((uint64_t[2]){ f, g })),
            vld1q_u64(((uint64_t[2]){ d, e }))));

        ep = d + t[1];

        /* a' = T1_0 + S0(a) + Maj(a,b,c) */
        ap = vgetq_lane_u64(vsha512h2q_u64(
            vld1q_u64(((uint64_t[2]){ 0, t[1] })),
            vld1q_u64(((uint64_t[2]){ c, 0 })),
            vld1q_u64(((uint64_t[2]){ a, b }))), 1);

        /* a'' = T1_1 + S0(a') + Maj(a',a,b) */
        app = vgetq_lane_u64(vsha512h2q_u64(
            vld1q_u64(((uint64_t[2]){ 0, t[0] })),
            vld1q_u64(((uint64_t[2]){ b, 0 })),
            vld1q_u64(((uint64_t[2]){ ap, a }))), 1);

        epp = c + t[0];

        h = f;
        g = e;
        f = ep;
        e = epp;
        d = b;
        c = a;
        b = ap;
        a = app;
    }

    s[0] += a; s[1] += b; s[2] += c; s[3] += d;
    s[4] += e; s[5] += f; s[6] += g; s[7] += h;
}

/* Load one 128-byte big-endian block and expand it to the 80-word schedule. */
static void aead_ce_sha512_schedule(uint64_t W[80], const uint8_t *blk)
{
    uint64x2_t m0, m1, m2, m3, m4, m5, m6, m7;
    unsigned i;

    m0 = vreinterpretq_u64_u8(vrev64q_u8(vld1q_u8(blk +   0u)));
    m1 = vreinterpretq_u64_u8(vrev64q_u8(vld1q_u8(blk +  16u)));
    m2 = vreinterpretq_u64_u8(vrev64q_u8(vld1q_u8(blk +  32u)));
    m3 = vreinterpretq_u64_u8(vrev64q_u8(vld1q_u8(blk +  48u)));
    m4 = vreinterpretq_u64_u8(vrev64q_u8(vld1q_u8(blk +  64u)));
    m5 = vreinterpretq_u64_u8(vrev64q_u8(vld1q_u8(blk +  80u)));
    m6 = vreinterpretq_u64_u8(vrev64q_u8(vld1q_u8(blk +  96u)));
    m7 = vreinterpretq_u64_u8(vrev64q_u8(vld1q_u8(blk + 112u)));

    vst1q_u64(W +  0u, m0);
    vst1q_u64(W +  2u, m1);
    vst1q_u64(W +  4u, m2);
    vst1q_u64(W +  6u, m3);
    vst1q_u64(W +  8u, m4);
    vst1q_u64(W + 10u, m5);
    vst1q_u64(W + 12u, m6);
    vst1q_u64(W + 14u, m7);

    /* W[i]   = W[i-16] + s0(W[i-15])
     * W[i+1] = W[i-15] + s0(W[i-14])
     * SHA512SU0(a,b) = { a.lo + s0(a.hi), a.hi + s0(b.lo) } -- note the
     * asymmetric use of a.hi for lane 0 and b.lo for lane 1, so b must be
     * W+i-14 (not W+i-15).  SHA512SU1(a,b,c) adds c + s1(b). */
    for (i = 16u; i < 80u; i += 2u) {
        uint64x2_t t = vsha512su1q_u64(
            vsha512su0q_u64(vld1q_u64(W + i - 16u),
                            vld1q_u64(W + i - 14u)),
            vld1q_u64(W + i - 2u),
            vld1q_u64(W + i - 7u));
        vst1q_u64(W + i, t);
    }
}

static void aead_ce_sha512_full(uint64_t state[8], const uint8_t *data,
                                size_t blocks)
{
    uint64_t W[80];
    size_t b;

    for (b = 0u; b < blocks; b++) {
        aead_ce_sha512_schedule(W, data + 128u * b);
        aead_ce_sha512_block(state, W);
    }
    aead_secure_zero(W, sizeof(W));
}

void aead_sha512_ce_compress(uint64_t state[8], const uint8_t block[128])
{
    aead_ce_sha512_full(state, block, 1u);
}

void aead_sha512_ce_blocks(uint64_t state[8], const uint8_t *data,
                           size_t blocks)
{
    aead_ce_sha512_full(state, data, blocks);
}

#else /* no crypto extension in this translation unit */

void aead_sha512_ce_compress(uint64_t state[8], const uint8_t block[128])
{
    (void)state;
    (void)block;
}

void aead_sha512_ce_blocks(uint64_t state[8], const uint8_t *data, size_t blocks)
{
    (void)state;
    (void)data;
    (void)blocks;
}

#endif /* __aarch64__ && __ARM_FEATURE_SHA512 */
