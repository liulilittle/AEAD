/*
 * sm4_gfni.c -- SM4 (GB/T 32907-2016) with a GFNI S-box, 8 blocks in parallel.
 *
 * S-box.  GB/T 32907 defines
 *
 *     S(x) = A * inv_{0x1f5}(A * x ^ 0xd3) ^ 0xd3
 *
 * where A is the circulant 8x8 GF(2) matrix with row 0 = 0xa7.  GFNI can only
 * invert in the AES field (0x11b), so the SM4 inversion is conjugated by the
 * ring isomorphism phi: GF(2^8)/0x1f5 -> GF(2^8)/0x11b, phi(x) = sum bit_j(x)
 * * beta^j with beta = 0x23 (a root of the SM4 polynomial in the AES field).
 * A *multiplicative-group* map would not be additive and gives a wrong S-box;
 * this construction is additive by construction.  probe_gfni_sm4.c derives
 * beta at run time and checks phi(a*b) == phi(a)*phi(b) for 256x7 pairs.
 *
 * The two GFNI operands, in the big-endian row order that
 * vgf2p8affineqb consumes (row 0 in the most significant byte):
 *
 *     T1 = 0x4c287db91a22505d   (B * A)        c1 = 0x3e
 *     M2 = 0xf3ab34a974a6b589   (A * B^-1)     c2 = 0xd3
 *
 * so two instructions plus two XORs replace the 256-byte table.  The probe
 * reports 256/256 exact and explicitly rejects the little-endian row order
 * (0/256), so the constants are not interchangeable.
 *
 * Layout.  Four ymm registers hold the four state words X0..X3 of EIGHT blocks
 * vertically (dword k of the register is block k's word), which makes the
 * round function 32 rounds of pure vector work with no transpose in the loop.
 * A dword is kept as the *numeric value* of the big-endian SM4 word, so the
 * bytes inside it are already in the order tau() expects and the S-box needs no
 * byte shuffle.  Blocks are converted at the edges only.
 *
 * 512-bit GFNI would halve the round count per byte, but the build's ISA
 * contract grants this translation unit `-mgfni -mavx2 -msse4.1` only (the
 * `_gfni.c` suffix rule), so the widest legal form here is ymm.  See
 * tests/x86 and the report for the one-line CMake change that would enable the
 * zmm form.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <immintrin.h>

#include <stddef.h>
#include <stdint.h>

#define SM4_GFNI_M1 0x4c287db91a22505dULL
#define SM4_GFNI_C1 0x3e
#define SM4_GFNI_M2 0xf3ab34a974a6b589ULL
#define SM4_GFNI_C2 0xd3

#define AEAD_SM4_GFNI_WAYS 8

/* Apply the SM4 S-box to every byte of a 128-bit register. */
static __m128i sm4_sbox128(__m128i v)
{
    __m128i m1 = _mm_set1_epi64x((long long)SM4_GFNI_M1);
    __m128i m2 = _mm_set1_epi64x((long long)SM4_GFNI_M2);

    v = _mm_gf2p8affine_epi64_epi8(v, m1, SM4_GFNI_C1);
    return _mm_gf2p8affineinv_epi64_epi8(v, m2, SM4_GFNI_C2);
}

/* Apply the SM4 S-box to every byte of a 256-bit register. */
static __m256i sm4_sbox256(__m256i v)
{
    __m256i m1 = _mm256_set1_epi64x((long long)SM4_GFNI_M1);
    __m256i m2 = _mm256_set1_epi64x((long long)SM4_GFNI_M2);

    v = _mm256_gf2p8affine_epi64_epi8(v, m1, SM4_GFNI_C1);
    return _mm256_gf2p8affineinv_epi64_epi8(v, m2, SM4_GFNI_C2);
}

void aead_sm4_gfni_sbox(uint8_t sb[256])
{
    unsigned base;

    for (base = 0u; base < 256u; base += 16u) {
        __m128i v = _mm_setr_epi8(
            (char)(base + 0u), (char)(base + 1u), (char)(base + 2u),
            (char)(base + 3u), (char)(base + 4u), (char)(base + 5u),
            (char)(base + 6u), (char)(base + 7u), (char)(base + 8u),
            (char)(base + 9u), (char)(base + 10u), (char)(base + 11u),
            (char)(base + 12u), (char)(base + 13u), (char)(base + 14u),
            (char)(base + 15u));

        _mm_storeu_si128((__m128i *)(void *)(sb + base), sm4_sbox128(v));
    }
}

/* ------------------------------------------------------------------ */
/* Round function                                                      */
/* ------------------------------------------------------------------ */

/* rol32(v, n) without AVX-512: two shifts and an or. */
static __m256i rol32(__m256i v, int n)
{
    return _mm256_or_si256(_mm256_slli_epi32(v, n),
                           _mm256_srli_epi32(v, 32 - n));
}

/* L(x) = x ^ rol(x,2) ^ rol(x,10) ^ rol(x,18) ^ rol(x,24). */
static __m256i sm4_l(__m256i v)
{
    __m256i r = _mm256_xor_si256(v, rol32(v, 2));

    r = _mm256_xor_si256(r, rol32(v, 10));
    r = _mm256_xor_si256(r, rol32(v, 18));
    return _mm256_xor_si256(r, rol32(v, 24));
}

/*
 * Encrypt `n` (1..8) blocks.  The state words of block k are the dwords with
 * index k of x0..x3.  Lanes >= n are filled with block 0 and their output is
 * discarded, so the caller can pass any n without special-casing the vector
 * width.
 */
static void sm4_crypt_blocks(const uint8_t *in, uint8_t *out, size_t n,
                             const uint32_t rk[32], int decrypt)
{
    uint32_t w[4][AEAD_SM4_GFNI_WAYS];
    __m256i x0;
    __m256i x1;
    __m256i x2;
    __m256i x3;
    size_t k;
    unsigned r;

    for (k = 0u; k < AEAD_SM4_GFNI_WAYS; k++) {
        const uint8_t *src = in + 16u * (k < n ? k : 0u);

        w[0][k] = aead_load_be32(src + 0u);
        w[1][k] = aead_load_be32(src + 4u);
        w[2][k] = aead_load_be32(src + 8u);
        w[3][k] = aead_load_be32(src + 12u);
    }
    x0 = _mm256_loadu_si256((const __m256i *)(const void *)w[0]);
    x1 = _mm256_loadu_si256((const __m256i *)(const void *)w[1]);
    x2 = _mm256_loadu_si256((const __m256i *)(const void *)w[2]);
    x3 = _mm256_loadu_si256((const __m256i *)(const void *)w[3]);

    for (r = 0u; r < 32u; r++) {
        uint32_t rkw = rk[decrypt != 0 ? 31u - r : r];
        __m256i t = _mm256_xor_si256(x1, x2);
        __m256i nx;

        t = _mm256_xor_si256(t, x3);
        t = _mm256_xor_si256(t, _mm256_set1_epi32((int)rkw));
        t = sm4_sbox256(t);
        t = sm4_l(t);
        nx = _mm256_xor_si256(x0, t);
        x0 = x1;
        x1 = x2;
        x2 = x3;
        x3 = nx;
    }

    /* The output is (X35, X34, X33, X32) = (x3, x2, x1, x0) after the last
     * rotation. */
    _mm256_storeu_si256((__m256i *)(void *)w[0], x3);
    _mm256_storeu_si256((__m256i *)(void *)w[1], x2);
    _mm256_storeu_si256((__m256i *)(void *)w[2], x1);
    _mm256_storeu_si256((__m256i *)(void *)w[3], x0);

    for (k = 0u; k < n; k++) {
        aead_store_be32(out + 16u * k + 0u, w[0][k]);
        aead_store_be32(out + 16u * k + 4u, w[1][k]);
        aead_store_be32(out + 16u * k + 8u, w[2][k]);
        aead_store_be32(out + 16u * k + 12u, w[3][k]);
    }
}

/* Load the big-endian round-key bytes into native dwords. */
static void sm4_load_rk(uint32_t rk[32], const uint8_t *src)
{
    unsigned i;

    for (i = 0u; i < 32u; i++) {
        rk[i] = aead_load_be32(src + 4u * i);
    }
}

/* ------------------------------------------------------------------ */
/* Public kernels                                                      */
/* ------------------------------------------------------------------ */

void aead_sm4_gfni_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk)
{
    uint32_t w[32];

    sm4_load_rk(w, rk);
    sm4_crypt_blocks(in, out, 1u, w, 0);
    aead_secure_zero(w, sizeof(w));
}

void aead_sm4_gfni_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk)
{
    uint32_t w[32];

    sm4_load_rk(w, rk);
    sm4_crypt_blocks(in, out, 1u, w, 1);
    aead_secure_zero(w, sizeof(w));
}

void aead_sm4_gfni_ctr(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk)
{
    uint32_t w[32];
    size_t off = 0u;

    sm4_load_rk(w, rk);

    while (off + 16u * AEAD_SM4_GFNI_WAYS <= len) {
        uint64_t lo = aead_load_be64(ctr + 8);
        uint8_t ks[16u * AEAD_SM4_GFNI_WAYS];
        size_t k;
        size_t i;

        if (lo > UINT64_MAX - (AEAD_SM4_GFNI_WAYS - 1u)) {
            break;      /* the carry would reach the high half */
        }
        for (k = 0u; k < AEAD_SM4_GFNI_WAYS; k++) {
            for (i = 0u; i < 16u; i++) {
                ks[16u * k + i] = ctr[i];
            }
            aead_aes_inc_ctr(ctr);
        }
        sm4_crypt_blocks(ks, ks, AEAD_SM4_GFNI_WAYS, w, 0);
        for (i = 0u; i < 16u * AEAD_SM4_GFNI_WAYS; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        aead_secure_zero(ks, sizeof(ks));
        off += 16u * AEAD_SM4_GFNI_WAYS;
    }

    while (off < len) {
        uint8_t ks[16];
        size_t n = len - off;
        size_t i;

        if (n > 16u) {
            n = 16u;
        }
        sm4_crypt_blocks(ctr, ks, 1u, w, 0);
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ ks[i]);
        }
        aead_aes_inc_ctr(ctr);
        off += 16u;
    }

    aead_secure_zero(w, sizeof(w));
}
