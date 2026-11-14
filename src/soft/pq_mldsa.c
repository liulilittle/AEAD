/*
 * pq_mldsa.c -- ML-DSA (FIPS-204): key generation, signing and verification
 * for ML-DSA-44, ML-DSA-65 and ML-DSA-87.
 *
 * The implementation follows FIPS-204 exactly:
 *   - q = 8380417, n = 256, zeta = 1753, complete 8-layer NTT in Montgomery
 *     form (the ML-KEM NTT is a different, incomplete 7-layer transform and
 *     is deliberately not reused);
 *   - H = SHAKE256, G = SHAKE128; the same pq_keccak sponge is reused;
 *   - KeyGen hashes xi || k || l (the final-spec domain separation);
 *   - BitPack stores b - w, so signed polynomials are encoded with a bias;
 *   - the pure variant formats M' = 0 || |ctx| || ctx || M (FIPS-204 final,
 *     not the round-3 CRH(tr || M) construction);
 *   - pre-hash (HashML-DSA) formats 1 || |ctx| || ctx || OID || PH(M);
 *   - the rejection loop is bounded (Appendix C allows an error after a
 *     finite number of iterations) so a broken caller cannot hang a thread.
 *
 * Signing is not constant time: the number of rejection-loop iterations
 * depends on secret values, which is a documented property of Dilithium.
 * Verification is constant time with respect to the private key (it has none):
 * the early exits depend only on the signature and the public key, and the
 * final challenge comparison uses aead_ct_memcmp.  Every invalid signature
 * returns AEAD_ERR_AUTH_FAILED, never a structural error.
 *
 * The SHA-2 functions used by HashML-DSA are local to this file on purpose:
 * it keeps the PQ signature module independent of the digest dispatch layer,
 * so the cross-endian gate can link pq_mldsa.c + pq_keccak.c on its own.
 *
 * All serialisation is byte-oriented, so the code is endian independent.
 *
 * Copyright waived (CC0-1.0).
 */

#include "../core/aead_soft_internal.h"

#include <aead/aead_pq_sig.h>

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
/* Parameters (FIPS-204 Table 1 and Table 2)                           */
/* ------------------------------------------------------------------ */

#define MLDSA_N             256u
#define MLDSA_Q             8380417
#define MLDSA_D             13u
#define MLDSA_QINV          58728449
#define MLDSA_MAX_K         8u
#define MLDSA_MAX_L         7u
#define MLDSA_MAX_CTILDE    64u
#define MLDSA_MAX_ITER      1000u

typedef struct mldsa_params {
    unsigned k;
    unsigned l;
    unsigned eta;
    unsigned tau;
    int32_t  beta;
    int32_t  gamma1;
    int32_t  gamma2;
    unsigned omega;
    unsigned lambda;
    unsigned ctilde_bytes;
    unsigned eta_bits;      /* bitlen(2 * eta)                  */
    unsigned z_bits;        /* bitlen(2 * gamma1 - 1)           */
    unsigned w1_bits;       /* bitlen((q - 1) / (2 * gamma2))   */
    size_t   pk_bytes;
    size_t   sk_bytes;
    size_t   sig_bytes;
} mldsa_params;

static const mldsa_params MLDSA_PARAMS[AEAD_PQ_SIG_COUNT] = {
    { 0u, 0u, 0u, 0u,   0,        0,        0,       0u,   0u,
      0u, 0u, 0u, 0u,    0u,       0u,       0u },
    /* ML-DSA-44: k=4 l=4 eta=2 tau=39 beta=78 gamma1=2^17
     * gamma2=(q-1)/88 omega=80 lambda=128 */
    { 4u, 4u, 2u, 39u,  78,    1 << 17, (MLDSA_Q - 1) / 88, 80u, 128u,
      32u, 3u, 18u, 6u, 1312u,  2560u,  2420u },
    /* ML-DSA-65: k=6 l=5 eta=4 tau=49 beta=196 gamma1=2^19
     * gamma2=(q-1)/32 omega=55 lambda=192 */
    { 6u, 5u, 4u, 49u,  196,   1 << 19, (MLDSA_Q - 1) / 32, 55u, 192u,
      48u, 4u, 20u, 4u, 1952u,  4032u,  3309u },
    /* ML-DSA-87: k=8 l=7 eta=2 tau=60 beta=120 gamma1=2^19
     * gamma2=(q-1)/32 omega=75 lambda=256 */
    { 8u, 7u, 2u, 60u,  120,   1 << 19, (MLDSA_Q - 1) / 32, 75u, 256u,
      64u, 3u, 20u, 4u, 2592u,  4896u,  4627u }
};

static const mldsa_params *params_of(aead_pq_sig_alg a)
{
    unsigned idx = (unsigned)a;

    if (idx == 0u || idx >= (unsigned)AEAD_PQ_SIG_COUNT) {
        return NULL;
    }
    return &MLDSA_PARAMS[idx];
}

/* ------------------------------------------------------------------ */
/* Polynomial types                                                    */
/* ------------------------------------------------------------------ */

typedef struct mldsa_poly {
    int32_t c[MLDSA_N];
} mldsa_poly;

typedef struct mldsa_vec_k {
    mldsa_poly v[MLDSA_MAX_K];
} mldsa_vec_k;

typedef struct mldsa_vec_l {
    mldsa_poly v[MLDSA_MAX_L];
} mldsa_vec_l;

typedef struct mldsa_mat {
    mldsa_poly v[MLDSA_MAX_K][MLDSA_MAX_L];
} mldsa_mat;

/* ------------------------------------------------------------------ */
/* Arithmetic modulo q                                                 */
/* ------------------------------------------------------------------ */

/* zetas[m] = mont^2 * zeta^BitRev8(m) mod q, in signed representation.
 * Generated from the table in FIPS-204 Appendix B; entry 0 is unused. */
static const int32_t MLDSA_ZETAS[256] = {
    0, 25847, -2608894, -518909, 237124, -777960, -876248, 466468,
    1826347, 2353451, -359251, -2091905, 3119733, -2884855, 3111497, 2680103,
    2725464, 1024112, -1079900, 3585928, -549488, -1119584, 2619752, -2108549,
    -2118186, -3859737, -1399561, -3277672, 1757237, -19422, 4010497, 280005,
    2706023, 95776, 3077325, 3530437, -1661693, -3592148, -2537516, 3915439,
    -3861115, -3043716, 3574422, -2867647, 3539968, -300467, 2348700, -539299,
    -1699267, -1643818, 3505694, -3821735, 3507263, -2140649, -1600420, 3699596,
    811944, 531354, 954230, 3881043, 3900724, -2556880, 2071892, -2797779,
    -3930395, -1528703, -3677745, -3041255, -1452451, 3475950, 2176455, -1585221,
    -1257611, 1939314, -4083598, -1000202, -3190144, -3157330, -3632928, 126922,
    3412210, -983419, 2147896, 2715295, -2967645, -3693493, -411027, -2477047,
    -671102, -1228525, -22981, -1308169, -381987, 1349076, 1852771, -1430430,
    -3343383, 264944, 508951, 3097992, 44288, -1100098, 904516, 3958618,
    -3724342, -8578, 1653064, -3249728, 2389356, -210977, 759969, -1316856,
    189548, -3553272, 3159746, -1851402, -2409325, -177440, 1315589, 1341330,
    1285669, -1584928, -812732, -1439742, -3019102, -3881060, -3628969, 3839961,
    2091667, 3407706, 2316500, 3817976, -3342478, 2244091, -2446433, -3562462,
    266997, 2434439, -1235728, 3513181, -3520352, -3759364, -1197226, -3193378,
    900702, 1859098, 909542, 819034, 495491, -1613174, -43260, -522500,
    -655327, -3122442, 2031748, 3207046, -3556995, -525098, -768622, -3595838,
    342297, 286988, -2437823, 4108315, 3437287, -3342277, 1735879, 203044,
    2842341, 2691481, -2590150, 1265009, 4055324, 1247620, 2486353, 1595974,
    -3767016, 1250494, 2635921, -3548272, -2994039, 1869119, 1903435, -1050970,
    -1333058, 1237275, -3318210, -1430225, -451100, 1312455, 3306115, -1962642,
    -1279661, 1917081, -2546312, -1374803, 1500165, 777191, 2235880, 3406031,
    -542412, -2831860, -1671176, -1846953, -2584293, -3724270, 594136, -3776993,
    -2013608, 2432395, 2454455, -164721, 1957272, 3369112, 185531, -1207385,
    -3183426, 162844, 1616392, 3014001, 810149, 1652634, -3694233, -1799107,
    -3038916, 3523897, 3866901, 269760, 2213111, -975884, 1717735, 472078,
    -426683, 1723600, -1803090, 1910376, -1667432, -1104333, -260646, -3833893,
    -2939036, -2235985, -420899, -2286327, 183443, -976891, 1612842, -3545687,
    -554416, 3919660, -48306, -1362209, 3937738, 1400424, -846154, 1976782
};

/* mont^2 / 256 mod q, the final scaling of the inverse NTT. */
#define MLDSA_F    41978

/*
 * The Montgomery reduction is written with an unsigned shift: the value
 * (a - t*q) is divisible by 2^32, so a logical shift of the two's-complement
 * representation yields exactly the same bits as an arithmetic shift and
 * avoids relying on implementation-defined signed right shifts.
 */
static int32_t montgomery_reduce(int64_t a)
{
    int32_t t = (int32_t)((uint64_t)a * (uint64_t)MLDSA_QINV);
    uint64_t u = (uint64_t)(a - (int64_t)t * (int64_t)MLDSA_Q);

    return (int32_t)(u >> 32);
}

/* Reduce a small multiple of q to (-q, q).  Inputs stay below 2^30 in every
 * call site (a forward NTT result is the only larger value and is never fed
 * to this function directly). */
static int32_t reduce32(int32_t a)
{
    int32_t t = (a + (1 << 22)) >> 23;

    return a - t * MLDSA_Q;
}

static int32_t caddq(int32_t a)
{
    return a + ((a >> 31) & MLDSA_Q);
}

static int32_t freeze(int32_t a)
{
    return caddq(reduce32(a));
}

/* ------------------------------------------------------------------ */
/* NTT (FIPS-204 Algorithms 41 and 42)                                 */
/* ------------------------------------------------------------------ */

static void poly_ntt(mldsa_poly *a)
{
    unsigned len;
    unsigned start;
    unsigned j;
    unsigned m = 0u;

    for (len = 128u; len > 0u; len >>= 1) {
        for (start = 0u; start < MLDSA_N; start += 2u * len) {
            int32_t zeta = MLDSA_ZETAS[++m];

            for (j = start; j < start + len; j++) {
                int32_t t = montgomery_reduce((int64_t)zeta * a->c[j + len]);

                a->c[j + len] = a->c[j] - t;
                a->c[j] = a->c[j] + t;
            }
        }
    }
}

static void poly_invntt(mldsa_poly *a)
{
    unsigned len;
    unsigned start;
    unsigned j;
    unsigned m = 256u;

    for (len = 1u; len < MLDSA_N; len <<= 1) {
        for (start = 0u; start < MLDSA_N; start += 2u * len) {
            int32_t zeta = -MLDSA_ZETAS[--m];

            for (j = start; j < start + len; j++) {
                int32_t t = a->c[j];

                a->c[j] = t + a->c[j + len];
                a->c[j + len] = t - a->c[j + len];
                a->c[j + len] =
                    montgomery_reduce((int64_t)zeta * a->c[j + len]);
            }
        }
    }
    for (j = 0u; j < MLDSA_N; j++) {
        a->c[j] = montgomery_reduce((int64_t)MLDSA_F * a->c[j]);
    }
}

static void poly_pointwise(mldsa_poly *r, const mldsa_poly *a,
                           const mldsa_poly *b)
{
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        r->c[i] = montgomery_reduce((int64_t)a->c[i] * b->c[i]);
    }
}

static void poly_add(mldsa_poly *r, const mldsa_poly *a)
{
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        r->c[i] += a->c[i];
    }
}

static void poly_sub(mldsa_poly *r, const mldsa_poly *a)
{
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        r->c[i] -= a->c[i];
    }
}

static void poly_reduce(mldsa_poly *a)
{
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        a->c[i] = reduce32(a->c[i]);
    }
}

static void poly_caddq(mldsa_poly *a)
{
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        a->c[i] = caddq(a->c[i]);
    }
}

/*
 * Returns 1 when any coefficient has absolute value >= bound.  The scan is
 * branch-free apart from the loop counter and accumulates the result, so the
 * verification path does not leak the position of the first offending
 * coefficient through timing.
 */
static int poly_chknorm(const mldsa_poly *a, int32_t bound)
{
    int32_t bad = 0;
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        int32_t t = a->c[i] >> 31;
        int32_t v = a->c[i] - (t & (2 * a->c[i]));

        bad |= (v >= bound) ? 1 : 0;
    }
    return bad;
}

/* `v` points at the first element of an array of `count` polynomials. */
static int vec_chknorm(const mldsa_poly *v, unsigned count, int32_t bound)
{
    unsigned i;

    for (i = 0u; i < count; i++) {
        if (poly_chknorm(&v[i], bound)) {
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Rounding and hints (FIPS-204 Algorithms 35, 36, 37, 38, 39, 40)     */
/* ------------------------------------------------------------------ */

static int32_t power2round(int32_t *a0, int32_t a, unsigned d)
{
    int32_t a1 = (a + (1 << (d - 1u)) - 1) >> d;

    *a0 = a - (a1 << d);
    return a1;
}

/*
 * Branchless implementation of Decompose for the two gamma2 values that occur
 * in ML-DSA.  Equivalent to Algorithm 36 for any canonical input in [0, q);
 * the unit test checks that equivalence exhaustively.
 */
static int32_t decompose(int32_t *a0, int32_t a, int32_t gamma2)
{
    int32_t a1;

    if (gamma2 == (MLDSA_Q - 1) / 88) {
        a1 = (a + 127) >> 7;
        a1 = (a1 * 11275 + (1 << 23)) >> 24;
        a1 ^= ((43 - a1) >> 31) & a1;
    } else {
        a1 = (a + 127) >> 7;
        a1 = (a1 * 1025 + (1 << 21)) >> 22;
        a1 &= 15;
    }
    *a0 = a - a1 * 2 * gamma2;
    *a0 -= (((MLDSA_Q - 1) / 2 - *a0) >> 31) & MLDSA_Q;
    return a1;
}

int32_t aead_pq_mldsa_decompose(int32_t *a0, int32_t a, int32_t gamma2)
{
    return decompose(a0, a, gamma2);
}

static int32_t high_bits(int32_t a, int32_t gamma2)
{
    int32_t a0;

    return decompose(&a0, freeze(a), gamma2);
}

static int32_t low_bits(int32_t a, int32_t gamma2)
{
    int32_t a0;

    (void)decompose(&a0, freeze(a), gamma2);
    return a0;
}

/* MakeHint(z, r) per FIPS-204 Algorithm 39.  Both inputs are reduced first,
 * so the internal HighBits calls never see a coefficient outside [0, q). */
static unsigned make_hint(int32_t z, int32_t r, int32_t gamma2)
{
    int32_t t;
    int32_t r1;
    int32_t v1;
    int32_t rr = freeze(r);
    int32_t zz = freeze(z);

    r1 = decompose(&t, rr, gamma2);
    v1 = decompose(&t, freeze(rr + zz), gamma2);
    return (unsigned)(r1 != v1);
}

/* UseHint(h, r) per FIPS-204 Algorithm 40. */
static int32_t use_hint(int32_t a, unsigned hint, int32_t gamma2)
{
    int32_t a0;
    int32_t a1;
    int32_t m = (MLDSA_Q - 1) / (2 * gamma2);

    if (hint == 0u) {
        return decompose(&a0, freeze(a), gamma2);
    }
    a1 = decompose(&a0, freeze(a), gamma2);
    if (a0 > 0) {
        return (a1 + 1 == m) ? 0 : a1 + 1;
    }
    return (a1 == 0) ? m - 1 : a1 - 1;
}

/* ------------------------------------------------------------------ */
/* Sampling                                                            */
/* ------------------------------------------------------------------ */

/* CoeffFromThreeBytes: 23 bits, accept below q (FIPS-204 Algorithm 30). */
static void rej_ntt_poly(mldsa_poly *a, const uint8_t seed[34])
{
    aead_pq_sponge sp;
    unsigned j = 0u;

    aead_pq_sponge_init(&sp, 168u, 0x1fu);        /* SHAKE128 */
    aead_pq_sponge_absorb(&sp, seed, 34u);
    aead_pq_sponge_finalize(&sp);

    while (j < MLDSA_N) {
        uint8_t b[3];
        uint32_t t;

        aead_pq_sponge_squeeze(&sp, b, 3u);
        t = (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
            ((uint32_t)b[2] << 16);
        t &= 0x7fffffu;
        if (t < (uint32_t)MLDSA_Q) {
            a->c[j] = (int32_t)t;
            j++;
        }
    }
    aead_pq_sponge_clear(&sp);
}

/* CoeffFromHalfByte (FIPS-204 Algorithm 31 and the eta-specific mapping). */
static int coeff_from_half_byte(unsigned z, unsigned eta)
{
    if (eta == 2u) {
        if (z < 15u) {
            return 2 - (int)(z - (205u * z >> 10) * 5u);
        }
        return -1000;
    }
    if (z < 9u) {
        return 4 - (int)z;
    }
    return -1000;
}

static void rej_bounded_poly(mldsa_poly *a, const uint8_t seed[66],
                             unsigned eta)
{
    aead_pq_sponge sp;
    unsigned j = 0u;

    aead_pq_sponge_init(&sp, 136u, 0x1fu);        /* SHAKE256 */
    aead_pq_sponge_absorb(&sp, seed, 66u);
    aead_pq_sponge_finalize(&sp);

    while (j < MLDSA_N) {
        uint8_t z;
        int c;

        aead_pq_sponge_squeeze(&sp, &z, 1u);
        c = coeff_from_half_byte((unsigned)(z & 0x0fu), eta);
        if (c != -1000 && j < MLDSA_N) {
            a->c[j] = (int32_t)c;
            j++;
        }
        c = coeff_from_half_byte((unsigned)(z >> 4), eta);
        if (c != -1000 && j < MLDSA_N) {
            a->c[j] = (int32_t)c;
            j++;
        }
    }
    aead_pq_sponge_clear(&sp);
}

/* SampleInBall (FIPS-204 Algorithm 29). */
static void sample_in_ball(mldsa_poly *c, const uint8_t *seed, size_t seed_len,
                           unsigned tau)
{
    aead_pq_sponge sp;
    uint8_t sb[8];
    uint64_t signs = 0u;
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        c->c[i] = 0;
    }

    aead_pq_sponge_init(&sp, 136u, 0x1fu);
    aead_pq_sponge_absorb(&sp, seed, seed_len);
    aead_pq_sponge_finalize(&sp);
    aead_pq_sponge_squeeze(&sp, sb, 8u);
    for (i = 0u; i < 8u; i++) {
        signs |= (uint64_t)sb[i] << (8u * i);
    }

    for (i = MLDSA_N - tau; i < MLDSA_N; i++) {
        unsigned b;

        do {
            uint8_t byte;

            aead_pq_sponge_squeeze(&sp, &byte, 1u);
            b = (unsigned)byte;
        } while (b > i);

        c->c[i] = c->c[b];
        c->c[b] = 1 - 2 * (int32_t)(signs & 1u);
        signs >>= 1;
    }
    aead_pq_sponge_clear(&sp);
}

/* ExpandA (FIPS-204 Algorithm 32): seed rho || s || r for element (r, s). */
static void expand_a(mldsa_mat *a, const uint8_t rho[32], unsigned k,
                     unsigned l)
{
    unsigned r;
    unsigned s;

    for (r = 0u; r < k; r++) {
        for (s = 0u; s < l; s++) {
            uint8_t seed[34];

            memcpy(seed, rho, 32u);
            seed[32] = (uint8_t)s;
            seed[33] = (uint8_t)r;
            rej_ntt_poly(&a->v[r][s], seed);
        }
    }
}

/* ExpandS (FIPS-204 Algorithm 33). */
static void expand_s(mldsa_vec_l *s1, mldsa_vec_k *s2,
                     const uint8_t rhoprime[64], unsigned k, unsigned l,
                     unsigned eta)
{
    unsigned i;

    for (i = 0u; i < l; i++) {
        uint8_t seed[66];

        memcpy(seed, rhoprime, 64u);
        seed[64] = (uint8_t)(i & 0xffu);
        seed[65] = (uint8_t)((i >> 8) & 0xffu);
        rej_bounded_poly(&s1->v[i], seed, eta);
    }
    for (i = 0u; i < k; i++) {
        uint8_t seed[66];
        unsigned nonce = l + i;

        memcpy(seed, rhoprime, 64u);
        seed[64] = (uint8_t)(nonce & 0xffu);
        seed[65] = (uint8_t)((nonce >> 8) & 0xffu);
        rej_bounded_poly(&s2->v[i], seed, eta);
    }
}

/* ------------------------------------------------------------------ */
/* Bit packing (FIPS-204 Algorithms 16-21)                             */
/* ------------------------------------------------------------------ */

/* SimpleBitPack: coefficients are in [0, b] with bits = bitlen(b). */
static void pack_simple(uint8_t *out, const mldsa_poly *a, unsigned bits)
{
    uint64_t acc = 0u;
    unsigned nbits = 0u;
    size_t off = 0u;
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        uint32_t v = (uint32_t)a->c[i];

        acc |= (uint64_t)v << nbits;
        nbits += bits;
        while (nbits >= 8u) {
            out[off] = (uint8_t)(acc & 0xffu);
            off++;
            acc >>= 8;
            nbits -= 8u;
        }
    }
}

/* BitPack: coefficient w in [-a, b] is stored as b - w. */
static void pack_signed(uint8_t *out, const mldsa_poly *a, unsigned bits,
                        int32_t b)
{
    uint64_t acc = 0u;
    unsigned nbits = 0u;
    size_t off = 0u;
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        uint32_t v = (uint32_t)(b - a->c[i]);

        acc |= (uint64_t)v << nbits;
        nbits += bits;
        while (nbits >= 8u) {
            out[off] = (uint8_t)(acc & 0xffu);
            off++;
            acc >>= 8;
            nbits -= 8u;
        }
    }
}

static void unpack_simple(mldsa_poly *a, const uint8_t *in, unsigned bits)
{
    uint64_t acc = 0u;
    unsigned nbits = 0u;
    size_t off = 0u;
    uint32_t mask = (1u << bits) - 1u;
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        while (nbits < bits) {
            acc |= (uint64_t)in[off] << nbits;
            off++;
            nbits += 8u;
        }
        a->c[i] = (int32_t)(acc & mask);
        acc >>= bits;
        nbits -= bits;
    }
}

static void unpack_signed(mldsa_poly *a, const uint8_t *in, unsigned bits,
                          int32_t b)
{
    uint64_t acc = 0u;
    unsigned nbits = 0u;
    size_t off = 0u;
    uint32_t mask = (1u << bits) - 1u;
    unsigned i;

    for (i = 0u; i < MLDSA_N; i++) {
        while (nbits < bits) {
            acc |= (uint64_t)in[off] << nbits;
            off++;
            nbits += 8u;
        }
        a->c[i] = b - (int32_t)(acc & mask);
        acc >>= bits;
        nbits -= bits;
    }
}

static void pack_pk(uint8_t *pk, const uint8_t rho[32],
                    const mldsa_vec_k *t1, const mldsa_params *p)
{
    size_t off = 32u;
    unsigned i;

    memcpy(pk, rho, 32u);
    for (i = 0u; i < p->k; i++) {
        pack_simple(pk + off, &t1->v[i], 10u);
        off += 320u;
    }
}

static void unpack_pk(uint8_t rho[32], mldsa_vec_k *t1,
                      const uint8_t *pk, const mldsa_params *p)
{
    size_t off = 32u;
    unsigned i;

    memcpy(rho, pk, 32u);
    for (i = 0u; i < p->k; i++) {
        unpack_simple(&t1->v[i], pk + off, 10u);
        off += 320u;
    }
}

static void pack_sk(uint8_t *sk, const uint8_t rho[32], const uint8_t key[32],
                    const uint8_t tr[64], const mldsa_vec_l *s1,
                    const mldsa_vec_k *s2, const mldsa_vec_k *t0,
                    const mldsa_params *p)
{
    size_t off = 128u;
    size_t poly_bytes = (size_t)p->eta_bits * 32u;
    unsigned i;

    memcpy(sk, rho, 32u);
    memcpy(sk + 32u, key, 32u);
    memcpy(sk + 64u, tr, 64u);
    for (i = 0u; i < p->l; i++) {
        pack_signed(sk + off, &s1->v[i], p->eta_bits, (int32_t)p->eta);
        off += poly_bytes;
    }
    for (i = 0u; i < p->k; i++) {
        pack_signed(sk + off, &s2->v[i], p->eta_bits, (int32_t)p->eta);
        off += poly_bytes;
    }
    for (i = 0u; i < p->k; i++) {
        pack_signed(sk + off, &t0->v[i], 13u, 1 << (MLDSA_D - 1u));
        off += 416u;
    }
}

static void unpack_sk(uint8_t rho[32], uint8_t key[32], uint8_t tr[64],
                      mldsa_vec_l *s1, mldsa_vec_k *s2, mldsa_vec_k *t0,
                      const uint8_t *sk, const mldsa_params *p)
{
    size_t off = 128u;
    size_t poly_bytes = (size_t)p->eta_bits * 32u;
    unsigned i;

    memcpy(rho, sk, 32u);
    memcpy(key, sk + 32u, 32u);
    memcpy(tr, sk + 64u, 64u);
    for (i = 0u; i < p->l; i++) {
        unpack_signed(&s1->v[i], sk + off, p->eta_bits, (int32_t)p->eta);
        off += poly_bytes;
    }
    for (i = 0u; i < p->k; i++) {
        unpack_signed(&s2->v[i], sk + off, p->eta_bits, (int32_t)p->eta);
        off += poly_bytes;
    }
    for (i = 0u; i < p->k; i++) {
        unpack_signed(&t0->v[i], sk + off, 13u, 1 << (MLDSA_D - 1u));
        off += 416u;
    }
}

static void pack_hint(uint8_t *out, const mldsa_vec_k *h,
                      const mldsa_params *p)
{
    unsigned index = 0u;
    unsigned i;
    unsigned j;

    memset(out, 0, (size_t)p->omega + p->k);
    for (i = 0u; i < p->k; i++) {
        for (j = 0u; j < MLDSA_N; j++) {
            if (h->v[i].c[j] != 0) {
                out[index] = (uint8_t)j;
                index++;
            }
        }
        out[p->omega + i] = (uint8_t)index;
    }
}

/* Returns 0 on success and -1 on a malformed hint encoding. */
static int unpack_hint(mldsa_vec_k *h, const uint8_t *in,
                       const mldsa_params *p)
{
    unsigned index = 0u;
    unsigned i;
    unsigned j;
    unsigned first;
    unsigned end;

    for (i = 0u; i < p->k; i++) {
        for (j = 0u; j < MLDSA_N; j++) {
            h->v[i].c[j] = 0;
        }
    }
    for (i = 0u; i < p->k; i++) {
        end = in[p->omega + i];
        if (end < index || end > p->omega) {
            return -1;
        }
        first = index;
        while (index < end) {
            if (index > first && in[index - 1] >= in[index]) {
                return -1;
            }
            h->v[i].c[in[index]] = 1;
            index++;
        }
    }
    while (index < p->omega) {
        if (in[index] != 0u) {
            return -1;
        }
        index++;
    }
    return 0;
}

static void pack_sig(uint8_t *sig, const uint8_t *ctilde,
                     const mldsa_vec_l *z, const mldsa_vec_k *h,
                     const mldsa_params *p)
{
    size_t off = p->ctilde_bytes;
    unsigned i;

    memcpy(sig, ctilde, p->ctilde_bytes);
    for (i = 0u; i < p->l; i++) {
        pack_signed(sig + off, &z->v[i], p->z_bits, p->gamma1);
        off += (size_t)p->z_bits * 32u;
    }
    pack_hint(sig + off, h, p);
}

/* Returns 0 on success and -1 when the hint encoding is malformed. */
static int unpack_sig(uint8_t *ctilde, mldsa_vec_l *z, mldsa_vec_k *h,
                      const uint8_t *sig, const mldsa_params *p)
{
    size_t off = p->ctilde_bytes;
    unsigned i;

    memcpy(ctilde, sig, p->ctilde_bytes);
    for (i = 0u; i < p->l; i++) {
        unpack_signed(&z->v[i], sig + off, p->z_bits, p->gamma1);
        off += (size_t)p->z_bits * 32u;
    }
    return unpack_hint(h, sig + off, p);
}

/* ------------------------------------------------------------------ */
/* Local SHA-2 for HashML-DSA                                          */
/* ------------------------------------------------------------------ */

static uint32_t rotr32(uint32_t x, unsigned n)
{
    return (x >> n) | (x << (32u - n));
}

static uint64_t rotr64(uint64_t x, unsigned n)
{
    return (x >> n) | (x << (64u - n));
}

static const uint32_t SHA256_K[64] = {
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

static const uint64_t SHA512_K[80] = {
    UINT64_C(0x428a2f98d728ae22), UINT64_C(0x7137449123ef65cd),
    UINT64_C(0xb5c0fbcfec4d3b2f), UINT64_C(0xe9b5dba58189dbbc),
    UINT64_C(0x3956c25bf348b538), UINT64_C(0x59f111f1b605d019),
    UINT64_C(0x923f82a4af194f9b), UINT64_C(0xab1c5ed5da6d8118),
    UINT64_C(0xd807aa98a3030242), UINT64_C(0x12835b0145706fbe),
    UINT64_C(0x243185be4ee4b28c), UINT64_C(0x550c7dc3d5ffb4e2),
    UINT64_C(0x72be5d74f27b896f), UINT64_C(0x80deb1fe3b1696b1),
    UINT64_C(0x9bdc06a725c71235), UINT64_C(0xc19bf174cf692694),
    UINT64_C(0xe49b69c19ef14ad2), UINT64_C(0xefbe4786384f25e3),
    UINT64_C(0x0fc19dc68b8cd5b5), UINT64_C(0x240ca1cc77ac9c65),
    UINT64_C(0x2de92c6f592b0275), UINT64_C(0x4a7484aa6ea6e483),
    UINT64_C(0x5cb0a9dcbd41fbd4), UINT64_C(0x76f988da831153b5),
    UINT64_C(0x983e5152ee66dfab), UINT64_C(0xa831c66d2db43210),
    UINT64_C(0xb00327c898fb213f), UINT64_C(0xbf597fc7beef0ee4),
    UINT64_C(0xc6e00bf33da88fc2), UINT64_C(0xd5a79147930aa725),
    UINT64_C(0x06ca6351e003826f), UINT64_C(0x142929670a0e6e70),
    UINT64_C(0x27b70a8546d22ffc), UINT64_C(0x2e1b21385c26c926),
    UINT64_C(0x4d2c6dfc5ac42aed), UINT64_C(0x53380d139d95b3df),
    UINT64_C(0x650a73548baf63de), UINT64_C(0x766a0abb3c77b2a8),
    UINT64_C(0x81c2c92e47edaee6), UINT64_C(0x92722c851482353b),
    UINT64_C(0xa2bfe8a14cf10364), UINT64_C(0xa81a664bbc423001),
    UINT64_C(0xc24b8b70d0f89791), UINT64_C(0xc76c51a30654be30),
    UINT64_C(0xd192e819d6ef5218), UINT64_C(0xd69906245565a910),
    UINT64_C(0xf40e35855771202a), UINT64_C(0x106aa07032bbd1b8),
    UINT64_C(0x19a4c116b8d2d0c8), UINT64_C(0x1e376c085141ab53),
    UINT64_C(0x2748774cdf8eeb99), UINT64_C(0x34b0bcb5e19b48a8),
    UINT64_C(0x391c0cb3c5c95a63), UINT64_C(0x4ed8aa4ae3418acb),
    UINT64_C(0x5b9cca4f7763e373), UINT64_C(0x682e6ff3d6b2b8a3),
    UINT64_C(0x748f82ee5defb2fc), UINT64_C(0x78a5636f43172f60),
    UINT64_C(0x84c87814a1f0ab72), UINT64_C(0x8cc702081a6439ec),
    UINT64_C(0x90befffa23631e28), UINT64_C(0xa4506cebde82bde9),
    UINT64_C(0xbef9a3f7b2c67915), UINT64_C(0xc67178f2e372532b),
    UINT64_C(0xca273eceea26619c), UINT64_C(0xd186b8c721c0c207),
    UINT64_C(0xeada7dd6cde0eb1e), UINT64_C(0xf57d4f7fee6ed178),
    UINT64_C(0x06f067aa72176fba), UINT64_C(0x0a637dc5a2c898a6),
    UINT64_C(0x113f9804bef90dae), UINT64_C(0x1b710b35131c471b),
    UINT64_C(0x28db77f523047d84), UINT64_C(0x32caab7b40c72493),
    UINT64_C(0x3c9ebe0a15c9bebc), UINT64_C(0x431d67c49c100d4c),
    UINT64_C(0x4cc5d4becb3e42b6), UINT64_C(0x597f299cfc657e2a),
    UINT64_C(0x5fcb6fab3ad6faec), UINT64_C(0x6c44198c4a475817)
};

static void sha256_block(uint32_t state[8], const uint8_t blk[64])
{
    uint32_t w[64];
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
    uint32_t e;
    uint32_t f;
    uint32_t g;
    uint32_t h;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        w[i] = ((uint32_t)blk[4u * i] << 24) |
               ((uint32_t)blk[4u * i + 1u] << 16) |
               ((uint32_t)blk[4u * i + 2u] << 8) |
               (uint32_t)blk[4u * i + 3u];
    }
    for (i = 16u; i < 64u; i++) {
        uint32_t s0 = rotr32(w[i - 15u], 7u) ^ rotr32(w[i - 15u], 18u) ^
                      (w[i - 15u] >> 3);
        uint32_t s1 = rotr32(w[i - 2u], 17u) ^ rotr32(w[i - 2u], 19u) ^
                      (w[i - 2u] >> 10);

        w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }

    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];
    f = state[5];
    g = state[6];
    h = state[7];

    for (i = 0u; i < 64u; i++) {
        uint32_t t1 = h + (rotr32(e, 6u) ^ rotr32(e, 11u) ^
                           rotr32(e, 25u)) +
                      ((e & f) ^ (~e & g)) + SHA256_K[i] + w[i];
        uint32_t t2 = (rotr32(a, 2u) ^ rotr32(a, 13u) ^
                       rotr32(a, 22u)) +
                      ((a & b) ^ (a & c) ^ (b & c));

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

static void sha512_block(uint64_t state[8], const uint8_t blk[128])
{
    uint64_t w[80];
    uint64_t a;
    uint64_t b;
    uint64_t c;
    uint64_t d;
    uint64_t e;
    uint64_t f;
    uint64_t g;
    uint64_t h;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        w[i] = ((uint64_t)blk[8u * i] << 56) |
               ((uint64_t)blk[8u * i + 1u] << 48) |
               ((uint64_t)blk[8u * i + 2u] << 40) |
               ((uint64_t)blk[8u * i + 3u] << 32) |
               ((uint64_t)blk[8u * i + 4u] << 24) |
               ((uint64_t)blk[8u * i + 5u] << 16) |
               ((uint64_t)blk[8u * i + 6u] << 8) |
               (uint64_t)blk[8u * i + 7u];
    }
    for (i = 16u; i < 80u; i++) {
        uint64_t s0 = rotr64(w[i - 15u], 1u) ^ rotr64(w[i - 15u], 8u) ^
                      (w[i - 15u] >> 7);
        uint64_t s1 = rotr64(w[i - 2u], 19u) ^ rotr64(w[i - 2u], 61u) ^
                      (w[i - 2u] >> 6);

        w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }

    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];
    f = state[5];
    g = state[6];
    h = state[7];

    for (i = 0u; i < 80u; i++) {
        uint64_t t1 = h + (rotr64(e, 14u) ^ rotr64(e, 18u) ^
                           rotr64(e, 41u)) +
                      ((e & f) ^ (~e & g)) + SHA512_K[i] + w[i];
        uint64_t t2 = (rotr64(a, 28u) ^ rotr64(a, 34u) ^
                       rotr64(a, 39u)) +
                      ((a & b) ^ (a & c) ^ (b & c));

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

static void sha256_store(uint8_t out[32], const uint32_t state[8])
{
    unsigned i;
    unsigned j;

    for (i = 0u; i < 8u; i++) {
        for (j = 0u; j < 4u; j++) {
            out[4u * i + j] = (uint8_t)(state[i] >> (24u - 8u * j));
        }
    }
}

static void sha512_store(uint8_t *out, size_t out_len,
                         const uint64_t state[8])
{
    unsigned i;

    for (i = 0u; i < out_len; i++) {
        unsigned word = i / 8u;
        unsigned byte = i % 8u;

        out[i] = (uint8_t)(state[word] >> (56u - 8u * byte));
    }
}

static void sha256_pad(uint32_t state[8], const uint8_t *data, size_t len)
{
    uint8_t block[64];
    size_t full = len / 64u;
    size_t rem = len % 64u;
    size_t i;
    uint64_t bits = (uint64_t)len * 8u;

    for (i = 0u; i < full; i++) {
        sha256_block(state, data + i * 64u);
    }
    memset(block, 0, sizeof(block));
    if (rem != 0u) {
        memcpy(block, data + full * 64u, rem);
    }
    block[rem] = 0x80u;
    if (rem >= 56u) {
        sha256_block(state, block);
        memset(block, 0, sizeof(block));
    }
    for (i = 0u; i < 8u; i++) {
        block[63u - i] = (uint8_t)(bits >> (8u * i));
    }
    sha256_block(state, block);
}

static void sha512_pad(uint64_t state[8], const uint8_t *data, size_t len)
{
    uint8_t block[128];
    size_t full = len / 128u;
    size_t rem = len % 128u;
    size_t i;
    uint64_t bits = (uint64_t)len * 8u;

    for (i = 0u; i < full; i++) {
        sha512_block(state, data + i * 128u);
    }
    memset(block, 0, sizeof(block));
    if (rem != 0u) {
        memcpy(block, data + full * 128u, rem);
    }
    block[rem] = 0x80u;
    if (rem >= 112u) {
        sha512_block(state, block);
        memset(block, 0, sizeof(block));
    }
    for (i = 0u; i < 8u; i++) {
        block[127u - i] = (uint8_t)(bits >> (8u * i));
    }
    sha512_block(state, block);
}

void aead_pq_sha256(uint8_t out[32], const uint8_t *data, size_t len)
{
    uint32_t state[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };

    sha256_pad(state, data, len);
    sha256_store(out, state);
    aead_secure_zero(state, sizeof(state));
}

void aead_pq_sha384(uint8_t out[48], const uint8_t *data, size_t len)
{
    uint64_t state[8] = {
        UINT64_C(0xcbbb9d5dc1059ed8), UINT64_C(0x629a292a367cd507),
        UINT64_C(0x9159015a3070dd17), UINT64_C(0x152fecd8f70e5939),
        UINT64_C(0x67332667ffc00b31), UINT64_C(0x8eb44a8768581511),
        UINT64_C(0xdb0c2e0d64f98fa7), UINT64_C(0x47b5481dbefa4fa4)
    };

    sha512_pad(state, data, len);
    sha512_store(out, 48u, state);
    aead_secure_zero(state, sizeof(state));
}

void aead_pq_sha512(uint8_t out[64], const uint8_t *data, size_t len)
{
    uint64_t state[8] = {
        UINT64_C(0x6a09e667f3bcc908), UINT64_C(0xbb67ae8584caa73b),
        UINT64_C(0x3c6ef372fe94f82b), UINT64_C(0xa54ff53a5f1d36f1),
        UINT64_C(0x510e527fade682d1), UINT64_C(0x9b05688c2b3e6c1f),
        UINT64_C(0x1f83d9abfb41bd6b), UINT64_C(0x5be0cd19137e2179)
    };

    sha512_pad(state, data, len);
    sha512_store(out, 64u, state);
    aead_secure_zero(state, sizeof(state));
}

/* ------------------------------------------------------------------ */
/* Message formatting and hashing                                      */
/* ------------------------------------------------------------------ */

static const uint8_t MLDSA_OID_SHA256[11] = {
    0x06u, 0x09u, 0x60u, 0x86u, 0x48u, 0x01u,
    0x65u, 0x03u, 0x04u, 0x02u, 0x01u
};
static const uint8_t MLDSA_OID_SHA384[11] = {
    0x06u, 0x09u, 0x60u, 0x86u, 0x48u, 0x01u,
    0x65u, 0x03u, 0x04u, 0x02u, 0x02u
};
static const uint8_t MLDSA_OID_SHA512[11] = {
    0x06u, 0x09u, 0x60u, 0x86u, 0x48u, 0x01u,
    0x65u, 0x03u, 0x04u, 0x02u, 0x03u
};

/*
 * mu = H(tr || M', 64).  In pure mode M' = 0 || |ctx| || ctx || M; in
 * pre-hash mode M' additionally contains the OID and the pre-hash digest.
 */
static void message_representative(uint8_t mu[64], const uint8_t tr[64],
                                   const uint8_t *msg, size_t msg_len,
                                   const uint8_t *ctx, size_t ctx_len,
                                   const mldsa_params *p, int prehash)
{
    aead_pq_sponge sp;
    uint8_t prefix = prehash != 0 ? 1u : 0u;
    uint8_t ctx_byte = (uint8_t)ctx_len;
    uint8_t digest[64];
    size_t digest_len = 0u;
    const uint8_t *oid = NULL;

    if (prehash != 0) {
        if (p->lambda == 128u) {
            aead_pq_sha256(digest, msg, msg_len);
            digest_len = 32u;
            oid = MLDSA_OID_SHA256;
        } else if (p->lambda == 192u) {
            aead_pq_sha384(digest, msg, msg_len);
            digest_len = 48u;
            oid = MLDSA_OID_SHA384;
        } else {
            aead_pq_sha512(digest, msg, msg_len);
            digest_len = 64u;
            oid = MLDSA_OID_SHA512;
        }
    }

    aead_pq_sponge_init(&sp, 136u, 0x1fu);
    aead_pq_sponge_absorb(&sp, tr, 64u);
    aead_pq_sponge_absorb(&sp, &prefix, 1u);
    aead_pq_sponge_absorb(&sp, &ctx_byte, 1u);
    if (ctx_len != 0u) {
        aead_pq_sponge_absorb(&sp, ctx, ctx_len);
    }
    if (prehash != 0) {
        aead_pq_sponge_absorb(&sp, oid, 11u);
        aead_pq_sponge_absorb(&sp, digest, digest_len);
    } else if (msg_len != 0u) {
        /* Pure mode: M' ends with the message itself.  Pre-hash mode must not
         * include it: M' = 1 || |ctx| || ctx || OID || PH(M). */
        aead_pq_sponge_absorb(&sp, msg, msg_len);
    }
    aead_pq_sponge_finalize(&sp);
    aead_pq_sponge_squeeze(&sp, mu, 64u);
    aead_pq_sponge_clear(&sp);
    aead_secure_zero(digest, sizeof(digest));
}

/*
 * c~ = H(mu || w1Encode(w1), lambda/4) (FIPS-204 Algorithm 28 + line 15 of
 * Algorithm 7 / line 12 of Algorithm 8).
 *
 * `raw` selects how w1 is obtained: when non-zero the caller passes w and the
 * high bits are computed here (signing, which still needs w for r0 and the
 * hint, so it must not clobber it); otherwise the caller passes w1 directly
 * (verification, where UseHint already produced it).  Computing the high bits
 * in place keeps a whole k-vector off the stack.
 */
static void hash_w1(uint8_t *out, const uint8_t mu[64],
                    const mldsa_vec_k *w, int32_t gamma2, int raw,
                    const mldsa_params *p)
{
    aead_pq_sponge sp;
    uint8_t buf[192];
    mldsa_poly hb;
    unsigned i;
    unsigned j;

    aead_pq_sponge_init(&sp, 136u, 0x1fu);
    aead_pq_sponge_absorb(&sp, mu, 64u);
    for (i = 0u; i < p->k; i++) {
        const mldsa_poly *src = &w->v[i];

        if (raw != 0) {
            for (j = 0u; j < MLDSA_N; j++) {
                hb.c[j] = high_bits(src->c[j], gamma2);
            }
            src = &hb;
        }
        pack_simple(buf, src, p->w1_bits);
        aead_pq_sponge_absorb(&sp, buf, (size_t)p->w1_bits * 32u);
    }
    aead_pq_sponge_finalize(&sp);
    aead_pq_sponge_squeeze(&sp, out, p->ctilde_bytes);
    aead_pq_sponge_clear(&sp);
    aead_secure_zero(&hb, sizeof(hb));
}

/* ------------------------------------------------------------------ */
/* Matrix-vector product                                               */
/* ------------------------------------------------------------------ */
/*
 * A is expanded once per call.  Signing re-enters the rejection loop several
 * times, and re-expanding the matrix on every iteration costs about 45% of
 * the total signing time, so the k*l polynomials are kept.
 */
static void mat_vec_mul(mldsa_vec_k *t, const mldsa_mat *a,
                        const mldsa_vec_l *v, unsigned k, unsigned l)
{
    unsigned i;
    unsigned j;

    for (i = 0u; i < k; i++) {
        poly_pointwise(&t->v[i], &a->v[i][0], &v->v[0]);
        for (j = 1u; j < l; j++) {
            mldsa_poly tmp;

            poly_pointwise(&tmp, &a->v[i][j], &v->v[j]);
            poly_add(&t->v[i], &tmp);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Key generation (FIPS-204 Algorithm 6)                               */
/* ------------------------------------------------------------------ */

static void mldsa_keygen(const mldsa_params *p, const uint8_t xi[32],
                         uint8_t *pk, uint8_t *sk)
{
    uint8_t seedbuf[128];
    uint8_t in[34];
    uint8_t rho[32];
    uint8_t rhoprime[64];
    uint8_t key[32];
    uint8_t tr[64];
    mldsa_mat a;
    mldsa_vec_l s1;
    mldsa_vec_l s1hat;
    mldsa_vec_k s2;
    mldsa_vec_k t;
    mldsa_vec_k t0;
    mldsa_vec_k t1;
    unsigned i;

    memcpy(in, xi, 32u);
    in[32] = (uint8_t)p->k;
    in[33] = (uint8_t)p->l;
    aead_pq_shake256(seedbuf, sizeof(seedbuf), in, sizeof(in));

    memcpy(rho, seedbuf, 32u);
    memcpy(rhoprime, seedbuf + 32u, 64u);
    memcpy(key, seedbuf + 96u, 32u);

    expand_a(&a, rho, p->k, p->l);
    expand_s(&s1, &s2, rhoprime, p->k, p->l, p->eta);

    s1hat = s1;
    for (i = 0u; i < p->l; i++) {
        poly_ntt(&s1hat.v[i]);
    }
    mat_vec_mul(&t, &a, &s1hat, p->k, p->l);
    for (i = 0u; i < p->k; i++) {
        poly_reduce(&t.v[i]);
        poly_invntt(&t.v[i]);
        poly_add(&t.v[i], &s2.v[i]);
        poly_caddq(&t.v[i]);
    }
    for (i = 0u; i < p->k; i++) {
        unsigned j;

        for (j = 0u; j < MLDSA_N; j++) {
            t1.v[i].c[j] = power2round(&t0.v[i].c[j], t.v[i].c[j], MLDSA_D);
        }
    }

    pack_pk(pk, rho, &t1, p);
    aead_pq_shake256(tr, sizeof(tr), pk, p->pk_bytes);
    pack_sk(sk, rho, key, tr, &s1, &s2, &t0, p);

    aead_secure_zero(seedbuf, sizeof(seedbuf));
    aead_secure_zero(in, sizeof(in));
    aead_secure_zero(rhoprime, sizeof(rhoprime));
    aead_secure_zero(key, sizeof(key));
    aead_secure_zero(&s1, sizeof(s1));
    aead_secure_zero(&s1hat, sizeof(s1hat));
    aead_secure_zero(&s2, sizeof(s2));
    aead_secure_zero(&t0, sizeof(t0));
    aead_secure_zero(&t, sizeof(t));
}

/* ------------------------------------------------------------------ */
/* Signing (FIPS-204 Algorithm 7)                                      */
/* ------------------------------------------------------------------ */

static aead_status mldsa_sign(const mldsa_params *p, const uint8_t *sk,
                              const uint8_t *msg, size_t msg_len,
                              const uint8_t *ctx, size_t ctx_len,
                              const uint8_t rnd[32], int prehash,
                              uint8_t *sig)
{
    uint8_t rho[32];
    uint8_t key[32];
    uint8_t tr[64];
    uint8_t mu[64];
    uint8_t rhoprime[64];
    uint8_t ctilde[MLDSA_MAX_CTILDE];
    uint8_t maskbuf[32u * 20u];
    mldsa_mat a;
    mldsa_vec_l s1;
    mldsa_vec_l y;
    mldsa_vec_l yhat;
    mldsa_vec_k s2;
    mldsa_vec_k t0;
    mldsa_vec_k w;
    mldsa_vec_k cs2;
    mldsa_vec_k ct0;
    mldsa_vec_k hint;
    mldsa_poly c;
    mldsa_poly chat;
    aead_pq_sponge sp;
    aead_status st = AEAD_ERR_INTERNAL;
    unsigned iter;
    unsigned i;

    unpack_sk(rho, key, tr, &s1, &s2, &t0, sk, p);
    expand_a(&a, rho, p->k, p->l);

    for (i = 0u; i < p->l; i++) {
        poly_ntt(&s1.v[i]);
    }
    for (i = 0u; i < p->k; i++) {
        poly_ntt(&s2.v[i]);
        poly_ntt(&t0.v[i]);
    }

    message_representative(mu, tr, msg, msg_len, ctx, ctx_len, p, prehash);

    aead_pq_sponge_init(&sp, 136u, 0x1fu);
    aead_pq_sponge_absorb(&sp, key, 32u);
    aead_pq_sponge_absorb(&sp, rnd, 32u);
    aead_pq_sponge_absorb(&sp, mu, 64u);
    aead_pq_sponge_finalize(&sp);
    aead_pq_sponge_squeeze(&sp, rhoprime, 64u);
    aead_pq_sponge_clear(&sp);

    for (iter = 0u; iter < MLDSA_MAX_ITER; iter++) {
        unsigned nonce = iter * p->l;
        unsigned hcount = 0u;
        int reject = 0;
        unsigned r;
        unsigned s;

        for (r = 0u; r < p->l; r++) {
            uint8_t seed[66];
            unsigned n = nonce + r;

            memcpy(seed, rhoprime, 64u);
            seed[64] = (uint8_t)(n & 0xffu);
            seed[65] = (uint8_t)((n >> 8) & 0xffu);
            aead_pq_shake256(maskbuf, (size_t)p->z_bits * 32u, seed,
                             sizeof(seed));
            unpack_signed(&y.v[r], maskbuf, p->z_bits, p->gamma1);
        }

        yhat = y;
        for (r = 0u; r < p->l; r++) {
            poly_ntt(&yhat.v[r]);
        }
        mat_vec_mul(&w, &a, &yhat, p->k, p->l);
        for (r = 0u; r < p->k; r++) {
            poly_reduce(&w.v[r]);
            poly_invntt(&w.v[r]);
            poly_caddq(&w.v[r]);
        }

        hash_w1(ctilde, mu, &w, p->gamma2, 1, p);

        sample_in_ball(&c, ctilde, p->ctilde_bytes, p->tau);
        chat = c;
        poly_ntt(&chat);

        /* z = y + c*s1, accumulated one polynomial at a time. */
        for (r = 0u; r < p->l; r++) {
            mldsa_poly cs1;

            poly_pointwise(&cs1, &chat, &s1.v[r]);
            poly_reduce(&cs1);
            poly_invntt(&cs1);
            poly_add(&y.v[r], &cs1);
            poly_reduce(&y.v[r]);
            aead_secure_zero(&cs1, sizeof(cs1));
        }

        for (r = 0u; r < p->k; r++) {
            poly_pointwise(&cs2.v[r], &chat, &s2.v[r]);
            poly_reduce(&cs2.v[r]);
            poly_invntt(&cs2.v[r]);
        }

        /* r0 = LowBits(w - cs2).  cs2 itself is kept: MakeHint needs it. */
        for (r = 0u; r < p->k; r++) {
            mldsa_poly r0;

            for (s = 0u; s < MLDSA_N; s++) {
                int32_t diff = w.v[r].c[s] - cs2.v[r].c[s];

                r0.c[s] = low_bits(diff, p->gamma2);
            }
            if (poly_chknorm(&r0, p->gamma2 - p->beta)) {
                reject = 1;
            }
        }
        if (vec_chknorm(y.v, p->l, p->gamma1 - p->beta)) {
            reject = 1;
        }
        if (reject != 0) {
            continue;
        }

        for (r = 0u; r < p->k; r++) {
            poly_pointwise(&ct0.v[r], &chat, &t0.v[r]);
            poly_reduce(&ct0.v[r]);
            poly_invntt(&ct0.v[r]);
        }
        if (vec_chknorm(ct0.v, p->k, p->gamma2)) {
            reject = 1;
        }
        if (reject != 0) {
            continue;
        }

        /* hint = MakeHint(-ct0, w - cs2 + ct0). */
        for (r = 0u; r < p->k; r++) {
            for (s = 0u; s < MLDSA_N; s++) {
                int32_t rr = freeze(w.v[r].c[s] - cs2.v[r].c[s] +
                                    ct0.v[r].c[s]);
                unsigned bit = make_hint(-ct0.v[r].c[s], rr, p->gamma2);

                hint.v[r].c[s] = (int32_t)bit;
                hcount += bit;
            }
        }
        if (hcount > p->omega) {
            continue;
        }

        pack_sig(sig, ctilde, &y, &hint, p);
        st = AEAD_OK;
        break;
    }

    aead_secure_zero(&s1, sizeof(s1));
    aead_secure_zero(&s2, sizeof(s2));
    aead_secure_zero(&t0, sizeof(t0));
    aead_secure_zero(&y, sizeof(y));
    aead_secure_zero(&yhat, sizeof(yhat));
    aead_secure_zero(&cs2, sizeof(cs2));
    aead_secure_zero(&ct0, sizeof(ct0));
    aead_secure_zero(&c, sizeof(c));
    aead_secure_zero(&chat, sizeof(chat));
    aead_secure_zero(rhoprime, sizeof(rhoprime));
    aead_secure_zero(key, sizeof(key));
    aead_secure_zero(mu, sizeof(mu));
    aead_secure_zero(maskbuf, sizeof(maskbuf));
    return st;
}

/* ------------------------------------------------------------------ */
/* Verification (FIPS-204 Algorithm 8)                                 */
/* ------------------------------------------------------------------ */

static int mldsa_verify(const mldsa_params *p, const uint8_t *pk,
                        const uint8_t *msg, size_t msg_len,
                        const uint8_t *ctx, size_t ctx_len,
                        const uint8_t *sig, int prehash)
{
    uint8_t rho[32];
    uint8_t tr[64];
    uint8_t mu[64];
    uint8_t ctilde[MLDSA_MAX_CTILDE];
    uint8_t ctilde2[MLDSA_MAX_CTILDE];
    mldsa_vec_k t1;
    mldsa_vec_l z;
    mldsa_vec_k hint;
    mldsa_mat a;
    mldsa_vec_k w;
    mldsa_vec_l zhat;
    mldsa_poly c;
    mldsa_poly chat;
    unsigned i;
    int rc;

    unpack_pk(rho, &t1, pk, p);
    if (unpack_sig(ctilde, &z, &hint, sig, p) != 0) {
        return 0;
    }
    if (vec_chknorm(z.v, p->l, p->gamma1 - p->beta)) {
        return 0;
    }

    expand_a(&a, rho, p->k, p->l);
    aead_pq_shake256(tr, sizeof(tr), pk, p->pk_bytes);
    message_representative(mu, tr, msg, msg_len, ctx, ctx_len, p, prehash);

    zhat = z;
    for (i = 0u; i < p->l; i++) {
        poly_ntt(&zhat.v[i]);
    }
    for (i = 0u; i < p->k; i++) {
        unsigned j;

        for (j = 0u; j < MLDSA_N; j++) {
            t1.v[i].c[j] <<= MLDSA_D;
        }
        poly_ntt(&t1.v[i]);
    }

    sample_in_ball(&c, ctilde, p->ctilde_bytes, p->tau);
    chat = c;
    poly_ntt(&chat);

    mat_vec_mul(&w, &a, &zhat, p->k, p->l);
    for (i = 0u; i < p->k; i++) {
        mldsa_poly prod;

        poly_pointwise(&prod, &chat, &t1.v[i]);
        poly_sub(&w.v[i], &prod);
        poly_reduce(&w.v[i]);
        poly_invntt(&w.v[i]);
    }

    for (i = 0u; i < p->k; i++) {
        unsigned j;

        for (j = 0u; j < MLDSA_N; j++) {
            w.v[i].c[j] = use_hint(w.v[i].c[j],
                                   (unsigned)hint.v[i].c[j], p->gamma2);
        }
    }

    hash_w1(ctilde2, mu, &w, p->gamma2, 0, p);
    rc = aead_ct_memcmp(ctilde, ctilde2, p->ctilde_bytes);

    aead_secure_zero(ctilde2, sizeof(ctilde2));
    aead_secure_zero(&c, sizeof(c));
    aead_secure_zero(&chat, sizeof(chat));
    return rc == 0 ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* CSPRNG for the randomised entry points                              */
/* ------------------------------------------------------------------ */

#if defined(_WIN32)
typedef BOOLEAN (WINAPI *mldsa_rtl_gen_random_fn)(PVOID, ULONG);

static aead_status mldsa_random_bytes(uint8_t *buf, size_t len)
{
    HMODULE lib;
    mldsa_rtl_gen_random_fn fn;
    aead_status st = AEAD_ERR_NOT_SUPPORTED;

    if (len > (size_t)0xffffffffu) {
        return AEAD_ERR_INVALID_ARG;
    }
    lib = LoadLibraryA("advapi32.dll");
    if (lib == NULL) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    fn = (mldsa_rtl_gen_random_fn)(void (*)(void))
        GetProcAddress(lib, "SystemFunction036");
    if (fn != NULL && fn(buf, (ULONG)len) != 0) {
        st = AEAD_OK;
    }
    FreeLibrary(lib);
    return st;
}
#else
static aead_status mldsa_random_bytes(uint8_t *buf, size_t len)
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

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

size_t aead_pq_sig_public_key_bytes(aead_pq_sig_alg a)
{
    const mldsa_params *p = params_of(a);

    return p == NULL ? 0u : p->pk_bytes;
}

size_t aead_pq_sig_secret_key_bytes(aead_pq_sig_alg a)
{
    const mldsa_params *p = params_of(a);

    return p == NULL ? 0u : p->sk_bytes;
}

size_t aead_pq_sig_signature_bytes(aead_pq_sig_alg a)
{
    const mldsa_params *p = params_of(a);

    return p == NULL ? 0u : p->sig_bytes;
}

const char *aead_pq_sig_name(aead_pq_sig_alg a)
{
    switch (a) {
    case AEAD_PQ_SIG_MLDSA_44: return "ML-DSA-44";
    case AEAD_PQ_SIG_MLDSA_65: return "ML-DSA-65";
    case AEAD_PQ_SIG_MLDSA_87: return "ML-DSA-87";
    default:                   return "none";
    }
}

aead_status aead_pq_mldsa_keygen_derand(aead_pq_sig_alg a,
                                        const uint8_t xi[32],
                                        uint8_t *pk, size_t pk_cap,
                                        uint8_t *sk, size_t sk_cap)
{
    const mldsa_params *p = params_of(a);

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (xi == NULL || pk == NULL || sk == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (pk_cap < p->pk_bytes || sk_cap < p->sk_bytes) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    mldsa_keygen(p, xi, pk, sk);
    return AEAD_OK;
}

aead_status aead_pq_mldsa_keygen(aead_pq_sig_alg a,
                                 uint8_t *pk, size_t pk_cap,
                                 uint8_t *sk, size_t sk_cap)
{
    const mldsa_params *p = params_of(a);
    uint8_t xi[32];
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
    st = mldsa_random_bytes(xi, sizeof(xi));
    if (st != AEAD_OK) {
        aead_secure_zero(xi, sizeof(xi));
        return st;
    }
    mldsa_keygen(p, xi, pk, sk);
    aead_secure_zero(xi, sizeof(xi));
    return AEAD_OK;
}

aead_status aead_pq_mldsa_sign_derand(aead_pq_sig_alg a,
                                      const uint8_t *sk, size_t sk_len,
                                      const uint8_t *msg, size_t msg_len,
                                      const uint8_t *ctx, size_t ctx_len,
                                      const uint8_t rnd[32],
                                      uint8_t *sig, size_t sig_cap,
                                      size_t *sig_len)
{
    const mldsa_params *p = params_of(a);
    aead_status st;

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (sk == NULL || rnd == NULL || sig == NULL || sig_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (ctx == NULL && ctx_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (ctx_len > 255u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (sk_len != p->sk_bytes) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (sig_cap < p->sig_bytes) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    st = mldsa_sign(p, sk, msg, msg_len, ctx, ctx_len, rnd, 0, sig);
    if (st == AEAD_OK) {
        *sig_len = p->sig_bytes;
    }
    return st;
}

aead_status aead_pq_mldsa_sign(aead_pq_sig_alg a,
                               const uint8_t *sk, size_t sk_len,
                               const uint8_t *msg, size_t msg_len,
                               const uint8_t *ctx, size_t ctx_len,
                               uint8_t *sig, size_t sig_cap,
                               size_t *sig_len)
{
    const mldsa_params *p = params_of(a);
    uint8_t rnd[32];
    aead_status st;

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = mldsa_random_bytes(rnd, sizeof(rnd));
    if (st != AEAD_OK) {
        aead_secure_zero(rnd, sizeof(rnd));
        return st;
    }
    st = aead_pq_mldsa_sign_derand(a, sk, sk_len, msg, msg_len, ctx, ctx_len,
                                   rnd, sig, sig_cap, sig_len);
    aead_secure_zero(rnd, sizeof(rnd));
    return st;
}

aead_status aead_pq_mldsa_verify(aead_pq_sig_alg a,
                                 const uint8_t *pk, size_t pk_len,
                                 const uint8_t *msg, size_t msg_len,
                                 const uint8_t *ctx, size_t ctx_len,
                                 const uint8_t *sig, size_t sig_len)
{
    const mldsa_params *p = params_of(a);

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (pk == NULL || sig == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (ctx == NULL && ctx_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (ctx_len > 255u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (pk_len != p->pk_bytes || sig_len != p->sig_bytes) {
        return AEAD_ERR_INVALID_ARG;
    }
    return mldsa_verify(p, pk, msg, msg_len, ctx, ctx_len, sig, 0)
               ? AEAD_OK
               : AEAD_ERR_AUTH_FAILED;
}

aead_status aead_pq_mldsa_hash_sign_derand(aead_pq_sig_alg a,
                                           const uint8_t *sk, size_t sk_len,
                                           const uint8_t *msg, size_t msg_len,
                                           const uint8_t *ctx, size_t ctx_len,
                                           const uint8_t rnd[32],
                                           uint8_t *sig, size_t sig_cap,
                                           size_t *sig_len)
{
    const mldsa_params *p = params_of(a);
    aead_status st;

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (sk == NULL || rnd == NULL || sig == NULL || sig_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (ctx == NULL && ctx_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (ctx_len > 255u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (sk_len != p->sk_bytes) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (sig_cap < p->sig_bytes) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    st = mldsa_sign(p, sk, msg, msg_len, ctx, ctx_len, rnd, 1, sig);
    if (st == AEAD_OK) {
        *sig_len = p->sig_bytes;
    }
    return st;
}

aead_status aead_pq_mldsa_hash_sign(aead_pq_sig_alg a,
                                    const uint8_t *sk, size_t sk_len,
                                    const uint8_t *msg, size_t msg_len,
                                    const uint8_t *ctx, size_t ctx_len,
                                    uint8_t *sig, size_t sig_cap,
                                    size_t *sig_len)
{
    const mldsa_params *p = params_of(a);
    uint8_t rnd[32];
    aead_status st;

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = mldsa_random_bytes(rnd, sizeof(rnd));
    if (st != AEAD_OK) {
        aead_secure_zero(rnd, sizeof(rnd));
        return st;
    }
    st = aead_pq_mldsa_hash_sign_derand(a, sk, sk_len, msg, msg_len, ctx,
                                        ctx_len, rnd, sig, sig_cap, sig_len);
    aead_secure_zero(rnd, sizeof(rnd));
    return st;
}

aead_status aead_pq_mldsa_hash_verify(aead_pq_sig_alg a,
                                      const uint8_t *pk, size_t pk_len,
                                      const uint8_t *msg, size_t msg_len,
                                      const uint8_t *ctx, size_t ctx_len,
                                      const uint8_t *sig, size_t sig_len)
{
    const mldsa_params *p = params_of(a);

    if (p == NULL) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (pk == NULL || sig == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (ctx == NULL && ctx_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (ctx_len > 255u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (pk_len != p->pk_bytes || sig_len != p->sig_bytes) {
        return AEAD_ERR_INVALID_ARG;
    }
    return mldsa_verify(p, pk, msg, msg_len, ctx, ctx_len, sig, 1)
               ? AEAD_OK
               : AEAD_ERR_AUTH_FAILED;
}
