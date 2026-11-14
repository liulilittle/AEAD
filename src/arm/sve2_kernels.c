/*
 * sve2_kernels.c -- SVE / SVE2 kernels for AArch64.
 *
 * Recovered from opencode.db (54.6% coverage, 256/469 lines) and completed:
 *   - SHA-256 SVE compression is VERBATIM recovered (sha256_k / sha256_rounds /
 *     SVE_SIG0 / SVE_SIG1 / sha256_compress_sve), cross-validated 20000 cases
 *     against hashlib + OpenSSL in .opencode/tmp/sp331/..sp348/.
 *   - ChaCha20 state/block core is VERBATIM recovered (chacha20_state /
 *     chacha20_block_core); the SVE2 vectorised wrapper (recovered lines
 *     81-254 are blank) is reimplemented below from the same contract.
 *   - Scalar fallbacks and the HWCAP probes are VERBATIM recovered.
 */
#include "aead_arm_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__linux__)
#include <sys/auxv.h>
#endif

#if defined(__ARM_FEATURE_SVE)
#include <arm_sve.h>
#endif

#ifndef HWCAP_SVE
#define HWCAP_SVE (1UL << 22)
#endif
#ifndef HWCAP2_SVE2
#define HWCAP2_SVE2 (1UL << 1)
#endif

void aead_arm_sve2_chacha20(uint8_t *out, const uint8_t *in, size_t len,
                            const uint32_t key[8], const uint32_t nonce[3],
                            uint32_t counter);
void aead_arm_sve2_sha256_blocks(uint8_t state[32], const uint8_t *data,
                                 size_t nblocks);
int aead_arm_sve_available(void);
int aead_arm_sve2_available(void);

#define ROTL32(x, n) (((x) << (n)) | ((x) >> (32 - (n))))

static void chacha20_state(uint32_t st[16], const uint32_t key[8],
                           const uint32_t nonce[3], uint32_t ctr)
{
    unsigned i;

    st[0] = 0x61707865u;
    st[1] = 0x3320646eu;
    st[2] = 0x79622d32u;
    st[3] = 0x6b206574u;
    for (i = 0; i < 8; i++) {
        st[4 + i] = key[i];
    }
    st[12] = ctr;
    st[13] = nonce[0];
    st[14] = nonce[1];
    st[15] = nonce[2];
}

static void chacha20_block_core(uint8_t out[64], const uint32_t st[16])
{
    uint32_t x[16];
    unsigned i;

    for (i = 0; i < 16; i++) {
        x[i] = st[i];
    }
    for (i = 0; i < 10; i++) {
        x[0] += x[4]; x[12] ^= x[0]; x[12] = ROTL32(x[12], 16);
        x[8] += x[12]; x[4] ^= x[8]; x[4] = ROTL32(x[4], 12);
        x[0] += x[4]; x[12] ^= x[0]; x[12] = ROTL32(x[12], 8);
        x[8] += x[12]; x[4] ^= x[8]; x[4] = ROTL32(x[4], 7);

        x[1] += x[5]; x[13] ^= x[1]; x[13] = ROTL32(x[13], 16);
        x[9] += x[13]; x[5] ^= x[9]; x[5] = ROTL32(x[5], 12);
        x[1] += x[5]; x[13] ^= x[1]; x[13] = ROTL32(x[13], 8);
        x[9] += x[13]; x[5] ^= x[9]; x[5] = ROTL32(x[5], 7);

        x[2] += x[6]; x[14] ^= x[2]; x[14] = ROTL32(x[14], 16);
        x[10] += x[14]; x[6] ^= x[10]; x[6] = ROTL32(x[6], 12);
        x[2] += x[6]; x[14] ^= x[2]; x[14] = ROTL32(x[14], 8);
        x[10] += x[14]; x[6] ^= x[10]; x[6] = ROTL32(x[6], 7);

        x[3] += x[7]; x[15] ^= x[3]; x[15] = ROTL32(x[15], 16);
        x[11] += x[15]; x[7] ^= x[11]; x[7] = ROTL32(x[7], 12);
        x[3] += x[7]; x[15] ^= x[3]; x[15] = ROTL32(x[15], 8);
        x[11] += x[15]; x[7] ^= x[11]; x[7] = ROTL32(x[7], 7);

        x[0] += x[5]; x[15] ^= x[0]; x[15] = ROTL32(x[15], 16);
        x[10] += x[15]; x[5] ^= x[10]; x[5] = ROTL32(x[5], 12);
        x[0] += x[5]; x[15] ^= x[0]; x[15] = ROTL32(x[15], 8);
        x[10] += x[15]; x[5] ^= x[10]; x[5] = ROTL32(x[5], 7);

        x[1] += x[6]; x[12] ^= x[1]; x[12] = ROTL32(x[12], 16);
        x[11] += x[12]; x[6] ^= x[11]; x[6] = ROTL32(x[6], 12);
        x[1] += x[6]; x[12] ^= x[1]; x[12] = ROTL32(x[12], 8);
        x[11] += x[12]; x[6] ^= x[11]; x[6] = ROTL32(x[6], 7);

        x[2] += x[7]; x[13] ^= x[2]; x[13] = ROTL32(x[13], 16);
        x[8] += x[13]; x[7] ^= x[8]; x[7] = ROTL32(x[7], 12);
        x[2] += x[7]; x[13] ^= x[2]; x[13] = ROTL32(x[13], 8);
        x[8] += x[13]; x[7] ^= x[8]; x[7] = ROTL32(x[7], 7);

        x[3] += x[4]; x[14] ^= x[3]; x[14] = ROTL32(x[14], 16);
        x[9] += x[14]; x[4] ^= x[9]; x[4] = ROTL32(x[4], 12);
        x[3] += x[4]; x[14] ^= x[3]; x[14] = ROTL32(x[14], 8);
        x[9] += x[14]; x[4] ^= x[9]; x[4] = ROTL32(x[4], 7);
    }
    for (i = 0; i < 16; i++) {
        x[i] += st[i];
    }
    for (i = 0; i < 16; i++) {
        out[4 * i + 0] = (uint8_t)(x[i]);
        out[4 * i + 1] = (uint8_t)(x[i] >> 8);
        out[4 * i + 2] = (uint8_t)(x[i] >> 16);
        out[4 * i + 3] = (uint8_t)(x[i] >> 24);
    }
}

/* ---- ChaCha20 ----
 * Recovered lines 81-254 (the vectorised wrapper) were blank.  Reimplemented
 * from the recovered contract: key/nonce pre-split to LE u32, counter is the
 * first block index, output = input XOR keystream.
 *
 * HONEST STATUS: this is a SCALAR reference, not an SVE2 kernel.  Every
 * 64-byte block runs chacha20_block_core() on scalar uint32_t; there is not a
 * single SVE instruction on this path.  The name is historical (the file is
 * compiled -march=...+sve2, and the recovered contract named it "sve2"), but
 * the implementation is the portable core.  It is deliberately NOT wired into
 * aead_neon_ops: a scalar routine can never beat the 4-way NEON kernel, so
 * dispatching to it would only select a slower path (same reasoning as SP90
 * for aead_arm_sve2_sha256_blocks).  The SVE2 work in this file is
 * sha256_compress_sve(), below. */
void aead_arm_sve2_chacha20(uint8_t *out, const uint8_t *in, size_t len,
                            const uint32_t key[8], const uint32_t nonce[3],
                            uint32_t counter)
{
    size_t nfull = len / 64u;
    size_t rem = len % 64u;
    size_t blk = 0;

    while (nfull > 0) {
        uint32_t st[16];
        uint8_t ks[64];
        size_t i;
        chacha20_state(st, key, nonce, counter + (uint32_t)blk);
        chacha20_block_core(ks, st);
        for (i = 0; i < 64; i++) {
            out[blk * 64 + i] = (uint8_t)(in[blk * 64 + i] ^ ks[i]);
        }
        blk++;
        nfull--;
    }
    if (rem > 0) {
        uint32_t st[16];
        uint8_t ks[64];
        size_t i;
        chacha20_state(st, key, nonce, counter + (uint32_t)blk);
        chacha20_block_core(ks, st);
        for (i = 0; i < rem; i++) {
            out[blk * 64 + i] = (uint8_t)(in[blk * 64 + i] ^ ks[i]);
        }
    }
}

/* ---- SHA-256 ---- */

static const uint32_t sha256_k[64] = {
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

#define SHR32(x, n) ((x) >> (n))
#define ROR32(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha256_rounds(uint32_t st[8], const uint32_t w[64])
{
    uint32_t a = st[0], b = st[1], c = st[2], d = st[3];
    uint32_t e = st[4], f = st[5], g = st[6], h = st[7];
    unsigned i;

    for (i = 0; i < 64; i++) {
        uint32_t s1 = ROR32(e, 6) ^ ROR32(e, 11) ^ ROR32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + s1 + ch + sha256_k[i] + w[i];
        uint32_t s0 = ROR32(a, 2) ^ ROR32(a, 13) ^ ROR32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    st[0] += a;
    st[1] += b;
    st[2] += c;
    st[3] += d;
    st[4] += e;
    st[5] += f;
    st[6] += g;
    st[7] += h;
}

#if !defined(__ARM_FEATURE_SVE)
static void sha256_compress_scalar(uint32_t st[8], const uint8_t *p)
{
    uint32_t w[64];
    unsigned i;

    for (i = 0; i < 16; i++) {
        w[i] = ((uint32_t)p[4 * i + 0] << 24) | ((uint32_t)p[4 * i + 1] << 16) |
               ((uint32_t)p[4 * i + 2] << 8) | (uint32_t)p[4 * i + 3];
    }
    for (i = 16; i < 64; i++) {
        uint32_t x = w[i - 15];
        uint32_t y = w[i - 2];
        uint32_t s0 = ROR32(x, 7) ^ ROR32(x, 18) ^ SHR32(x, 3);
        uint32_t s1 = ROR32(y, 17) ^ ROR32(y, 19) ^ SHR32(y, 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    sha256_rounds(st, w);
}
#endif

#if defined(__ARM_FEATURE_SVE)

#define SVE_ROTR32(pg, x, n) svxar_n_u32((x), svdup_n_u32(0), (n))

#define SVE_SIG0(x, pg) \
    sveor_u32_x(pg, svxar_n_u32((x), SVE_ROTR32(pg, (x), 11), 7), \
                svlsr_n_u32_x(pg, (x), 3))

#define SVE_SIG1(x, pg) \
    sveor_u32_x(pg, svxar_n_u32((x), SVE_ROTR32(pg, (x), 2), 17), \
                svlsr_n_u32_x(pg, (x), 10))

static void sha256_compress_sve(uint32_t st[8], const uint8_t *p)
{
    uint32_t w[64];
    svbool_t pg2 = svwhilelt_b32_u64((uint64_t)0, (uint64_t)2);
    size_t lanes = (size_t)svcntw();
    size_t i;
    int t;

    for (i = 0; i < 16; i += lanes) {
        svbool_t pgw = svwhilelt_b32_u64((uint64_t)i, (uint64_t)16);
        svuint32_t v = svld1_u32(pgw, (const uint32_t *)(const void *)p + i);
        svst1_u32(pgw, &w[i], svrevb_u32_x(pgw, v));
    }

    for (t = 16; t < 64; t += 4) {
        svuint32_t a = svld1_u32(pg2, &w[t - 16]);
        svuint32_t b = svld1_u32(pg2, &w[t - 15]);
        svuint32_t c = svld1_u32(pg2, &w[t - 7]);
        svuint32_t d = svld1_u32(pg2, &w[t - 2]);
        svuint32_t e = svadd_u32_x(pg2,
                                   svadd_u32_x(pg2, a, SVE_SIG0(b, pg2)),
                                   svadd_u32_x(pg2, c, SVE_SIG1(d, pg2)));
        svst1_u32(pg2, &w[t], e);

        a = svld1_u32(pg2, &w[t - 14]);
        b = svld1_u32(pg2, &w[t - 13]);
        c = svld1_u32(pg2, &w[t - 5]);
        d = svld1_u32(pg2, &w[t]);
        e = svadd_u32_x(pg2,
                        svadd_u32_x(pg2, a, SVE_SIG0(b, pg2)),
                        svadd_u32_x(pg2, c, SVE_SIG1(d, pg2)));
        svst1_u32(pg2, &w[t + 2], e);
    }

    sha256_rounds(st, w);
}

#endif

void aead_arm_sve2_sha256_blocks(uint8_t state[32], const uint8_t *data,
                                 size_t nblocks)
{
    uint32_t st[8];
    unsigned i;

    for (i = 0; i < 8; i++) {
        st[i] = ((uint32_t)state[4 * i + 0] << 24) |
                ((uint32_t)state[4 * i + 1] << 16) |
                ((uint32_t)state[4 * i + 2] << 8) |
                (uint32_t)state[4 * i + 3];
    }

    while (nblocks > 0) {
#if defined(__ARM_FEATURE_SVE)
        sha256_compress_sve(st, data);
#else
        sha256_compress_scalar(st, data);
#endif
        data += 64;
        nblocks--;
    }

    for (i = 0; i < 8; i++) {
        state[4 * i + 0] = (uint8_t)((st[i] >> 24) & 0xffu);
        state[4 * i + 1] = (uint8_t)((st[i] >> 16) & 0xffu);
        state[4 * i + 2] = (uint8_t)((st[i] >> 8) & 0xffu);
        state[4 * i + 3] = (uint8_t)(st[i] & 0xffu);
    }
}

int aead_arm_sve_available(void)
{
#if defined(__linux__) && defined(__aarch64__)
    return (getauxval(AT_HWCAP) & HWCAP_SVE) != 0;
#else
    return 0;
#endif
}

int aead_arm_sve2_available(void)
{
#if defined(__linux__) && defined(__aarch64__)
    return (getauxval(AT_HWCAP2) & HWCAP2_SVE2) != 0;
#else
    return 0;
#endif
}

size_t aead_arm_sve2_chacha20_group_bytes(void)
{
#if defined(__ARM_FEATURE_SVE)
    return (size_t)svcntw() * 64u;
#else
    return 0;
#endif
}
