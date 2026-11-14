/*
 * pq_mlkem.c -- ML-KEM (FIPS-203): key generation, encapsulation and
 * decapsulation for ML-KEM-512, ML-KEM-768 and ML-KEM-1024.
 *
 * The implementation follows FIPS-203 exactly:
 *   - q = 3329, n = 256, 7-layer incomplete NTT with zeta = 17;
 *   - G = SHA3-512, H = SHA3-256, J = SHAKE256, PRF = SHAKE256,
 *     XOF = SHAKE128;
 *   - K-PKE key generation hashes d || k (the parameter-set rank as one
 *     byte), which is the final-spec domain separation added after the
 *     round-3 Kyber draft;
 *   - Encaps returns K directly (the final spec removed the extra
 *     KDF(K || H(c)) step of the round-3 draft);
 *   - Decaps re-encrypts, compares the ciphertext in constant time and
 *     selects K or J(z || c) with a mask, so an invalid ciphertext still
 *     returns AEAD_OK.
 *
 * All serialisation is byte-oriented (no native-word loads), so the code is
 * endian independent.
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_soft_internal.h"

#include <aead/aead_pq.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(_WIN32)
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#else
#  include <fcntl.h>
#  include <unistd.h>
#endif

/* ------------------------------------------------------------------ */
/* Parameters                                                          */
/* ------------------------------------------------------------------ */

#define MLKEM_N        256u
#define MLKEM_Q        3329u
#define MLKEM_MAX_K    4u
#define MLKEM_SEED     32u
#define MLKEM_SS       32u
#define MLKEM_MAX_CT   1568u

typedef struct mlkem_params {
    unsigned k;
    unsigned eta1;
    unsigned eta2;
    unsigned du;
    unsigned dv;
    size_t   pk_bytes;
    size_t   sk_bytes;
    size_t   ct_bytes;
} mlkem_params;

static const mlkem_params MLKEM_PARAMS[AEAD_PQ_KEM_COUNT] = {
    { 0u, 0u, 0u,  0u, 0u,    0u,    0u,    0u },
    { 2u, 3u, 2u, 10u, 4u,  800u, 1632u,  768u },
    { 3u, 2u, 2u, 10u, 4u, 1184u, 2400u, 1088u },
    { 4u, 2u, 2u, 11u, 5u, 1568u, 3168u, 1568u }
};

static const mlkem_params *params_of(aead_pq_kem k)
{
    unsigned idx = (unsigned)k;

    if (idx == 0u || idx >= (unsigned)AEAD_PQ_KEM_COUNT) {
        return NULL;
    }
    return &MLKEM_PARAMS[idx];
}

/* ------------------------------------------------------------------ */
/* Arithmetic modulo q                                                 */
/* ------------------------------------------------------------------ */
/*
 * The reduction is written branch-free: the comparison is turned into an
 * all-ones / all-zeros mask so the result never depends on a data-dependent
 * jump.  Both operands are always < q, so `a + b` fits in 16 bits.
 */

static uint16_t fq_add(uint16_t a, uint16_t b)
{
    uint32_t r = (uint32_t)a + (uint32_t)b;
    uint32_t ge = 0u - (r >= MLKEM_Q ? 1u : 0u);

    return (uint16_t)(((r - MLKEM_Q) & ge) | (r & ~ge));
}

static uint16_t fq_sub(uint16_t a, uint16_t b)
{
    uint32_t r = (uint32_t)a + (uint32_t)MLKEM_Q - (uint32_t)b;
    uint32_t ge = 0u - (a >= b ? 1u : 0u);

    return (uint16_t)((((uint32_t)a - (uint32_t)b) & ge) | (r & ~ge));
}

static uint16_t fq_mul(uint16_t a, uint16_t b)
{
    return (uint16_t)(((uint32_t)a * (uint32_t)b) % MLKEM_Q);
}

static void poly_add(uint16_t r[MLKEM_N], const uint16_t a[MLKEM_N])
{
    unsigned i;

    for (i = 0u; i < MLKEM_N; i++) {
        r[i] = fq_add(r[i], a[i]);
    }
}

/* ------------------------------------------------------------------ */
/* NTT (FIPS-203 algorithms 9, 10 and 11)                              */
/* ------------------------------------------------------------------ */

/* zetas[i] = 17^BitRev7(i) mod q; zetas[0] is unused by the NTT itself. */
static const uint16_t ZETAS[128] = {
       1, 1729, 2580, 3289, 2642,  630, 1897,  848,
    1062, 1919,  193,  797, 2786, 3260,  569, 1746,
     296, 2447, 1339, 1476, 3046,   56, 2240, 1333,
    1426, 2094,  535, 2882, 2393, 2879, 1974,  821,
     289,  331, 3253, 1756, 1197, 2304, 2277, 2055,
     650, 1977, 2513,  632, 2865,   33, 1320, 1915,
    2319, 1435,  807,  452, 1438, 2868, 1534, 2402,
    2647, 2617, 1481,  648, 2474, 3110, 1227,  910,
      17, 2761,  583, 2649, 1637,  723, 2288, 1100,
    1409, 2662, 3281,  233,  756, 2156, 3015, 3050,
    1703, 1651, 2789, 1789, 1847,  952, 1461, 2687,
     939, 2308, 2437, 2388,  733, 2337,  268,  641,
    1584, 2298, 2037, 3220,  375, 2549, 2090, 1645,
    1063,  319, 2773,  757, 2099,  561, 2466, 2594,
    2804, 1092,  403, 1026, 1143, 2150, 2775,  886,
    1722, 1212, 1874, 1029, 2110, 2935,  885, 2154
};

/* gammas[i] = 17^(2*BitRev7(i)+1) mod q, the base-case multiplier. */
static const uint16_t GAMMAS[128] = {
      17, 3312, 2761,  568,  583, 2746, 2649,  680,
    1637, 1692,  723, 2606, 2288, 1041, 1100, 2229,
    1409, 1920, 2662,  667, 3281,   48,  233, 3096,
     756, 2573, 2156, 1173, 3015,  314, 3050,  279,
    1703, 1626, 1651, 1678, 2789,  540, 1789, 1540,
    1847, 1482,  952, 2377, 1461, 1868, 2687,  642,
     939, 2390, 2308, 1021, 2437,  892, 2388,  941,
     733, 2596, 2337,  992,  268, 3061,  641, 2688,
    1584, 1745, 2298, 1031, 2037, 1292, 3220,  109,
     375, 2954, 2549,  780, 2090, 1239, 1645, 1684,
    1063, 2266,  319, 3010, 2773,  556,  757, 2572,
    2099, 1230,  561, 2768, 2466,  863, 2594,  735,
    2804,  525, 1092, 2237,  403, 2926, 1026, 2303,
    1143, 2186, 2150, 1179, 2775,  554,  886, 2443,
    1722, 1607, 1212, 2117, 1874, 1455, 1029, 2300,
    2110, 1219, 2935,  394,  885, 2444, 2154, 1175
};

static void ntt(uint16_t f[MLKEM_N])
{
    unsigned len;
    unsigned start;
    unsigned j;
    unsigned idx = 1u;

    for (len = 128u; len > 1u; len >>= 1) {
        for (start = 0u; start < MLKEM_N; start += 2u * len) {
            uint16_t zeta = ZETAS[idx];

            idx++;
            for (j = start; j < start + len; j++) {
                uint16_t t = fq_mul(zeta, f[j + len]);

                f[j + len] = fq_sub(f[j], t);
                f[j] = fq_add(f[j], t);
            }
        }
    }
}

static void intt(uint16_t f[MLKEM_N])
{
    unsigned len;
    unsigned start;
    unsigned j;
    unsigned idx = 127u;

    for (len = 2u; len <= 128u; len <<= 1) {
        for (start = 0u; start < MLKEM_N; start += 2u * len) {
            uint16_t zeta = ZETAS[idx];

            idx--;
            for (j = start; j < start + len; j++) {
                uint16_t t = f[j];

                f[j] = fq_add(t, f[j + len]);
                f[j + len] = fq_mul(zeta, fq_sub(f[j + len], t));
            }
        }
    }
    for (j = 0u; j < MLKEM_N; j++) {
        f[j] = fq_mul(f[j], 3303u);   /* 128^-1 mod q */
    }
}

/* h = f * g in the NTT domain (FIPS-203 algorithm 11). */
static void poly_mul_ntt(uint16_t h[MLKEM_N],
                         const uint16_t f[MLKEM_N],
                         const uint16_t g[MLKEM_N])
{
    unsigned i;

    for (i = 0u; i < 128u; i++) {
        uint16_t a0 = f[2u * i];
        uint16_t a1 = f[2u * i + 1u];
        uint16_t b0 = g[2u * i];
        uint16_t b1 = g[2u * i + 1u];
        uint16_t zeta = GAMMAS[i];

        h[2u * i] = fq_add(fq_mul(a0, b0),
                           fq_mul(fq_mul(a1, b1), zeta));
        h[2u * i + 1u] = fq_add(fq_mul(a0, b1), fq_mul(a1, b0));
    }
}

/* ------------------------------------------------------------------ */
/* Encoding, compression and sampling                                  */
/* ------------------------------------------------------------------ */

/* ByteEncode_d (FIPS-203 algorithm 5): d bits per coefficient, little-endian
 * bit order, 256*d bits in total. */
static void poly_encode(uint8_t *out, const uint16_t f[MLKEM_N], unsigned d)
{
    uint32_t acc = 0u;
    unsigned bits = 0u;
    unsigned i;
    size_t pos = 0u;
    uint32_t mask = (1u << d) - 1u;

    for (i = 0u; i < MLKEM_N; i++) {
        acc |= ((uint32_t)f[i] & mask) << bits;
        bits += d;
        while (bits >= 8u) {
            out[pos] = (uint8_t)acc;
            pos++;
            acc >>= 8;
            bits -= 8u;
        }
    }
}

/* ByteDecode_d (FIPS-203 algorithm 6). */
static void poly_decode(uint16_t f[MLKEM_N], const uint8_t *in, unsigned d)
{
    uint32_t acc = 0u;
    unsigned bits = 0u;
    unsigned i;
    size_t pos = 0u;
    uint32_t mask = (1u << d) - 1u;

    for (i = 0u; i < MLKEM_N; i++) {
        while (bits < d) {
            acc |= (uint32_t)in[pos] << bits;
            pos++;
            bits += 8u;
        }
        f[i] = (uint16_t)(acc & mask);
        acc >>= d;
        bits -= d;
    }
}

/* Compress_d(x) = round(2^d / q * x) mod 2^d.  q is odd, so a tie is
 * impossible; adding floor(q/2) realizes round-to-nearest exactly. */
static uint16_t compress_coeff(uint16_t x, unsigned d)
{
    uint32_t t = (((uint32_t)x << d) + (MLKEM_Q / 2u)) / MLKEM_Q;

    return (uint16_t)(t & ((1u << d) - 1u));
}

/* Decompress_d(y) = round(q / 2^d * y). */
static uint16_t decompress_coeff(uint16_t y, unsigned d)
{
    return (uint16_t)(((uint32_t)y * MLKEM_Q + (1u << (d - 1u))) >> d);
}

static void poly_compress_encode(uint8_t *out, const uint16_t f[MLKEM_N],
                                 unsigned d)
{
    uint16_t t[MLKEM_N];
    unsigned i;

    for (i = 0u; i < MLKEM_N; i++) {
        t[i] = compress_coeff(f[i], d);
    }
    poly_encode(out, t, d);
    aead_secure_zero(t, sizeof(t));
}

static void poly_decode_decompress(uint16_t f[MLKEM_N], const uint8_t *in,
                                   unsigned d)
{
    unsigned i;

    poly_decode(f, in, d);
    for (i = 0u; i < MLKEM_N; i++) {
        f[i] = decompress_coeff(f[i], d);
    }
}

/* PRF_eta(s, b) = SHAKE256(s || b, 64*eta). */
static void prf(uint8_t *out, size_t out_len, const uint8_t seed[MLKEM_SEED],
                uint8_t nonce)
{
    uint8_t in[MLKEM_SEED + 1u];

    memcpy(in, seed, MLKEM_SEED);
    in[MLKEM_SEED] = nonce;
    aead_pq_shake256(out, out_len, in, sizeof(in));
    aead_secure_zero(in, sizeof(in));
}

static unsigned bit_at(const uint8_t *buf, unsigned idx)
{
    return ((unsigned)buf[idx >> 3] >> (idx & 7u)) & 1u;
}

/* Centered binomial distribution, FIPS-203 algorithm 8. */
static void poly_cbd(uint16_t f[MLKEM_N], const uint8_t *buf, unsigned eta)
{
    unsigned j;

    for (j = 0u; j < MLKEM_N; j++) {
        unsigned pos = 2u * eta * j;
        unsigned a = 0u;
        unsigned b = 0u;
        unsigned i;

        for (i = 0u; i < eta; i++) {
            a += bit_at(buf, pos + i);
            b += bit_at(buf, pos + eta + i);
        }
        {
            uint32_t ge = 0u - (a >= b ? 1u : 0u);

            f[j] = (uint16_t)(((a - b) & ge) |
                              ((a + MLKEM_Q - b) & ~ge));
        }
    }
}

static void poly_getnoise(uint16_t f[MLKEM_N], const uint8_t seed[MLKEM_SEED],
                          uint8_t nonce, unsigned eta)
{
    uint8_t buf[64u * 3u];

    prf(buf, 64u * (size_t)eta, seed, nonce);
    poly_cbd(f, buf, eta);
    aead_secure_zero(buf, sizeof(buf));
}

/* SampleNTT: XOF(rho || b0 || b1), rejection-sample 12-bit values < q. */
static void poly_sample_ntt(uint16_t f[MLKEM_N], const uint8_t rho[MLKEM_SEED],
                            uint8_t b0, uint8_t b1)
{
    aead_pq_sponge sp;
    uint8_t in[MLKEM_SEED + 2u];
    unsigned ctr = 0u;

    memcpy(in, rho, MLKEM_SEED);
    in[MLKEM_SEED] = b0;
    in[MLKEM_SEED + 1u] = b1;
    aead_pq_sponge_init(&sp, 168u, 0x1fu);
    aead_pq_sponge_absorb(&sp, in, sizeof(in));
    aead_pq_sponge_finalize(&sp);

    while (ctr < MLKEM_N) {
        uint8_t buf[168];
        unsigned i;

        aead_pq_sponge_squeeze(&sp, buf, sizeof(buf));
        for (i = 0u; i < sizeof(buf); i += 3u) {
            uint16_t d1 = (uint16_t)((uint16_t)buf[i] |
                ((uint16_t)(buf[i + 1u] & 0x0fu) << 8));
            uint16_t d2 = (uint16_t)((uint16_t)(buf[i + 1u] >> 4) |
                ((uint16_t)buf[i + 2u] << 4));

            if (ctr < MLKEM_N && d1 < MLKEM_Q) {
                f[ctr] = d1;
                ctr++;
            }
            if (ctr < MLKEM_N && d2 < MLKEM_Q) {
                f[ctr] = d2;
                ctr++;
            }
        }
        aead_secure_zero(buf, sizeof(buf));
    }
    aead_pq_sponge_clear(&sp);
    aead_secure_zero(in, sizeof(in));
}

/* ------------------------------------------------------------------ */
/* K-PKE (FIPS-203 algorithms 13, 14 and 15)                           */
/* ------------------------------------------------------------------ */

static void kpke_keygen(const mlkem_params *p, const uint8_t d[MLKEM_SEED],
                        const uint8_t z[MLKEM_SEED],
                        uint8_t *ek, uint8_t *dk)
{
    uint8_t gin[MLKEM_SEED + 1u];
    uint8_t seed[64];
    const uint8_t *rho;
    const uint8_t *sigma;
    uint16_t a[MLKEM_MAX_K][MLKEM_MAX_K][MLKEM_N];
    uint16_t s[MLKEM_MAX_K][MLKEM_N];
    uint16_t e[MLKEM_MAX_K][MLKEM_N];
    uint16_t shat[MLKEM_MAX_K][MLKEM_N];
    uint16_t that[MLKEM_MAX_K][MLKEM_N];
    uint16_t tmp[MLKEM_N];
    unsigned i;
    unsigned j;
    size_t ek_off = 384u * (size_t)p->k;
    size_t dk_off = 768u * (size_t)p->k;

    memcpy(gin, d, MLKEM_SEED);
    gin[MLKEM_SEED] = (uint8_t)p->k;
    aead_pq_sha3_512(seed, gin, sizeof(gin));
    rho = seed;
    sigma = seed + MLKEM_SEED;

    for (i = 0u; i < p->k; i++) {
        for (j = 0u; j < p->k; j++) {
            poly_sample_ntt(a[i][j], rho, (uint8_t)j, (uint8_t)i);
        }
    }
    for (i = 0u; i < p->k; i++) {
        poly_getnoise(s[i], sigma, (uint8_t)i, p->eta1);
        poly_getnoise(e[i], sigma, (uint8_t)(p->k + i), p->eta1);
        ntt(s[i]);
        ntt(e[i]);
        memcpy(shat[i], s[i], sizeof(shat[i]));
    }
    for (i = 0u; i < p->k; i++) {
        memcpy(that[i], e[i], sizeof(that[i]));
        for (j = 0u; j < p->k; j++) {
            poly_mul_ntt(tmp, a[i][j], shat[j]);
            poly_add(that[i], tmp);
        }
    }

    for (i = 0u; i < p->k; i++) {
        poly_encode(dk + 384u * (size_t)i, shat[i], 12u);
        poly_encode(ek + 384u * (size_t)i, that[i], 12u);
    }
    memcpy(ek + ek_off, rho, MLKEM_SEED);

    memcpy(dk + ek_off, ek, p->pk_bytes);
    aead_pq_sha3_256(dk + ek_off + p->pk_bytes, ek, p->pk_bytes);
    memcpy(dk + dk_off + 64u, z, MLKEM_SEED);

    aead_secure_zero(seed, sizeof(seed));
    aead_secure_zero(gin, sizeof(gin));
    aead_secure_zero(a, sizeof(a));
    aead_secure_zero(s, sizeof(s));
    aead_secure_zero(e, sizeof(e));
    aead_secure_zero(shat, sizeof(shat));
    aead_secure_zero(that, sizeof(that));
    aead_secure_zero(tmp, sizeof(tmp));
}

static void kpke_encrypt(const mlkem_params *p, const uint8_t *ek,
                         const uint8_t m[MLKEM_SEED],
                         const uint8_t r[MLKEM_SEED], uint8_t *ct)
{
    const uint8_t *rho = ek + 384u * (size_t)p->k;
    uint16_t that[MLKEM_MAX_K][MLKEM_N];
    uint16_t a[MLKEM_N];
    uint16_t y[MLKEM_MAX_K][MLKEM_N];
    uint16_t e1[MLKEM_MAX_K][MLKEM_N];
    uint16_t u[MLKEM_MAX_K][MLKEM_N];
    uint16_t v[MLKEM_N];
    uint16_t e2[MLKEM_N];
    uint16_t tmp[MLKEM_N];
    unsigned i;
    unsigned j;
    size_t c1_len = 32u * (size_t)p->k * p->du;
    size_t c2_off = c1_len;

    for (i = 0u; i < p->k; i++) {
        poly_decode(that[i], ek + 384u * (size_t)i, 12u);
    }
    for (i = 0u; i < p->k; i++) {
        poly_getnoise(y[i], r, (uint8_t)i, p->eta1);
        ntt(y[i]);
    }
    for (i = 0u; i < p->k; i++) {
        poly_getnoise(e1[i], r, (uint8_t)(p->k + i), p->eta2);
    }
    poly_getnoise(e2, r, (uint8_t)(2u * p->k), p->eta2);

    /* u_i = INTT(sum_j A[j][i] * y_j) + e1_i, and A[j][i] is generated as
     * XOF(rho || i || j) because A[i][j] = XOF(rho || j || i). */
    for (i = 0u; i < p->k; i++) {
        memset(u[i], 0, sizeof(u[i]));
        for (j = 0u; j < p->k; j++) {
            poly_sample_ntt(a, rho, (uint8_t)i, (uint8_t)j);
            poly_mul_ntt(tmp, a, y[j]);
            poly_add(u[i], tmp);
        }
        intt(u[i]);
        poly_add(u[i], e1[i]);
    }

    memset(v, 0, sizeof(v));
    for (i = 0u; i < p->k; i++) {
        poly_mul_ntt(tmp, that[i], y[i]);
        poly_add(v, tmp);
    }
    intt(v);
    poly_add(v, e2);
    for (i = 0u; i < MLKEM_N; i++) {
        uint16_t bit = (uint16_t)(((unsigned)m[i >> 3] >> (i & 7u)) & 1u);

        v[i] = fq_add(v[i], decompress_coeff(bit, 1u));
    }

    for (i = 0u; i < p->k; i++) {
        poly_compress_encode(ct + 32u * (size_t)p->du * i, u[i], p->du);
    }
    poly_compress_encode(ct + c2_off, v, p->dv);

    aead_secure_zero(that, sizeof(that));
    aead_secure_zero(a, sizeof(a));
    aead_secure_zero(y, sizeof(y));
    aead_secure_zero(e1, sizeof(e1));
    aead_secure_zero(u, sizeof(u));
    aead_secure_zero(v, sizeof(v));
    aead_secure_zero(e2, sizeof(e2));
    aead_secure_zero(tmp, sizeof(tmp));
}

static void kpke_decrypt(const mlkem_params *p, const uint8_t *dk,
                         const uint8_t *ct, uint8_t m[MLKEM_SEED])
{
    uint16_t u[MLKEM_MAX_K][MLKEM_N];
    uint16_t s[MLKEM_MAX_K][MLKEM_N];
    uint16_t v[MLKEM_N];
    uint16_t w[MLKEM_N];
    uint16_t tmp[MLKEM_N];
    size_t c1_len = 32u * (size_t)p->k * p->du;
    unsigned i;

    for (i = 0u; i < p->k; i++) {
        poly_decode(s[i], dk + 384u * (size_t)i, 12u);
        poly_decode_decompress(u[i], ct + 32u * (size_t)p->du * i, p->du);
        ntt(u[i]);
    }
    poly_decode_decompress(v, ct + c1_len, p->dv);

    memset(w, 0, sizeof(w));
    for (i = 0u; i < p->k; i++) {
        poly_mul_ntt(tmp, s[i], u[i]);
        poly_add(w, tmp);
    }
    intt(w);
    for (i = 0u; i < MLKEM_N; i++) {
        w[i] = fq_sub(v[i], w[i]);
    }

    memset(m, 0, MLKEM_SEED);
    for (i = 0u; i < MLKEM_N; i++) {
        unsigned bit = compress_coeff(w[i], 1u);

        m[i >> 3] = (uint8_t)(m[i >> 3] | (uint8_t)(bit << (i & 7u)));
    }

    aead_secure_zero(u, sizeof(u));
    aead_secure_zero(s, sizeof(s));
    aead_secure_zero(v, sizeof(v));
    aead_secure_zero(w, sizeof(w));
    aead_secure_zero(tmp, sizeof(tmp));
}

/* ------------------------------------------------------------------ */
/* ML-KEM (FIPS-203 algorithms 16, 17 and 18)                          */
/* ------------------------------------------------------------------ */

static void kem_keygen(const mlkem_params *p, const uint8_t d[MLKEM_SEED],
                       const uint8_t z[MLKEM_SEED],
                       uint8_t *pk, uint8_t *sk)
{
    kpke_keygen(p, d, z, pk, sk);
}

static void kem_encaps(const mlkem_params *p, const uint8_t *ek,
                       const uint8_t m[MLKEM_SEED], uint8_t *ct,
                       uint8_t ss[MLKEM_SS])
{
    uint8_t h[32];
    uint8_t gin[64];
    uint8_t kr[64];

    aead_pq_sha3_256(h, ek, p->pk_bytes);
    memcpy(gin, m, MLKEM_SEED);
    memcpy(gin + MLKEM_SEED, h, sizeof(h));
    aead_pq_sha3_512(kr, gin, sizeof(gin));

    memcpy(ss, kr, MLKEM_SS);
    kpke_encrypt(p, ek, m, kr + MLKEM_SEED, ct);

    aead_secure_zero(h, sizeof(h));
    aead_secure_zero(gin, sizeof(gin));
    aead_secure_zero(kr, sizeof(kr));
}

static void kem_decaps(const mlkem_params *p, const uint8_t *ct,
                       const uint8_t *sk, uint8_t ss[MLKEM_SS])
{
    size_t ek_off = 384u * (size_t)p->k;
    const uint8_t *ek = sk + ek_off;
    const uint8_t *z = sk + 768u * (size_t)p->k + 64u;
    uint8_t m2[MLKEM_SEED];
    uint8_t h[32];
    uint8_t gin[64];
    uint8_t kr[64];
    uint8_t kbar[MLKEM_SS];
    uint8_t c2[MLKEM_MAX_CT];
    uint8_t zin[MLKEM_SEED + MLKEM_MAX_CT];
    uint32_t neq;
    uint32_t mask;
    unsigned i;

    kpke_decrypt(p, sk, ct, m2);

    aead_pq_sha3_256(h, ek, p->pk_bytes);
    memcpy(gin, m2, MLKEM_SEED);
    memcpy(gin + MLKEM_SEED, h, sizeof(h));
    aead_pq_sha3_512(kr, gin, sizeof(gin));

    kpke_encrypt(p, ek, m2, kr + MLKEM_SEED, c2);

    memcpy(zin, z, MLKEM_SEED);
    memcpy(zin + MLKEM_SEED, ct, p->ct_bytes);
    aead_pq_shake256(kbar, MLKEM_SS, zin, MLKEM_SEED + p->ct_bytes);

    neq = (uint32_t)aead_ct_memcmp(c2, ct, p->ct_bytes);
    mask = 0u - neq;   /* 0 when equal, all ones when different */
    for (i = 0u; i < MLKEM_SS; i++) {
        ss[i] = (uint8_t)(((uint32_t)kr[i] & ~mask) |
                          ((uint32_t)kbar[i] & mask));
    }

    aead_secure_zero(m2, sizeof(m2));
    aead_secure_zero(h, sizeof(h));
    aead_secure_zero(gin, sizeof(gin));
    aead_secure_zero(kr, sizeof(kr));
    aead_secure_zero(kbar, sizeof(kbar));
    aead_secure_zero(c2, sizeof(c2));
    aead_secure_zero(zin, sizeof(zin));
}

/* ------------------------------------------------------------------ */
/* CSPRNG hook                                                         */
/* ------------------------------------------------------------------ */

#if defined(_WIN32)
typedef BOOLEAN (WINAPI *rtl_gen_random_fn)(PVOID, ULONG);

static aead_status os_random(uint8_t *buf, size_t len)
{
    HMODULE lib;
    rtl_gen_random_fn fn;
    aead_status st = AEAD_ERR_NOT_SUPPORTED;

    if (len > (size_t)0xffffffffu) {
        return AEAD_ERR_INVALID_ARG;
    }
    lib = LoadLibraryA("advapi32.dll");
    if (lib == NULL) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    fn = (rtl_gen_random_fn)(void (*)(void))GetProcAddress(lib,
                                                           "SystemFunction036");
    if (fn != NULL && fn(buf, (ULONG)len) != 0) {
        st = AEAD_OK;
    }
    FreeLibrary(lib);
    return st;
}
#else
static aead_status os_random(uint8_t *buf, size_t len)
{
    int fd;
    size_t done = 0u;

    fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    while (done < len) {
        ssize_t n = read(fd, buf + done, len - done);

        if (n <= 0) {
            (void)close(fd);
            return AEAD_ERR_NOT_SUPPORTED;
        }
        done += (size_t)n;
    }
    (void)close(fd);
    return AEAD_OK;
}
#endif

static aead_pq_rng_fn g_pq_rng = NULL;

void aead_pq_set_rng(aead_pq_rng_fn fn)
{
    g_pq_rng = fn;
}

static aead_status random_bytes(uint8_t *out, size_t len)
{
    if (g_pq_rng != NULL) {
        return g_pq_rng(out, len);
    }
    return os_random(out, len);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

size_t aead_pq_kem_public_key_bytes(aead_pq_kem k)
{
    const mlkem_params *p = params_of(k);

    return p == NULL ? 0u : p->pk_bytes;
}

size_t aead_pq_kem_secret_key_bytes(aead_pq_kem k)
{
    const mlkem_params *p = params_of(k);

    return p == NULL ? 0u : p->sk_bytes;
}

size_t aead_pq_kem_ciphertext_bytes(aead_pq_kem k)
{
    const mlkem_params *p = params_of(k);

    return p == NULL ? 0u : p->ct_bytes;
}

size_t aead_pq_kem_shared_secret_bytes(aead_pq_kem k)
{
    return params_of(k) == NULL ? 0u : (size_t)MLKEM_SS;
}

const char *aead_pq_kem_name(aead_pq_kem k)
{
    switch (k) {
    case AEAD_PQ_KEM_MLKEM_512:  return "ML-KEM-512";
    case AEAD_PQ_KEM_MLKEM_768:  return "ML-KEM-768";
    case AEAD_PQ_KEM_MLKEM_1024: return "ML-KEM-1024";
    default:                     return "none";
    }
}

aead_status aead_pq_mlkem_keygen_derand(aead_pq_kem k,
                                        const uint8_t d[32],
                                        const uint8_t z[32],
                                        uint8_t *pk, size_t pk_cap,
                                        uint8_t *sk, size_t sk_cap)
{
    const mlkem_params *p = params_of(k);

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (d == NULL || z == NULL || pk == NULL || sk == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (pk_cap < p->pk_bytes || sk_cap < p->sk_bytes) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    kem_keygen(p, d, z, pk, sk);
    return AEAD_OK;
}

aead_status aead_pq_mlkem_keygen(aead_pq_kem k,
                                 uint8_t *pk, size_t pk_cap,
                                 uint8_t *sk, size_t sk_cap)
{
    const mlkem_params *p = params_of(k);
    uint8_t seed[64];
    aead_status st;

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (pk == NULL || sk == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (pk_cap < p->pk_bytes || sk_cap < p->sk_bytes) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    st = random_bytes(seed, sizeof(seed));
    if (st != AEAD_OK) {
        aead_secure_zero(seed, sizeof(seed));
        return st;
    }
    kem_keygen(p, seed, seed + 32, pk, sk);
    aead_secure_zero(seed, sizeof(seed));
    return AEAD_OK;
}

aead_status aead_pq_mlkem_encaps_derand(aead_pq_kem k,
                                        const uint8_t *pk, size_t pk_len,
                                        const uint8_t m[32],
                                        uint8_t *ct, size_t ct_cap,
                                        uint8_t ss[32])
{
    const mlkem_params *p = params_of(k);

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (pk == NULL || m == NULL || ct == NULL || ss == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (pk_len != p->pk_bytes) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (ct_cap < p->ct_bytes) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    kem_encaps(p, pk, m, ct, ss);
    return AEAD_OK;
}

aead_status aead_pq_mlkem_encaps(aead_pq_kem k,
                                 const uint8_t *pk, size_t pk_len,
                                 uint8_t *ct, size_t ct_cap,
                                 uint8_t ss[32])
{
    const mlkem_params *p = params_of(k);
    uint8_t m[MLKEM_SEED];
    aead_status st;

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (pk == NULL || ct == NULL || ss == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (pk_len != p->pk_bytes) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (ct_cap < p->ct_bytes) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    st = random_bytes(m, sizeof(m));
    if (st != AEAD_OK) {
        aead_secure_zero(m, sizeof(m));
        return st;
    }
    kem_encaps(p, pk, m, ct, ss);
    aead_secure_zero(m, sizeof(m));
    return AEAD_OK;
}

aead_status aead_pq_mlkem_decaps(aead_pq_kem k,
                                 const uint8_t *ct, size_t ct_len,
                                 const uint8_t *sk, size_t sk_len,
                                 uint8_t ss[32])
{
    const mlkem_params *p = params_of(k);

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (ct == NULL || sk == NULL || ss == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (ct_len != p->ct_bytes || sk_len != p->sk_bytes) {
        return AEAD_ERR_INVALID_ARG;
    }
    kem_decaps(p, ct, sk, ss);
    return AEAD_OK;
}
