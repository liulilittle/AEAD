/*
 * aesni_seed.c -- SEED (RFC 4269 / KISA TTAS.KO-12.0004) with AES-NI S-boxes,
 * sixteen blocks in parallel.
 *
 * WHY THIS EXISTS
 * ---------------
 * The portable kernel in src/soft/seed_soft.c is table-driven: each round of
 * the Feistel evaluates G three times, and each G is four 256-byte table
 * lookups plus byte-mask mixing.  SEED's two S-boxes are affine-equivalent to
 * the AES S-box (independently verified: SEED_S0 == POST1(AES(PRE(x))) and
 * SEED_S1 == POST2(AES(PRE(x))) with 0/256 mismatches each; see
 * build/sp26-seed/audit/seed_affine_derive.py and tests/x86/test_aesni_seed.c),
 * so AES-NI can produce them with no table:
 *
 *   S0(x) = POST1(AES_SBOX(PRE(x)))
 *   S1(x) = POST2(AES_SBOX(PRE(x)))
 *
 * PRE is shared by both S-boxes, so one PRE feeds one AESENCLAST and two POST
 * maps.  The three maps are 8x8 GF(2) matrices evaluated with the two-nibble
 * VPSHUFB split; the tables below were derived from the RFC's S0/S1 and are
 * pinned by tests/x86/test_aesni_seed.c against all 256 inputs.
 *
 * LAYOUT
 * ------
 * Sixteen blocks are held bytesliced: register r holds byte r of all sixteen
 * blocks.  A G call then needs one AES instruction per byte register (the same
 * function across the sixteen blocks) plus byte-wise XOR/AND for the diffusion,
 * exactly as in aesni_aria.c and aesni_camellia.c.
 *
 * THE 32-BIT ADDITIONS
 * --------------------
 * Unlike ARIA and Camellia, SEED's round function F has three 32-bit modular
 * additions (a+d, d+e, e+r1p).  In the bytesliced layout a 32-bit word lives in
 * four registers, so the addition is a ripple-carry across the four byte
 * positions.  The carry out of adding two bytes a and b is
 *   carry = (a + b) >> 8 = min(max(a - (255 - b), 0), 1),
 * assembled from _mm_subs_epu8/_mm_min_epu8; adding a carry-in c in {0,1} can
 * only overflow when the low sum byte is 255, so the propagated carry is
 *   carry_out = carry(a,b) | ((a+b)&0xff == 255) & c.
 * Everything is register-wise, so sixteen blocks are added per instruction.
 *
 * SECURITY: the AES-NI path is branch-free and touches no data-dependent
 * table, so it removes the cache-timing leakage the portable kernel documents
 * (src/soft/seed_soft.c).  It is therefore the preferred path.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Affine tables (derived from RFC 4269 A.1, see tests)                */
/* ------------------------------------------------------------------ */

/*
 * SEED works in the same GF(2^8) inversion the AES S-box uses, conjugated by
 * linear maps.  PRE carries SEED's representation to AES's; POST1/POST2 carry
 * AES's S-box output back to SEED's S0/S1.  Each map is an 8x8 GF(2) matrix
 * evaluated by the two-nibble VPSHUFB split:
 *   lo[i] = f(0x0i) ^ c,  hi[i] = f(0i0),  result = lo[x&0xf] ^ hi[x>>4].
 */
static const uint8_t seed_pre_lo[16] = {
    0x00, 0x01, 0x19, 0x18, 0x5a, 0x5b, 0x43, 0x42,
    0x6b, 0x6a, 0x72, 0x73, 0x31, 0x30, 0x28, 0x29
};
static const uint8_t seed_pre_hi[16] = {
    0x00, 0xf4, 0xcc, 0x38, 0x82, 0x76, 0x4e, 0xba,
    0x06, 0xf2, 0xca, 0x3e, 0x84, 0x70, 0x48, 0xbc
};
static const uint8_t seed_post1_lo[16] = {
    0xe7, 0x9b, 0x43, 0x3f, 0xfc, 0x80, 0x58, 0x24,
    0x57, 0x2b, 0xf3, 0x8f, 0x4c, 0x30, 0xe8, 0x94
};
static const uint8_t seed_post1_hi[16] = {
    0x00, 0x5f, 0x69, 0x36, 0xff, 0xa0, 0x96, 0xc9,
    0x8a, 0xd5, 0xe3, 0xbc, 0x75, 0x2a, 0x1c, 0x43
};
static const uint8_t seed_post2_lo[16] = {
    0x2b, 0x27, 0x60, 0x6c, 0x6f, 0x63, 0x24, 0x28,
    0xd6, 0xda, 0x9d, 0x91, 0x92, 0x9e, 0xd9, 0xd5
};
static const uint8_t seed_post2_hi[16] = {
    0x00, 0x2e, 0x2a, 0x04, 0x7e, 0x50, 0x54, 0x7a,
    0x12, 0x3c, 0x38, 0x16, 0x6c, 0x42, 0x46, 0x68
};

/* AESENCLAST applies ShiftRows; InvShiftRows undoes it, leaving the pure
 * S-box.  The ShiftRows permutation is within one register, and in the
 * bytesliced layout that register holds one byte of sixteen blocks, so the
 * permutation and its inverse cancel and the S-box is applied byte-wise. */
static const uint8_t seed_inv_shift[16] = {
    0x00, 0x0d, 0x0a, 0x07, 0x04, 0x01, 0x0e, 0x0b,
    0x08, 0x05, 0x02, 0x0f, 0x0c, 0x09, 0x06, 0x03
};

/* G's byte masks (RFC 4269 section 2.2). */
#define SEED_M0 0xfc
#define SEED_M1 0xf3
#define SEED_M2 0xcf
#define SEED_M3 0x3f

static inline __m128i seed_ld(const void *p)
{
    return _mm_loadu_si128((const __m128i *)(const void *)p);
}

static inline void seed_st(void *p, __m128i v)
{
    _mm_storeu_si128((__m128i *)(void *)p, v);
}

/* 8x8 GF(2) matrix as a two-nibble VPSHUFB lookup. */
static inline __m128i seed_aff(__m128i x, const uint8_t lo[16],
                               const uint8_t hi[16])
{
    __m128i m = _mm_set1_epi8(0x0f);
    __m128i l = seed_ld(lo);
    __m128i h = seed_ld(hi);

    return _mm_xor_si128(_mm_shuffle_epi8(l, _mm_and_si128(x, m)),
                         _mm_shuffle_epi8(h, _mm_and_si128(_mm_srli_epi16(x, 4),
                                                           m)));
}

/* The AES S-box with ShiftRows undone: SubBytes applied byte-wise. */
static inline __m128i seed_aes_sbox(__m128i x)
{
    return _mm_shuffle_epi8(_mm_aesenclast_si128(x, _mm_setzero_si128()),
                            seed_ld(seed_inv_shift));
}

/* S0(x) = POST1(AES(PRE(x))). */
static inline __m128i seed_s0(__m128i x)
{
    __m128i p = seed_aff(x, seed_pre_lo, seed_pre_hi);
    __m128i a = seed_aes_sbox(p);
    return seed_aff(a, seed_post1_lo, seed_post1_hi);
}

/* S1(x) = POST2(AES(PRE(x))). */
static inline __m128i seed_s1(__m128i x)
{
    __m128i p = seed_aff(x, seed_pre_lo, seed_pre_hi);
    __m128i a = seed_aes_sbox(p);
    return seed_aff(a, seed_post2_lo, seed_post2_hi);
}

/* ------------------------------------------------------------------ */
/* G (RFC 4269 section 2.2), bytesliced                                */
/* ------------------------------------------------------------------ */

/*
 * x[0..3] hold the four bytes of the 32-bit argument in the kernel's order,
 * where byte 0 is the block's first byte (the word's MSB).  The G definition
 * of RFC 4269 section 2.2 is LSB-first (X0 is the least significant byte), so
 * both ends are reversed; the reversal is a register rename and costs nothing.
 *
 * With y[i] = x[3-i] = X_i and w[i] = Z_i:
 *   Z0 = S0(X0)&m0 ^ S1(X1)&m1 ^ S0(X2)&m2 ^ S1(X3)&m3
 *   Z1 = S0(X0)&m1 ^ S1(X1)&m2 ^ S0(X2)&m3 ^ S1(X3)&m0
 *   Z2 = S0(X0)&m2 ^ S1(X1)&m3 ^ S0(X2)&m0 ^ S1(X3)&m1
 *   Z3 = S0(X0)&m3 ^ S1(X1)&m0 ^ S0(X2)&m1 ^ S1(X3)&m2
 * The four S-box calls share one PRE and one AESENCLAST, so G is one PRE, one
 * AES, two POST and the byte-mask mixing per byte register.
 */
static void seed_g(const __m128i x[4], __m128i z[4])
{
    __m128i y[4];
    __m128i w[4];
    __m128i p[4];
    __m128i s[4];
    __m128i m0 = _mm_set1_epi8((char)SEED_M0);
    __m128i m1 = _mm_set1_epi8((char)SEED_M1);
    __m128i m2 = _mm_set1_epi8((char)SEED_M2);
    __m128i m3 = _mm_set1_epi8((char)SEED_M3);
    int i;

    for (i = 0; i < 4; i++) {
        y[i] = x[3 - i];
    }
    for (i = 0; i < 4; i++) {
        p[i] = seed_aff(y[i], seed_pre_lo, seed_pre_hi);
    }
    for (i = 0; i < 4; i++) {
        __m128i a = seed_aes_sbox(p[i]);
        s[i] = ((i & 1) == 0) ? seed_aff(a, seed_post1_lo, seed_post1_hi)
                              : seed_aff(a, seed_post2_lo, seed_post2_hi);
    }
#define SEED_GX4(d, a, ma, b, mb, c, mc, e, me)                                \
    do {                                                                       \
        __m128i t = _mm_xor_si128(_mm_xor_si128(_mm_and_si128(a, ma),           \
                                                _mm_and_si128(b, mb)),         \
                                  _mm_xor_si128(_mm_and_si128(c, mc),           \
                                                _mm_and_si128(e, me)));        \
        d = t;                                                                 \
    } while (0)
    SEED_GX4(w[0], s[0], m0, s[1], m1, s[2], m2, s[3], m3);
    SEED_GX4(w[1], s[0], m1, s[1], m2, s[2], m3, s[3], m0);
    SEED_GX4(w[2], s[0], m2, s[1], m3, s[2], m0, s[3], m1);
    SEED_GX4(w[3], s[0], m3, s[1], m0, s[2], m1, s[3], m2);
#undef SEED_GX4
    for (i = 0; i < 4; i++) {
        z[i] = w[3 - i];
    }
}

/* ------------------------------------------------------------------ */
/* 32-bit modular addition, bytesliced                                 */
/* ------------------------------------------------------------------ */

/*
 * s = a + b (mod 2^32) over four byte registers.  The kernel's byte 0 is the
 * word's MSB, so the carry ripples from register 3 (the LSB) up to register 0.
 * The carry out of adding two bytes a and b is
 *   carry = (a + b) >> 8 = min(max(a - (255 - b), 0), 1),
 * assembled from _mm_subs_epu8/_mm_min_epu8; adding a carry-in c in {0,1}
 * overflows only when the low sum byte is 255, so the propagated carry is
 *   carry_out = carry(a,b) | ((a+b)&0xff == 255) & c.
 */
static void seed_add32(const __m128i a[4], const __m128i b[4], __m128i s[4])
{
    __m128i c = _mm_setzero_si128();
    __m128i ff = _mm_set1_epi8((char)0xff);
    __m128i one = _mm_set1_epi8((char)1);
    int i;

    for (i = 3; i >= 0; i--) {
        __m128i u = _mm_add_epi8(a[i], b[i]);
        __m128i t = _mm_subs_epu8(ff, b[i]);
        __m128i v = _mm_subs_epu8(a[i], t);
        __m128i g = _mm_min_epu8(v, one);
        __m128i extra = _mm_and_si128(_mm_cmpeq_epi8(u, ff), c);

        s[i] = _mm_add_epi8(u, c);
        c = _mm_or_si128(g, _mm_min_epu8(extra, one));
    }
}

/* ------------------------------------------------------------------ */
/* F and the 16-round Feistel (RFC 4269 section 2)                    */
/* ------------------------------------------------------------------ */

/*
 * F(Ki, R) for R = (r0[0..3], r1[0..3]).  Writes f0 = e + r1p and f1 = r1p.
 * `rk2` points at the pair (Ki0, Ki1) in host order.
 */
static void seed_f(const uint32_t *rk2, const __m128i r0[4],
                   const __m128i r1[4], __m128i f0[4], __m128i f1[4])
{
    __m128i a[4];
    __m128i b[4];
    __m128i d[4];
    __m128i e[4];
    __m128i t[4];
    uint32_t ki0 = rk2[0];
    uint32_t ki1 = rk2[1];
    int i;

    for (i = 0; i < 4; i++) {
        a[i] = _mm_xor_si128(r0[i],
                             _mm_set1_epi8((char)((ki0 >> (24u - 8u * (unsigned)i)) &
                                                  0xffu)));
        b[i] = _mm_xor_si128(r1[i],
                             _mm_set1_epi8((char)((ki1 >> (24u - 8u * (unsigned)i)) &
                                                  0xffu)));
    }
    for (i = 0; i < 4; i++) {
        t[i] = _mm_xor_si128(a[i], b[i]);
    }
    seed_g(t, d);
    seed_add32(a, d, t);
    seed_g(t, e);
    seed_add32(d, e, t);
    seed_g(t, f1);
    seed_add32(e, f1, f0);
}

/* Block-major <-> bytesliced.  In register i = block i; out register j holds
 * byte j of every block.  Same butterfly as aesni_aria.c. */
static void seed_transpose16(__m128i r[16])
{
    __m128i t[16];
    int i;
    int j;

    for (i = 0; i < 16; i += 2) {
        t[i] = _mm_unpacklo_epi8(r[i], r[i + 1]);
        t[i + 1] = _mm_unpackhi_epi8(r[i], r[i + 1]);
    }
    for (i = 0; i < 16; i += 4) {
        r[i] = _mm_unpacklo_epi16(t[i], t[i + 2]);
        r[i + 1] = _mm_unpackhi_epi16(t[i], t[i + 2]);
        r[i + 2] = _mm_unpacklo_epi16(t[i + 1], t[i + 3]);
        r[i + 3] = _mm_unpackhi_epi16(t[i + 1], t[i + 3]);
    }
    for (i = 0; i < 16; i += 8) {
        for (j = 0; j < 4; j++) {
            t[i + j] = _mm_unpacklo_epi32(r[i + j], r[i + 4 + j]);
            t[i + 4 + j] = _mm_unpackhi_epi32(r[i + j], r[i + 4 + j]);
        }
        for (j = 0; j < 8; j++) {
            r[i + j] = t[i + j];
        }
    }
    for (j = 0; j < 8; j++) {
        t[j] = _mm_unpacklo_epi64(r[j], r[8 + j]);
        t[8 + j] = _mm_unpackhi_epi64(r[j], r[8 + j]);
    }
    for (j = 0; j < 16; j++) {
        r[j] = t[j];
    }
    {
        static const unsigned char perm[16] = {
            0, 8, 4, 12, 1, 9, 5, 13, 2, 10, 6, 14, 3, 11, 7, 15
        };
        for (j = 0; j < 16; j++) {
            t[j] = r[perm[j]];
        }
        for (j = 0; j < 16; j++) {
            r[j] = t[j];
        }
    }
}

/*
 * One group of sixteen blocks.  The state is L0||L1||R0||R1, so L0 is in
 * r[0..3], L1 in r[4..7], R0 in r[8..11] and R1 in r[12..15].  The round is
 *   (L, R) <- (R, L ^ F(Ki, R))
 * with the final round folding into L only (RFC 4269 section 2).
 */
static void seed16(uint8_t *out, const uint8_t *in, const uint32_t *rk)
{
    __m128i r[16];
    __m128i f0[4];
    __m128i f1[4];
    unsigned i;
    unsigned j;

    for (j = 0; j < 16; j++) {
        r[j] = seed_ld(in + 16u * (size_t)j);
    }
    seed_transpose16(r);

    for (i = 0; i < AEAD_SEED_ROUNDS; i++) {
        seed_f(&rk[2u * i], &r[8], &r[12], f0, f1);
        if (i + 1u < AEAD_SEED_ROUNDS) {
            /* (L, R) <- (R, L ^ F(Ki, R)): the new L is the old R, the new
             * R is the old L XORed with the round output. */
            for (j = 0; j < 4; j++) {
                __m128i old_l0 = r[j];
                __m128i old_l1 = r[4 + j];
                __m128i old_r0 = r[8 + j];
                __m128i old_r1 = r[12 + j];

                r[j] = old_r0;
                r[4 + j] = old_r1;
                r[8 + j] = _mm_xor_si128(old_l0, f0[j]);
                r[12 + j] = _mm_xor_si128(old_l1, f1[j]);
            }
        } else {
            for (j = 0; j < 4; j++) {
                r[j] = _mm_xor_si128(r[j], f0[j]);
                r[4 + j] = _mm_xor_si128(r[4 + j], f1[j]);
            }
        }
    }

    seed_transpose16(r);
    for (j = 0; j < 16; j++) {
        seed_st(out + 16u * (size_t)j, r[j]);
    }
}

/*
 * Process every whole group of sixteen blocks with the accelerated kernel and
 * return the number of blocks consumed.  The caller runs the portable kernel
 * over the remainder, so this never sees a partial group.  `rk` is the 16-round
 * schedule in host order (aead_seed_key.rk, uint32_t[32]); `rounds` must be 16.
 */
size_t aead_seed_aesni_blocks(uint8_t *out, const uint8_t *in, size_t nblocks,
                              const uint32_t *rk, unsigned rounds)
{
    size_t done = 0u;

    if (out == NULL || in == NULL || rk == NULL) {
        return 0u;
    }
    if (rounds != AEAD_SEED_ROUNDS) {
        return 0u;
    }
    while (nblocks - done >= 16u) {
        seed16(out + 16u * done, in + 16u * done, rk);
        done += 16u;
    }
    return done;
}

/* 1 when the AES-NI SEED path may run on this CPU. */
int aead_seed_aesni_ok(void)
{
    return aead_cpu_has(AEAD_CPU_AESNI) != 0;
}

/* ------------------------------------------------------------------ */
/* Scalar G and key schedule (AES-NI S-box), for completeness          */
/* ------------------------------------------------------------------ */

/*
 * The block kernel takes the schedule as input; these helpers let a caller
 * expand a key through the same AES-NI S-box, and pin the RFC 4269 section 2.3
 * constants in this translation unit as well.  They are not on the hot path.
 */

/* KC1..KC16 (RFC 4269 section 2.3), copied from the RFC table. */
static const uint32_t seed_kc[AEAD_SEED_ROUNDS] = {
    0x9e3779b9u, 0x3c6ef373u, 0x78dde6e6u, 0xf1bbcdccu,
    0xe3779b99u, 0xc6ef3733u, 0x8dde6e67u, 0x1bbcdccfu,
    0x3779b99eu, 0x6ef3733cu, 0xdde6e678u, 0xbbcdccf1u,
    0x779b99e3u, 0xef3733c6u, 0xde6e678du, 0xbcdccf1bu
};

static inline uint8_t seed_sbox_byte(uint8_t x, int which)
{
    __m128i v = _mm_cvtsi32_si128((int)x);
    __m128i p = seed_aff(v, seed_pre_lo, seed_pre_hi);
    __m128i a = seed_aes_sbox(p);
    __m128i r = (which != 0) ? seed_aff(a, seed_post2_lo, seed_post2_hi)
                             : seed_aff(a, seed_post1_lo, seed_post1_hi);
    return (uint8_t)(unsigned)_mm_cvtsi128_si32(r);
}

uint32_t aead_seed_g_aesni(uint32_t x)
{
    uint32_t s0 = (uint32_t)seed_sbox_byte((uint8_t)(x & 0xffu), 0);
    uint32_t s1 = (uint32_t)seed_sbox_byte((uint8_t)((x >> 8) & 0xffu), 1);
    uint32_t s2 = (uint32_t)seed_sbox_byte((uint8_t)((x >> 16) & 0xffu), 0);
    uint32_t s3 = (uint32_t)seed_sbox_byte((uint8_t)((x >> 24) & 0xffu), 1);
    uint32_t z0 = (s0 & 0xfcu) ^ (s1 & 0xf3u) ^ (s2 & 0xcfu) ^ (s3 & 0x3fu);
    uint32_t z1 = (s0 & 0xf3u) ^ (s1 & 0xcfu) ^ (s2 & 0x3fu) ^ (s3 & 0xfcu);
    uint32_t z2 = (s0 & 0xcfu) ^ (s1 & 0x3fu) ^ (s2 & 0xfcu) ^ (s3 & 0xf3u);
    uint32_t z3 = (s0 & 0x3fu) ^ (s1 & 0xfcu) ^ (s2 & 0xf3u) ^ (s3 & 0xcfu);

    return z0 | (z1 << 8) | (z2 << 16) | (z3 << 24);
}

/* Same schedule as aead_seed_expand_key_soft(). */
void aead_seed_expand_key_aesni(uint32_t rk[AEAD_SEED_ROUND_KEYS],
                                const uint8_t key[AEAD_SEED_KEY_SIZE])
{
    uint32_t k0 = aead_load_be32(key + 0u);
    uint32_t k1 = aead_load_be32(key + 4u);
    uint32_t k2 = aead_load_be32(key + 8u);
    uint32_t k3 = aead_load_be32(key + 12u);
    unsigned i;

    for (i = 0u; i < AEAD_SEED_ROUNDS; i++) {
        uint32_t t0 = k0 + k2 - seed_kc[i];
        uint32_t t1 = k1 - k3 + seed_kc[i];

        rk[2u * i] = aead_seed_g_aesni(t0);
        rk[2u * i + 1u] = aead_seed_g_aesni(t1);
        if ((i & 1u) == 0u) {
            uint32_t t = k0;

            k0 = (k0 >> 8) | (k1 << 24);
            k1 = (k1 >> 8) | (t << 24);
        } else {
            uint32_t t = k2;

            k2 = (k2 << 8) | (k3 >> 24);
            k3 = (k3 << 8) | (t >> 24);
        }
    }
    aead_secure_zero(&k0, sizeof(k0));
    aead_secure_zero(&k1, sizeof(k1));
    aead_secure_zero(&k2, sizeof(k2));
    aead_secure_zero(&k3, sizeof(k3));
}
