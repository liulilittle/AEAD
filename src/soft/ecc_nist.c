/*
 * ecc_nist.c -- ECDH and ECDSA over NIST P-256 (secp256r1) and P-384
 * (secp384r1).
 *
 * FIELD / SCALAR ARITHMETIC
 *   Values live in the shared aead_bn type from src/core/bn_internal.h, in
 *   Montgomery form, always exactly n limbs (4 for P-256, 6 for P-384) with no
 *   trimming.  bn_soft.c already provides a fixed-iteration Montgomery
 *   multiply, but it normalises the result with aead_bn_norm(), whose loop
 *   length depends on the value.  That is fine for RSA/DSA, where the code is
 *   unchanged, but for ECC it is a (small) value-dependent timing channel, so
 *   ecc_mul() below is a fixed-width CIOS multiply with a masked final
 *   subtraction and no normalisation.  Everything else is reused: aead_bn_mont
 *   for n0inv, aead_bn_from_be / to_be_fixed for encoding, aead_bn_add/sub/cmp
 *   for public arithmetic, and the aead_der_* codec from rsa_soft.c for the
 *   signature encoding.
 *
 * POINT ARITHMETIC
 *   Jacobian coordinates, dbl-2007-bl (valid because both curves have a = -3)
 *   and add-2007-bl.  The scalar-multiplication ladder uses a fixed 4-bit
 *   window, a table of 0..15 multiples built once, a masked linear-scan table
 *   lookup, and an addition that handles the point at infinity with masks
 *   instead of branches.  Every step count is fixed by the curve's bit length,
 *   so neither the loop bounds nor the memory access pattern depend on the
 *   scalar.  The equal-point case cannot occur inside the ladder: the
 *   accumulator coefficient is always at least 16 times the window digit after
 *   the first window, and both curves have prime order, so no intermediate
 *   multiple is the point at infinity.
 *
 *   Verification runs on public data only and additionally handles the
 *   equal-point and opposite-point cases explicitly.
 *
 * Copyright waived (CC0-1.0).
 */
#include <aead/aead_ecc.h>
#include <aead/aead_digest.h>

#include "../core/bn_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* 64x64 -> 128 multiplication                                         */
/* ------------------------------------------------------------------ */

#if defined(_MSC_VER) && defined(_M_X64) && !defined(__clang__)
#  include <intrin.h>
static void ecc_mul64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    *lo = _umul128(a, b, hi);
}
#elif defined(__SIZEOF_INT128__)
__extension__ typedef unsigned __int128 ecc_uint128;
static void ecc_mul64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    ecc_uint128 p = (ecc_uint128)a * (ecc_uint128)b;

    *lo = (uint64_t)p;
    *hi = (uint64_t)(p >> 64);
}
#else
static void ecc_mul64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    uint64_t a0 = a & 0xffffffffu;
    uint64_t a1 = a >> 32;
    uint64_t b0 = b & 0xffffffffu;
    uint64_t b1 = b >> 32;
    uint64_t p00 = a0 * b0;
    uint64_t p01 = a0 * b1;
    uint64_t p10 = a1 * b0;
    uint64_t p11 = a1 * b1;
    uint64_t mid = (p00 >> 32) + (p01 & 0xffffffffu) + (p10 & 0xffffffffu);

    *lo = (p00 & 0xffffffffu) | (mid << 32);
    *hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}
#endif

/* ================================================================== */
/* Curve parameters                                                    */
/* ================================================================== */

typedef struct curve_params {
    aead_ecc_curve id;
    uint32_t limbs;              /* 4 or 6 */
    uint32_t bytes;              /* 32 or 48 */
    const char *p_hex;
    const char *n_hex;
    const char *b_hex;
    const char *gx_hex;
    const char *gy_hex;
} curve_params;

static const curve_params cp_p256 = {
    AEAD_ECC_P256, 4u, 32u,
    /* p = 2^256 - 2^224 + 2^192 + 2^96 - 1 */
    "ffffffff00000001000000000000000000000000ffffffffffffffffffffffff",
    /* n */
    "ffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551",
    /* b */
    "5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b",
    /* Gx */
    "6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c296",
    /* Gy */
    "4fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5"
};

static const curve_params cp_p384 = {
    AEAD_ECC_P384, 6u, 48u,
    /* p = 2^384 - 2^128 - 2^96 + 2^32 - 1 */
    "fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffe"
    "ffffffff0000000000000000ffffffff",
    /* n */
    "ffffffffffffffffffffffffffffffffffffffffffffffffc7634d81f4372ddf"
    "581a0db248b0a77aecec196accc52973",
    /* b */
    "b3312fa7e23ee7e4988e056be3f82d19181d9c6efe8141120314088f5013875a"
    "c656398d8a2ed19d2a85c8edd3ec2aef",
    /* Gx */
    "aa87ca22be8b05378eb1c71ef320ad746e1d3b628ba79b9859f741e082542a38"
    "5502f25dbf55296c3a545e3872760ab7",
    /* Gy */
    "3617de4a96262c6f5d9e98bf9292dc29f8f41dbd289a147ce9da3113b5f0b8c0"
    "0a60b1ce1d7e819d7a431d7c90ea0e5f"
};

/* ================================================================== */
/* Fixed-width Montgomery arithmetic                                   */
/* ================================================================== */

typedef struct fctx {
    aead_bn m;              /* modulus, exactly n limbs */
    uint64_t n0inv;
    uint32_t n;
    uint32_t bytes;
    aead_bn r2;             /* R^2 mod m */
    aead_bn one;            /* R mod m (Montgomery form of 1) */
    uint8_t exp_inv[64];    /* m - 2, big endian */
    uint8_t exp_sqrt[64];   /* (m + 1) / 4, big endian; zero when unused */
} fctx;

static void hex_decode(const char *hex, uint8_t *out, size_t n)
{
    size_t i;

    for (i = 0u; i < n; i++) {
        unsigned hi = (unsigned)(hex[2u * i]);
        unsigned lo = (unsigned)(hex[2u * i + 1u]);
        unsigned hv;
        unsigned lv;

        if (hi >= (unsigned)'a') {
            hv = hi - (unsigned)'a' + 10u;
        } else if (hi >= (unsigned)'A') {
            hv = hi - (unsigned)'A' + 10u;
        } else {
            hv = hi - (unsigned)'0';
        }
        if (lo >= (unsigned)'a') {
            lv = lo - (unsigned)'a' + 10u;
        } else if (lo >= (unsigned)'A') {
            lv = lo - (unsigned)'A' + 10u;
        } else {
            lv = lo - (unsigned)'0';
        }
        out[i] = (uint8_t)((hv << 4) | lv);
    }
}

/* Zero-extend `a` to exactly `n` limbs.  Every aead_bn that reaches fadd /
 * fsub / fmul must be in this normal form, because those routines read
 * w[0 .. n) unconditionally. */
static void bn_set_limbs(aead_bn *a, uint32_t n)
{
    uint32_t i;

    if (a->n > n) {
        a->n = n;
    }
    for (i = a->n; i < n; i++) {
        a->w[i] = 0u;
    }
    a->n = n;
}

/* r = a*b*R^-1 mod m; inputs and output exactly f->n limbs, no normalisation. */
static void fmul(aead_bn *r, const aead_bn *a, const aead_bn *b,
                 const fctx *f)
{
    uint64_t t[AEAD_BN_LIMBS + 2u];
    uint32_t n = f->n;
    uint32_t i;
    uint32_t j;

    memset(t, 0, ((size_t)n + 2u) * sizeof(uint64_t));
    for (i = 0u; i < n; i++) {
        uint64_t av = a->w[i];
        uint64_t c = 0u;
        uint64_t s;
        uint64_t u;

        for (j = 0u; j < n; j++) {
            uint64_t ph;
            uint64_t pl;
            uint64_t s1;
            uint64_t c1;
            uint64_t s2;
            uint64_t c2;

            ecc_mul64(av, b->w[j], &ph, &pl);
            s1 = t[j] + pl;
            c1 = s1 < t[j] ? 1u : 0u;
            s2 = s1 + c;
            c2 = s2 < s1 ? 1u : 0u;
            t[j] = s2;
            c = ph + c1 + c2;
        }
        s = t[n] + c;
        t[n + 1u] += s < t[n] ? 1u : 0u;
        t[n] = s;

        u = t[0] * f->n0inv;
        c = 0u;
        for (j = 0u; j < n; j++) {
            uint64_t ph;
            uint64_t pl;
            uint64_t s1;
            uint64_t c1;
            uint64_t s2;
            uint64_t c2;

            ecc_mul64(u, f->m.w[j], &ph, &pl);
            s1 = t[j] + pl;
            c1 = s1 < t[j] ? 1u : 0u;
            s2 = s1 + c;
            c2 = s2 < s1 ? 1u : 0u;
            t[j] = s2;
            c = ph + c1 + c2;
        }
        s = t[n] + c;
        t[n + 1u] += s < t[n] ? 1u : 0u;
        t[n] = s;

        for (j = 0u; j + 1u <= n; j++) {
            t[j] = t[j + 1u];
        }
        t[n] = t[n + 1u];
        t[n + 1u] = 0u;
    }

    {
        uint64_t borrow = 0u;
        uint64_t sub[AEAD_BN_LIMBS + 2u];
        uint64_t mask;

        for (j = 0u; j <= n; j++) {
            uint64_t mv = j < n ? f->m.w[j] : 0u;
            uint64_t lt = t[j] < mv ? 1u : 0u;
            uint64_t eq = t[j] == mv ? 1u : 0u;

            sub[j] = t[j] - mv - borrow;
            borrow = lt | (eq & borrow);
        }
        mask = (uint64_t)0 - (borrow ^ 1u);
        for (j = 0u; j < n; j++) {
            r->w[j] = (sub[j] & mask) | (t[j] & ~mask);
        }
        r->n = n;
    }
}

static void fsqr(aead_bn *r, const aead_bn *a, const fctx *f)
{
    fmul(r, a, a, f);
}

/* r = a + b mod m; inputs and output exactly f->n limbs. */
static void fadd(aead_bn *r, const aead_bn *a, const aead_bn *b,
                 const fctx *f)
{
    uint32_t n = f->n;
    uint64_t t[AEAD_BN_LIMBS + 1u];
    uint64_t sub[AEAD_BN_LIMBS + 1u];
    uint64_t carry = 0u;
    uint64_t borrow = 0u;
    uint64_t mask;
    uint32_t j;

    for (j = 0u; j < n; j++) {
        uint64_t s = a->w[j] + b->w[j];
        uint64_t c1 = s < a->w[j] ? 1u : 0u;
        uint64_t s2 = s + carry;
        uint64_t c2 = s2 < s ? 1u : 0u;

        t[j] = s2;
        carry = c1 | c2;
    }
    t[n] = carry;
    for (j = 0u; j <= n; j++) {
        uint64_t mv = j < n ? f->m.w[j] : 0u;
        uint64_t lt = t[j] < mv ? 1u : 0u;
        uint64_t eq = t[j] == mv ? 1u : 0u;

        sub[j] = t[j] - mv - borrow;
        borrow = lt | (eq & borrow);
    }
    mask = (uint64_t)0 - (borrow ^ 1u);
    for (j = 0u; j < n; j++) {
        r->w[j] = (sub[j] & mask) | (t[j] & ~mask);
    }
    r->n = n;
}

/* r = a - b mod m. */
static void fsub(aead_bn *r, const aead_bn *a, const aead_bn *b,
                 const fctx *f)
{
    uint32_t n = f->n;
    uint64_t d[AEAD_BN_LIMBS];
    uint64_t sum[AEAD_BN_LIMBS];
    uint64_t borrow = 0u;
    uint64_t carry = 0u;
    uint64_t mask;
    uint32_t j;

    for (j = 0u; j < n; j++) {
        uint64_t t = a->w[j] - b->w[j] - borrow;
        uint64_t lt = a->w[j] < b->w[j] ? 1u : 0u;
        uint64_t eq = a->w[j] == b->w[j] ? 1u : 0u;

        d[j] = t;
        borrow = lt | (eq & borrow);
    }
    for (j = 0u; j < n; j++) {
        uint64_t s = d[j] + f->m.w[j];
        uint64_t c1 = s < d[j] ? 1u : 0u;
        uint64_t s2 = s + carry;
        uint64_t c2 = s2 < s ? 1u : 0u;

        sum[j] = s2;
        carry = c1 | c2;
    }
    mask = (uint64_t)0 - borrow;
    for (j = 0u; j < n; j++) {
        r->w[j] = (sum[j] & mask) | (d[j] & ~mask);
    }
    r->n = n;
}

/* 1 when a == 0, else 0.  Fixed work over f->n limbs. */
static int f_is_zero(const aead_bn *a, const fctx *f)
{
    uint64_t acc = 0u;
    uint32_t i;

    for (i = 0u; i < f->n; i++) {
        acc |= a->w[i];
    }
    return acc == 0u ? 1 : 0;
}

/* 1 when a == b, else 0 (public data). */
static int f_eq(const aead_bn *a, const aead_bn *b, const fctx *f)
{
    uint64_t acc = 0u;
    uint32_t i;

    for (i = 0u; i < f->n; i++) {
        acc |= a->w[i] ^ b->w[i];
    }
    return acc == 0u ? 1 : 0;
}

/* r = (bit ? a : b). */
static void f_select(aead_bn *r, const aead_bn *a, const aead_bn *b,
                     uint64_t bit, const fctx *f)
{
    uint64_t mask = (uint64_t)0 - (bit & 1u);
    uint32_t i;

    for (i = 0u; i < f->n; i++) {
        r->w[i] = (a->w[i] & mask) | (b->w[i] & ~mask);
    }
    r->n = f->n;
}

/* out = a^exp for a public exponent given as big-endian bytes. */
static void fpow(aead_bn *out, const aead_bn *a, const uint8_t *exp,
                 uint32_t exp_bytes, const fctx *f)
{
    aead_bn acc;
    aead_bn base;
    uint32_t i;
    int b;

    aead_bn_copy(&acc, &f->one);
    aead_bn_copy(&base, a);
    for (i = 0u; i < exp_bytes; i++) {
        for (b = 7; b >= 0; b--) {
            fsqr(&acc, &acc, f);
            if (((exp[i] >> b) & 1u) != 0u) {
                fmul(&acc, &acc, &base, f);
            }
        }
    }
    aead_bn_copy(out, &acc);
}

static void f_inv(aead_bn *out, const aead_bn *a, const fctx *f)
{
    fpow(out, a, f->exp_inv, f->bytes, f);
}

/* Convert a big-endian integer < 2^(8*bytes) to Montgomery form mod m. */
static void f_from_be(aead_bn *r, const uint8_t *be, const fctx *f)
{
    aead_bn t;

    aead_bn_from_be(&t, be, f->bytes);
    if (aead_bn_cmp(&t, &f->m) >= 0) {
        aead_bn_mod(&t, &t, &f->m);
    }
    bn_set_limbs(&t, f->n);
    fmul(r, &t, &f->r2, f);
}

/* Montgomery form -> big-endian, exactly f->bytes. */
static void f_to_be(uint8_t *out, const aead_bn *a, const fctx *f)
{
    aead_bn t;
    aead_bn one;

    aead_bn_set_u64(&one, 1u);
    fmul(&t, a, &one, f);
    (void)aead_bn_to_be_fixed(out, f->bytes, &t);
}

static int fctx_init(fctx *f, const uint8_t *modulus, uint32_t limbs,
                     uint32_t bytes, int want_sqrt)
{
    aead_bn one;
    aead_bn two;
    aead_bn t;
    uint32_t i;

    aead_bn_from_be(&f->m, modulus, bytes);
    if (f->m.n != limbs) {
        return -1;
    }
    f->n = limbs;
    f->bytes = bytes;
    {
        uint64_t x = 1u;
        unsigned k;

        for (k = 0u; k < 7u; k++) {
            x *= 2u - f->m.w[0] * x;
        }
        f->n0inv = (uint64_t)0 - x;
    }

    /* one = R mod m by doubling 1 exactly 64*limbs times. */
    aead_bn_set_u64(&one, 1u);
    bn_set_limbs(&one, limbs);
    aead_bn_copy(&t, &one);
    for (i = 0u; i < 64u * limbs; i++) {
        fadd(&t, &t, &t, f);
    }
    aead_bn_copy(&f->one, &t);
    bn_set_limbs(&f->one, limbs);

    /* r2 = (R mod m)^2 mod m, using ordinary (public) arithmetic. */
    aead_bn_mul(&t, &f->one, &f->one);
    aead_bn_mod(&t, &t, &f->m);
    bn_set_limbs(&t, limbs);
    aead_bn_copy(&f->r2, &t);

    /* exp_inv = m - 2 */
    aead_bn_set_u64(&two, 2u);
    (void)aead_bn_sub(&t, &f->m, &two);
    (void)aead_bn_to_be_fixed(f->exp_inv, bytes, &t);

    memset(f->exp_sqrt, 0, sizeof(f->exp_sqrt));
    if (want_sqrt != 0) {
        aead_bn_set_u64(&one, 1u);
        (void)aead_bn_add(&t, &f->m, &one);
        aead_bn_shr(&t, &t, 2u);
        (void)aead_bn_to_be_fixed(f->exp_sqrt, bytes, &t);
    }
    return 0;
}

/* ================================================================== */
/* Jacobian points                                                     */
/* ================================================================== */

typedef struct pt {
    aead_bn X;
    aead_bn Y;
    aead_bn Z;
} pt;

static void pt_inf(pt *r, const fctx *f)
{
    aead_bn_zero(&r->X);
    aead_bn_zero(&r->Y);
    aead_bn_zero(&r->Z);
    bn_set_limbs(&r->X, f->n);
    bn_set_limbs(&r->Y, f->n);
    bn_set_limbs(&r->Z, f->n);
}

static int pt_is_inf(const pt *p, const fctx *f)
{
    return f_is_zero(&p->Z, f);
}

static void pt_select(pt *r, const pt *a, const pt *b, uint64_t bit,
                      const fctx *f)
{
    f_select(&r->X, &a->X, &b->X, bit, f);
    f_select(&r->Y, &a->Y, &b->Y, bit, f);
    f_select(&r->Z, &a->Z, &b->Z, bit, f);
}

/* dbl-2007-bl, valid for a = -3.  The point at infinity maps to itself. */
static void pt_double(pt *r, const pt *p, const fctx *f)
{
    aead_bn delta;
    aead_bn gamma;
    aead_bn beta;
    aead_bn alpha;
    aead_bn t;
    aead_bn t2;
    aead_bn x3;
    aead_bn y3;
    aead_bn z3;

    fsqr(&delta, &p->Z, f);                /* delta = Z^2            */
    fsqr(&gamma, &p->Y, f);                /* gamma = Y^2            */
    fmul(&beta, &p->X, &gamma, f);         /* beta  = X*gamma        */

    fadd(&t, &p->X, &delta, f);  /* X + delta              */
    fsub(&t2, &p->X, &delta, f);  /* X - delta              */
    fmul(&alpha, &t, &t2, f);
    fadd(&t, &alpha, &alpha, f);
    fadd(&alpha, &t, &alpha, f);  /* alpha = 3*(X-d)(X+d)   */

    fsqr(&x3, &alpha, f);                  /* alpha^2                */
    fadd(&t, &beta, &beta, f);
    fadd(&t, &t, &t, f);
    fadd(&t, &t, &t, f);  /* 8*beta                 */
    fsub(&x3, &x3, &t, f);                 /* X3 = alpha^2 - 8*beta  */

    fadd(&t, &p->Y, &p->Z, f);
    fsqr(&z3, &t, f);
    fsub(&z3, &z3, &gamma, f);
    fsub(&z3, &z3, &delta, f);             /* Z3 = (Y+Z)^2-g-d       */

    fadd(&t, &beta, &beta, f);
    fadd(&t, &t, &t, f);  /* 4*beta                 */
    fsub(&t, &t, &x3, f);                  /* 4*beta - X3            */
    fmul(&y3, &alpha, &t, f);
    fsqr(&t, &gamma, f);                   /* gamma^2                */
    fadd(&t, &t, &t, f);
    fadd(&t, &t, &t, f);
    fadd(&t, &t, &t, f);  /* 8*gamma^2              */
    fsub(&y3, &y3, &t, f);                 /* Y3                     */

    aead_bn_copy(&r->X, &x3);
    aead_bn_copy(&r->Y, &y3);
    aead_bn_copy(&r->Z, &z3);
}

/* add-2007-bl.  Requires P != Q and neither at infinity. */
static void pt_add_raw(pt *r, const pt *p, const pt *q, const fctx *f)
{
    aead_bn z1z1;
    aead_bn z2z2;
    aead_bn u1;
    aead_bn u2;
    aead_bn s1;
    aead_bn s2;
    aead_bn h;
    aead_bn i;
    aead_bn j;
    aead_bn rr;
    aead_bn v;
    aead_bn t;
    aead_bn x3;
    aead_bn y3;
    aead_bn z3;

    fsqr(&z1z1, &p->Z, f);
    fsqr(&z2z2, &q->Z, f);
    fmul(&u1, &p->X, &z2z2, f);
    fmul(&u2, &q->X, &z1z1, f);
    fmul(&s1, &p->Y, &q->Z, f);
    fmul(&s1, &s1, &z2z2, f);
    fmul(&s2, &q->Y, &p->Z, f);
    fmul(&s2, &s2, &z1z1, f);

    fsub(&h, &u2, &u1, f);
    fadd(&i, &h, &h, f);
    fsqr(&i, &i, f);
    fmul(&j, &h, &i, f);
    fsub(&rr, &s2, &s1, f);
    fadd(&rr, &rr, &rr, f);
    fmul(&v, &u1, &i, f);

    fsqr(&x3, &rr, f);
    fsub(&x3, &x3, &j, f);
    fadd(&t, &v, &v, f);
    fsub(&x3, &x3, &t, f);

    fsub(&t, &v, &x3, f);
    fmul(&y3, &rr, &t, f);
    fmul(&t, &s1, &j, f);
    fadd(&t, &t, &t, f);
    fsub(&y3, &y3, &t, f);

    fadd(&t, &p->Z, &q->Z, f);
    fsqr(&z3, &t, f);
    fsub(&z3, &z3, &z1z1, f);
    fsub(&z3, &z3, &z2z2, f);
    fmul(&z3, &z3, &h, f);

    aead_bn_copy(&r->X, &x3);
    aead_bn_copy(&r->Y, &y3);
    aead_bn_copy(&r->Z, &z3);
}

/* P + Q with the point at infinity handled by masks, never by a branch. */
static void pt_add(pt *r, const pt *p, const pt *q, const fctx *f)
{
    pt sum;
    uint64_t pinf;
    uint64_t qinf;

    pt_add_raw(&sum, p, q, f);
    pinf = (uint64_t)(pt_is_inf(p, f) != 0 ? 1u : 0u);
    qinf = (uint64_t)(pt_is_inf(q, f) != 0 ? 1u : 0u);
    pt_select(&sum, q, &sum, pinf, f);
    pt_select(&sum, p, &sum, qinf, f);
    aead_bn_copy(&r->X, &sum.X);
    aead_bn_copy(&r->Y, &sum.Y);
    aead_bn_copy(&r->Z, &sum.Z);
}

/* Public-data addition for verification: handles all cases. */
static void pt_add_full(pt *r, const pt *p, const pt *q, const fctx *f)
{
    if (pt_is_inf(p, f) != 0) {
        aead_bn_copy(&r->X, &q->X);
        aead_bn_copy(&r->Y, &q->Y);
        aead_bn_copy(&r->Z, &q->Z);
        return;
    }
    if (pt_is_inf(q, f) != 0) {
        aead_bn_copy(&r->X, &p->X);
        aead_bn_copy(&r->Y, &p->Y);
        aead_bn_copy(&r->Z, &p->Z);
        return;
    }
    {
        aead_bn z1z1;
        aead_bn z2z2;
        aead_bn u1;
        aead_bn u2;
        aead_bn s1;
        aead_bn s2;

        fsqr(&z1z1, &p->Z, f);
        fsqr(&z2z2, &q->Z, f);
        fmul(&u1, &p->X, &z2z2, f);
        fmul(&u2, &q->X, &z1z1, f);
        fmul(&s1, &p->Y, &q->Z, f);
        fmul(&s1, &s1, &z2z2, f);
        fmul(&s2, &q->Y, &p->Z, f);
        fmul(&s2, &s2, &z1z1, f);
        if (f_eq(&u1, &u2, f) != 0) {
            if (f_eq(&s1, &s2, f) != 0) {
                pt_double(r, p, f);
            } else {
                pt_inf(r, f);
            }
            return;
        }
    }
    pt_add_raw(r, p, q, f);
}

static void pt_from_affine(pt *r, const aead_bn *x, const aead_bn *y,
                           const fctx *f)
{
    aead_bn_copy(&r->X, x);
    aead_bn_copy(&r->Y, y);
    aead_bn_copy(&r->Z, &f->one);
}

static void pt_to_affine(aead_bn *x, aead_bn *y, const pt *p, const fctx *f)
{
    aead_bn zi;
    aead_bn zi2;
    aead_bn t;

    f_inv(&zi, &p->Z, f);
    fsqr(&zi2, &zi, f);
    fmul(&t, &p->X, &zi2, f);
    aead_bn_copy(x, &t);
    fmul(&zi2, &zi2, &zi, f);
    fmul(&t, &p->Y, &zi2, f);
    aead_bn_copy(y, &t);
}

/* ================================================================== */
/* Curve context and scalar multiplication                             */
/* ================================================================== */

typedef struct ectx {
    fctx f;
    fctx s;
    aead_bn a_m;
    aead_bn b_m;
    aead_bn n_bn;
    pt g;
    uint32_t nbits;
} ectx;

#define ECC_WINDOW 4u
#define ECC_TABLE  (1u << ECC_WINDOW)

static int ectx_init(ectx *ec, const curve_params *cp)
{
    uint8_t p[48];
    uint8_t n[48];
    uint8_t b[48];
    uint8_t gx[48];
    uint8_t gy[48];
    aead_bn three;
    aead_bn x;
    aead_bn y;

    memset(p, 0, sizeof(p));
    memset(n, 0, sizeof(n));
    memset(b, 0, sizeof(b));
    memset(gx, 0, sizeof(gx));
    memset(gy, 0, sizeof(gy));
    hex_decode(cp->p_hex, p, cp->bytes);
    hex_decode(cp->n_hex, n, cp->bytes);
    hex_decode(cp->b_hex, b, cp->bytes);
    hex_decode(cp->gx_hex, gx, cp->bytes);
    hex_decode(cp->gy_hex, gy, cp->bytes);

    if (fctx_init(&ec->f, p, cp->limbs, cp->bytes, 1) != 0) {
        return -1;
    }
    if (fctx_init(&ec->s, n, cp->limbs, cp->bytes, 0) != 0) {
        return -1;
    }
    aead_bn_from_be(&ec->n_bn, n, cp->bytes);
    ec->nbits = aead_bn_bits(&ec->n_bn);

    /* a = p - 3 */
    aead_bn_set_u64(&three, 3u);
    {
        aead_bn pm3;

        (void)aead_bn_sub(&pm3, &ec->f.m, &three);
        bn_set_limbs(&pm3, ec->f.n);
        fmul(&ec->a_m, &pm3, &ec->f.r2, &ec->f);
    }
    f_from_be(&ec->b_m, b, &ec->f);
    f_from_be(&x, gx, &ec->f);
    f_from_be(&y, gy, &ec->f);
    pt_from_affine(&ec->g, &x, &y, &ec->f);
    return 0;
}

/* k*base, fixed 4-bit window.  `k` must be non-zero and < order. */
static void pt_mul(pt *out, const pt *base, const aead_bn *k, const ectx *ec)
{
    const fctx *f = &ec->f;
    pt tbl[ECC_TABLE];
    pt acc;
    pt sel;
    uint32_t windows = ec->nbits / ECC_WINDOW;
    uint32_t w;
    uint32_t t;
    uint32_t j;

    pt_inf(&tbl[0], f);
    aead_bn_copy(&tbl[1].X, &base->X);
    aead_bn_copy(&tbl[1].Y, &base->Y);
    aead_bn_copy(&tbl[1].Z, &base->Z);
    pt_double(&tbl[2], base, f);
    for (j = 3u; j < ECC_TABLE; j++) {
        pt_add(&tbl[j], &tbl[j - 1u], base, f);
    }

    pt_inf(&acc, f);
    for (w = windows; w-- > 0u;) {
        uint32_t bitpos = w * ECC_WINDOW;
        uint32_t digit = 0u;
        uint64_t onehot;

        for (t = 0u; t < ECC_WINDOW; t++) {
            digit = (digit << 1) |
                    (uint32_t)(aead_bn_bit(k, bitpos + (ECC_WINDOW - 1u - t))
                                   ? 1u
                                   : 0u);
        }
        for (t = 0u; t < ECC_WINDOW; t++) {
            pt_double(&acc, &acc, f);
        }
        pt_inf(&sel, f);
        for (j = 0u; j < ECC_TABLE; j++) {
            onehot = (uint64_t)(j == digit ? 1u : 0u);
            pt_select(&sel, &tbl[j], &sel, onehot, f);
        }
        pt_add(&acc, &acc, &sel, f);
    }
    aead_bn_copy(&out->X, &acc.X);
    aead_bn_copy(&out->Y, &acc.Y);
    aead_bn_copy(&out->Z, &acc.Z);
}

/* ================================================================== */
/* Curve helpers                                                       */
/* ================================================================== */

static const curve_params *params_of(aead_ecc_curve c)
{
    if (c == AEAD_ECC_P256) {
        return &cp_p256;
    }
    if (c == AEAD_ECC_P384) {
        return &cp_p384;
    }
    return NULL;
}

static int nist_init(aead_ecc_curve c, ectx *ec)
{
    const curve_params *cp = params_of(c);

    if (cp == NULL) {
        return -1;
    }
    return ectx_init(ec, cp);
}

/* Reject a scalar that is zero or >= the group order. */
static int scalar_ok(const aead_bn *k, const ectx *ec)
{
    return !aead_bn_is_zero(k) && aead_bn_cmp(k, &ec->n_bn) < 0;
}

static int bytes_are_zero(const uint8_t *p, size_t n)
{
    uint8_t acc = 0u;
    size_t i;

    for (i = 0u; i < n; i++) {
        acc |= p[i];
    }
    return acc == 0u ? 1 : 0;
}

/* Decode a SEC1 public key (uncompressed or compressed) into an affine point.
 * Returns 0 on success, -1 on any malformed or off-curve input. */
static int pub_decode(const uint8_t *in, size_t in_len, const ectx *ec,
                      aead_bn *x, aead_bn *y)
{
    const fctx *f = &ec->f;
    uint32_t n = f->bytes;
    aead_bn rhs;
    aead_bn t;
    aead_bn yy;
    uint8_t tag;

    if (in_len == (size_t)n * 2u + 1u) {
        tag = in[0];
        if (tag != 0x04u) {
            return -1;
        }
        f_from_be(x, in + 1, f);
        f_from_be(y, in + 1u + n, f);
        return 0;
    }
    if (in_len == (size_t)n + 1u) {
        tag = in[0];
        if (tag != 0x02u && tag != 0x03u) {
            return -1;
        }
        f_from_be(x, in + 1, f);
        /* rhs = x^3 + a*x + b */
        fsqr(&t, x, f);
        fmul(&t, &t, x, f);
        fmul(&rhs, &ec->a_m, x, f);
        fadd(&rhs, &rhs, &t, f);
        fadd(&rhs, &rhs, &ec->b_m, f);
        fpow(&yy, &rhs, f->exp_sqrt, f->bytes, f);
        fsqr(&t, &yy, f);
        if (!f_eq(&t, &rhs, f)) {
            return -1;
        }
        /* Choose the root with the requested parity. */
        {
            uint8_t enc[48];
            unsigned parity;

            f_to_be(enc, &yy, f);
            parity = (unsigned)(enc[n - 1u] & 1u);
            if (parity != (unsigned)(tag & 1u)) {
                /* -y = 0 - y */
                aead_bn zero;

                aead_bn_zero(&zero);
                bn_set_limbs(&zero, f->n);
                fsub(&yy, &zero, &yy, f);
            }
        }
        aead_bn_copy(y, &yy);
        return 0;
    }
    return -1;
}

/* 1 when (x, y) satisfies y^2 = x^3 + a*x + b. */
static int affine_on_curve(const aead_bn *x, const aead_bn *y, const ectx *ec)
{
    const fctx *f = &ec->f;
    aead_bn lhs;
    aead_bn rhs;
    aead_bn t;

    fsqr(&lhs, y, f);
    fsqr(&t, x, f);
    fmul(&rhs, &t, x, f);
    fmul(&t, &ec->a_m, x, f);
    fadd(&rhs, &rhs, &t, f);
    fadd(&rhs, &rhs, &ec->b_m, f);
    return f_eq(&lhs, &rhs, f);
}

/* ================================================================== */
/* Size / name metadata                                                */
/* ================================================================== */

size_t aead_ecc_priv_bytes(aead_ecc_curve c)
{
    switch (c) {
    case AEAD_ECC_X25519:
        return 32u;
    case AEAD_ECC_X448:
        return 56u;
    case AEAD_ECC_P256:
        return 32u;
    case AEAD_ECC_P384:
        return 48u;
    default:
        return 0u;
    }
}

size_t aead_ecc_pub_bytes(aead_ecc_curve c)
{
    switch (c) {
    case AEAD_ECC_X25519:
        return 32u;
    case AEAD_ECC_X448:
        return 56u;
    case AEAD_ECC_P256:
        return 65u;
    case AEAD_ECC_P384:
        return 97u;
    default:
        return 0u;
    }
}

size_t aead_ecc_shared_bytes(aead_ecc_curve c)
{
    switch (c) {
    case AEAD_ECC_X25519:
        return 32u;
    case AEAD_ECC_X448:
        return 56u;
    case AEAD_ECC_P256:
        return 32u;
    case AEAD_ECC_P384:
        return 48u;
    default:
        return 0u;
    }
}

const char *aead_ecc_curve_name(aead_ecc_curve c)
{
    switch (c) {
    case AEAD_ECC_X25519:
        return "X25519";
    case AEAD_ECC_X448:
        return "X448";
    case AEAD_ECC_P256:
        return "P-256";
    case AEAD_ECC_P384:
        return "P-384";
    case AEAD_ECC_NONE:
        return "NONE";
    default:
        return "INVALID";
    }
}

int aead_ecc_supported(aead_ecc_curve c)
{
    return c > AEAD_ECC_NONE && c < AEAD_ECC_COUNT ? 1 : 0;
}

/* ================================================================== */
/* Key generation and ECDH                                             */
/* ================================================================== */

static aead_status nist_priv_check(aead_ecc_curve c, const uint8_t *priv,
                                   ectx *ec, aead_bn *d)
{
    if (nist_init(c, ec) != 0) {
        return AEAD_ERR_INTERNAL;
    }
    aead_bn_from_be(d, priv, ec->f.bytes);
    if (!scalar_ok(d, ec)) {
        return AEAD_ERR_INVALID_ARG;
    }
    return AEAD_OK;
}

aead_status aead_ecc_pub_from_priv(aead_ecc_curve c, const uint8_t *priv,
                                   uint8_t *pub)
{
    ectx ec;
    aead_bn d;
    aead_bn x;
    aead_bn y;
    pt q;
    aead_status st;

    if (priv == NULL || pub == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (c == AEAD_ECC_X25519) {
        uint8_t base[32];

        memset(base, 0, sizeof(base));
        base[0] = 9u;
        st = aead_ecc_x25519(pub, priv, base);
        return st;
    }
    if (c == AEAD_ECC_X448) {
        uint8_t base[56];

        memset(base, 0, sizeof(base));
        base[0] = 5u;
        return aead_ecc_x448(pub, priv, base);
    }
    st = nist_priv_check(c, priv, &ec, &d);
    if (st != AEAD_OK) {
        return st;
    }
    pt_mul(&q, &ec.g, &d, &ec);
    if (pt_is_inf(&q, &ec.f) != 0) {
        return AEAD_ERR_INTERNAL;
    }
    pt_to_affine(&x, &y, &q, &ec.f);
    pub[0] = 0x04u;
    f_to_be(pub + 1, &x, &ec.f);
    f_to_be(pub + 1u + ec.f.bytes, &y, &ec.f);
    aead_secure_zero(&d, sizeof(d));
    return AEAD_OK;
}

aead_status aead_ecc_keygen(aead_ecc_curve c, uint8_t *priv, uint8_t *pub)
{
    size_t pbytes = aead_ecc_priv_bytes(c);
    unsigned guard;

    if (priv == NULL || pub == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (pbytes == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (c == AEAD_ECC_X25519 || c == AEAD_ECC_X448) {
        if (aead_bn_random(priv, pbytes) != 0) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        return aead_ecc_pub_from_priv(c, priv, pub);
    }
    for (guard = 0u; guard < 1000u; guard++) {
        ectx ec;
        aead_bn d;
        aead_status st;

        if (aead_bn_random(priv, pbytes) != 0) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        st = nist_priv_check(c, priv, &ec, &d);
        if (st == AEAD_ERR_INVALID_ARG) {
            continue;
        }
        if (st != AEAD_OK) {
            return st;
        }
        return aead_ecc_pub_from_priv(c, priv, pub);
    }
    return AEAD_ERR_INTERNAL;
}

aead_status aead_ecc_keygen_derand(aead_ecc_curve c, const uint8_t *seed,
                                   size_t seed_len, uint8_t *priv,
                                   uint8_t *pub)
{
    size_t pbytes = aead_ecc_priv_bytes(c);

    if (seed == NULL || priv == NULL || pub == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (pbytes == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (seed_len < pbytes) {
        return AEAD_ERR_INVALID_ARG;
    }
    memcpy(priv, seed, pbytes);
    if (c == AEAD_ECC_P256 || c == AEAD_ECC_P384) {
        ectx ec;
        aead_bn d;
        aead_bn one;
        uint32_t i;

        if (nist_init(c, &ec) != 0) {
            return AEAD_ERR_INTERNAL;
        }
        /* Reduce into [1, n-1]: zero becomes one, >= n is reduced mod n. */
        aead_bn_from_be(&d, priv, ec.f.bytes);
        if (aead_bn_cmp(&d, &ec.n_bn) >= 0) {
            aead_bn_mod(&d, &d, &ec.n_bn);
        }
        if (aead_bn_is_zero(&d)) {
            aead_bn_set_u64(&one, 1u);
            aead_bn_copy(&d, &one);
        }
        (void)aead_bn_to_be_fixed(priv, ec.f.bytes, &d);
        for (i = 0u; i < ec.f.bytes; i++) {
            priv[i] = (uint8_t)(priv[i]);
        }
    }
    return aead_ecc_pub_from_priv(c, priv, pub);
}

aead_status aead_ecc_ecdh(aead_ecc_curve c, const uint8_t *priv,
                          const uint8_t *peer_pub, uint8_t *shared)
{
    if (priv == NULL || peer_pub == NULL || shared == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (c == AEAD_ECC_X25519) {
        aead_status st = aead_ecc_x25519(shared, priv, peer_pub);

        if (st != AEAD_OK) {
            return st;
        }
        if (bytes_are_zero(shared, 32u) != 0) {
            aead_secure_zero(shared, 32u);
            return AEAD_ERR_AUTH_FAILED;
        }
        return AEAD_OK;
    }
    if (c == AEAD_ECC_X448) {
        aead_status st = aead_ecc_x448(shared, priv, peer_pub);

        if (st != AEAD_OK) {
            return st;
        }
        if (bytes_are_zero(shared, 56u) != 0) {
            aead_secure_zero(shared, 56u);
            return AEAD_ERR_AUTH_FAILED;
        }
        return AEAD_OK;
    }
    if (c == AEAD_ECC_P256 || c == AEAD_ECC_P384) {
        ectx ec;
        aead_bn d;
        aead_bn qx;
        aead_bn qy;
        aead_bn x;
        aead_bn y;
        pt q;
        pt r;
        aead_status st;
        size_t pub_len;

        st = nist_priv_check(c, priv, &ec, &d);
        if (st != AEAD_OK) {
            return st;
        }
        /* The caller passes a pointer only, so the SEC1 tag selects the
         * length: 0x04 is the fixed uncompressed size, 0x02/0x03 the
         * compressed one.  A tag of 0x04 with a shorter buffer is the
         * caller's contract violation; the API documents the required
         * capacity. */
        pub_len = (peer_pub[0] == 0x02u || peer_pub[0] == 0x03u)
                      ? (size_t)ec.f.bytes + 1u
                      : aead_ecc_pub_bytes(c);
        if (pub_decode(peer_pub, pub_len, &ec, &qx, &qy) != 0) {
            return AEAD_ERR_AUTH_FAILED;
        }
        if (affine_on_curve(&qx, &qy, &ec) == 0) {
            return AEAD_ERR_AUTH_FAILED;
        }
        pt_from_affine(&q, &qx, &qy, &ec.f);
        pt_mul(&r, &q, &d, &ec);
        if (pt_is_inf(&r, &ec.f) != 0) {
            return AEAD_ERR_AUTH_FAILED;
        }
        pt_to_affine(&x, &y, &r, &ec.f);
        f_to_be(shared, &x, &ec.f);
        aead_secure_zero(&d, sizeof(d));
        return AEAD_OK;
    }
    return AEAD_ERR_INVALID_ARG;
}

/* ================================================================== */
/* Public key validation / SEC1 compression                            */
/* ================================================================== */

aead_status aead_ecc_pub_check(aead_ecc_curve c, const uint8_t *pub)
{
    if (pub == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (c == AEAD_ECC_X25519) {
        uint8_t u[32];
        uint32_t i;
        uint8_t acc = 0u;

        memcpy(u, pub, 32u);
        u[31] &= 127u;
        for (i = 0u; i < 32u; i++) {
            acc |= u[i];
        }
        return acc != 0u ? AEAD_OK : AEAD_ERR_AUTH_FAILED;
    }
    if (c == AEAD_ECC_X448) {
        uint8_t u[56];
        uint32_t i;
        uint8_t acc = 0u;

        memcpy(u, pub, 56u);
        for (i = 0u; i < 56u; i++) {
            acc |= u[i];
        }
        return acc != 0u ? AEAD_OK : AEAD_ERR_AUTH_FAILED;
    }
    if (c == AEAD_ECC_P256 || c == AEAD_ECC_P384) {
        ectx ec;
        aead_bn x;
        aead_bn y;
        size_t len = aead_ecc_pub_bytes(c);

        if (nist_init(c, &ec) != 0) {
            return AEAD_ERR_INTERNAL;
        }
        if (pub_decode(pub, len, &ec, &x, &y) != 0) {
            return AEAD_ERR_AUTH_FAILED;
        }
        if (affine_on_curve(&x, &y, &ec) == 0) {
            return AEAD_ERR_AUTH_FAILED;
        }
        /* The point at infinity has no affine encoding, and both curves have
         * cofactor 1, so this is the complete validation. */
        return AEAD_OK;
    }
    return AEAD_ERR_INVALID_ARG;
}

aead_status aead_ecc_point_compress(aead_ecc_curve c, const uint8_t *pub,
                                    uint8_t *out, size_t out_cap,
                                    size_t *out_len)
{
    ectx ec;
    aead_bn x;
    aead_bn y;
    uint8_t enc[48];

    if (pub == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (c != AEAD_ECC_P256 && c != AEAD_ECC_P384) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (nist_init(c, &ec) != 0) {
        return AEAD_ERR_INTERNAL;
    }
    if (out_cap < (size_t)ec.f.bytes + 1u) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (pub_decode(pub, aead_ecc_pub_bytes(c), &ec, &x, &y) != 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    f_to_be(enc, &y, &ec.f);
    out[0] = (uint8_t)(0x02u | (unsigned)(enc[ec.f.bytes - 1u] & 1u));
    f_to_be(out + 1, &x, &ec.f);
    if (out_len != NULL) {
        *out_len = (size_t)ec.f.bytes + 1u;
    }
    return AEAD_OK;
}

aead_status aead_ecc_point_decompress(aead_ecc_curve c, const uint8_t *in,
                                      size_t in_len, uint8_t *pub,
                                      size_t pub_cap)
{
    ectx ec;
    aead_bn x;
    aead_bn y;

    if (in == NULL || pub == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (c != AEAD_ECC_P256 && c != AEAD_ECC_P384) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (nist_init(c, &ec) != 0) {
        return AEAD_ERR_INTERNAL;
    }
    if (pub_cap < aead_ecc_pub_bytes(c)) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (in_len == aead_ecc_pub_bytes(c)) {
        memcpy(pub, in, in_len);
        return AEAD_OK;
    }
    if (pub_decode(in, in_len, &ec, &x, &y) != 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (affine_on_curve(&x, &y, &ec) == 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    pub[0] = 0x04u;
    f_to_be(pub + 1, &x, &ec.f);
    f_to_be(pub + 1u + ec.f.bytes, &y, &ec.f);
    return AEAD_OK;
}

/* ================================================================== */
/* ECDSA                                                               */
/* ================================================================== */

static aead_digest_alg hash_to_digest(aead_hash_alg h)
{
    switch (h) {
    case AEAD_HASH_SHA1:
        return AEAD_DIGEST_SHA1;
    case AEAD_HASH_SHA224:
        return AEAD_DIGEST_SHA224;
    case AEAD_HASH_SHA256:
        return AEAD_DIGEST_SHA256;
    case AEAD_HASH_SHA384:
        return AEAD_DIGEST_SHA384;
    case AEAD_HASH_SHA512:
        return AEAD_DIGEST_SHA512;
    default:
        return AEAD_DIGEST_NONE;
    }
}

static size_t hash_block_bytes(aead_hash_alg h)
{
    switch (h) {
    case AEAD_HASH_SHA1:
    case AEAD_HASH_SHA224:
    case AEAD_HASH_SHA256:
        return 64u;
    case AEAD_HASH_SHA384:
    case AEAD_HASH_SHA512:
        return 128u;
    default:
        return 0u;
    }
}

typedef struct ec_hmac {
    aead_digest_ctx inner;
    uint8_t opad[128];
    aead_hash_alg hash;
} ec_hmac;

static aead_status hm_start(ec_hmac *m, aead_hash_alg hash, const uint8_t *key,
                            size_t key_len)
{
    uint8_t k0[128];
    uint8_t ipad[128];
    size_t blk = hash_block_bytes(hash);
    size_t i;
    aead_status st;

    if (blk == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    memset(k0, 0, sizeof(k0));
    if (key_len > blk) {
        size_t out_len = 0u;

        st = aead_digest(hash_to_digest(hash), key, key_len, k0,
                         aead_hash_bytes(hash), &out_len);
        if (st != AEAD_OK) {
            return st;
        }
    } else if (key_len != 0u) {
        memcpy(k0, key, key_len);
    }
    for (i = 0u; i < blk; i++) {
        ipad[i] = (uint8_t)(k0[i] ^ 0x36u);
        m->opad[i] = (uint8_t)(k0[i] ^ 0x5cu);
    }
    m->hash = hash;
    st = aead_digest_init(&m->inner, hash_to_digest(hash));
    if (st != AEAD_OK) {
        return st;
    }
    return aead_digest_update(&m->inner, ipad, blk);
}

static aead_status hm_finish(ec_hmac *m, uint8_t *out)
{
    uint8_t inner_digest[64];
    uint8_t outer_digest[64];
    size_t inner_len = 0u;
    size_t outer_len = 0u;
    aead_digest_ctx outer;
    aead_status st;

    st = aead_digest_final(&m->inner, inner_digest, sizeof(inner_digest),
                           &inner_len);
    aead_digest_clear(&m->inner);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_digest_init(&outer, hash_to_digest(m->hash));
    if (st != AEAD_OK) {
        return st;
    }
    (void)aead_digest_update(&outer, m->opad, hash_block_bytes(m->hash));
    (void)aead_digest_update(&outer, inner_digest, inner_len);
    st = aead_digest_final(&outer, outer_digest, sizeof(outer_digest),
                           &outer_len);
    aead_digest_clear(&outer);
    if (st != AEAD_OK) {
        return st;
    }
    memcpy(out, outer_digest, outer_len);
    return AEAD_OK;
}

/*
 * RFC 6979 section 3.2.2 nonce generation.  x_octets is int2octets(x) and
 * h_octets is bits2octets(h1), both exactly 
len bytes.
 */
static aead_status rfc6979(const uint8_t *x_octets, uint32_t rlen,
                           const uint8_t *h_octets, uint32_t hlen_octets,
                           aead_hash_alg hash, const aead_bn *order,
                           aead_bn *k)
{
    uint8_t v[64];
    uint8_t kk[64];
    uint8_t buf[64 + 1u + 64u + 64u];
    size_t hlen = aead_hash_bytes(hash);
    ec_hmac m;
    aead_status st;
    unsigned attempt;

    if (hlen == 0u || hlen > sizeof(v) || rlen > 64u ||
        hlen_octets > 64u) {
        return AEAD_ERR_INVALID_ARG;
    }
    memset(v, 0x01, hlen);
    memset(kk, 0x00, hlen);
    for (attempt = 0u; attempt < 2u; attempt++) {
        size_t used = 0u;

        memcpy(buf + used, v, hlen);
        used += hlen;
        buf[used++] = (uint8_t)(attempt == 0u ? 0x00u : 0x01u);
        memcpy(buf + used, x_octets, rlen);
        used += rlen;
        memcpy(buf + used, h_octets, hlen_octets);
        used += hlen_octets;
        st = hm_start(&m, hash, kk, hlen);
        if (st != AEAD_OK) {
            return st;
        }
        (void)aead_digest_update(&m.inner, buf, used);
        st = hm_finish(&m, kk);
        if (st != AEAD_OK) {
            return st;
        }
        st = hm_start(&m, hash, kk, hlen);
        if (st != AEAD_OK) {
            return st;
        }
        (void)aead_digest_update(&m.inner, v, hlen);
        st = hm_finish(&m, v);
        if (st != AEAD_OK) {
            return st;
        }
    }
    for (attempt = 0u; attempt < 1000u; attempt++) {
        uint8_t t[64];
        uint32_t got = 0u;
        aead_bn cand;
        uint32_t nbits = aead_bn_bits(order);

        while (got < rlen) {
            uint32_t take;

            st = hm_start(&m, hash, kk, hlen);
            if (st != AEAD_OK) {
                return st;
            }
            (void)aead_digest_update(&m.inner, v, hlen);
            st = hm_finish(&m, v);
            if (st != AEAD_OK) {
                return st;
            }
            take = rlen - got < hlen ? rlen - got : (uint32_t)hlen;
            memcpy(t + got, v, take);
            got += take;
        }
        aead_bn_from_be(&cand, t, rlen);
        if (rlen * 8u > nbits) {
            aead_bn_shr(&cand, &cand, rlen * 8u - nbits);
        }
        if (!aead_bn_is_zero(&cand) && aead_bn_cmp(&cand, order) < 0) {
            aead_bn_copy(k, &cand);
            return AEAD_OK;
        }
        {
            uint8_t sep = 0x00u;

            st = hm_start(&m, hash, kk, hlen);
            if (st != AEAD_OK) {
                return st;
            }
            (void)aead_digest_update(&m.inner, v, hlen);
            (void)aead_digest_update(&m.inner, &sep, 1u);
            st = hm_finish(&m, kk);
            if (st != AEAD_OK) {
                return st;
            }
            st = hm_start(&m, hash, kk, hlen);
            if (st != AEAD_OK) {
                return st;
            }
            (void)aead_digest_update(&m.inner, v, hlen);
            st = hm_finish(&m, v);
            if (st != AEAD_OK) {
                return st;
            }
        }
    }
    return AEAD_ERR_INTERNAL;
}

/* e = leftmost min(nbits, 8*digest_len) bits of the digest, reduced mod n.
 * Written big-endian into out (f->bytes). */
static void digest_to_e(uint8_t *out, const uint8_t *digest, size_t digest_len,
                        const ectx *ec)
{
    aead_bn e;

    aead_bn_from_be(&e, digest, digest_len);
    if (digest_len * 8u > ec->nbits) {
        aead_bn_shr(&e, &e, (uint32_t)(digest_len * 8u) - ec->nbits);
    }
    if (aead_bn_cmp(&e, &ec->n_bn) >= 0) {
        aead_bn_mod(&e, &e, &ec->n_bn);
    }
    (void)aead_bn_to_be_fixed(out, ec->s.bytes, &e);
}

/* Plain integer -> Montgomery form, reducing mod n if needed. */
static void scalar_to_mont(aead_bn *r, const uint8_t *be, const ectx *ec)
{
    f_from_be(r, be, &ec->s);
}

/* Montgomery form -> plain big-endian (ec->s.bytes). */
static void scalar_from_mont(uint8_t *be, const aead_bn *a, const ectx *ec)
{
    f_to_be(be, a, &ec->s);
}

static int scalar_bytes_ok(const uint8_t *be, const ectx *ec)
{
    aead_bn t;

    aead_bn_from_be(&t, be, ec->s.bytes);
    return !aead_bn_is_zero(&t) && aead_bn_cmp(&t, &ec->n_bn) < 0;
}

/* k*P, allowing k == 0 (result is the point at infinity). */
static void pt_mul_any(pt *out, const pt *base, const aead_bn *k,
                       const ectx *ec)
{
    if (aead_bn_is_zero(k)) {
        pt_inf(out, &ec->f);
        return;
    }
    pt_mul(out, base, k, ec);
}

static aead_status ecdsa_sign_digest_impl(aead_ecc_curve c,
                                          const uint8_t *priv,
                                          aead_hash_alg hash,
                                          const uint8_t *digest,
                                          size_t digest_len, uint8_t *sig,
                                          size_t sig_cap, size_t *sig_len,
                                          int der)
{
    ectx ec;
    const fctx *sf;
    const fctx *ff;
    aead_bn d_m;
    aead_bn k_plain;
    aead_bn k_m;
    aead_bn e_m;
    aead_bn r_m;
    aead_bn s_m;
    aead_bn t;
    aead_bn kinv;
    aead_bn x;
    aead_bn y;
    pt kg;
    uint8_t xo[64];
    uint8_t ho[64];
    uint8_t eb[64];
    uint8_t rb[64];
    uint8_t sb[64];
    size_t nbytes;
    aead_status st;
    unsigned guard;

    if (priv == NULL || digest == NULL || sig == NULL || sig_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (c != AEAD_ECC_P256 && c != AEAD_ECC_P384) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (hash_to_digest(hash) == AEAD_DIGEST_NONE || digest_len == 0u ||
        digest_len > 64u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (digest_len != aead_hash_bytes(hash)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (nist_init(c, &ec) != 0) {
        return AEAD_ERR_INTERNAL;
    }
    sf = &ec.s;
    ff = &ec.f;
    nbytes = ff->bytes;

    if (!scalar_bytes_ok(priv, &ec)) {
        return AEAD_ERR_INVALID_ARG;
    }
    scalar_to_mont(&d_m, priv, &ec);

    /* int2octets(x): the private scalar, rlen bytes. */
    memcpy(xo, priv, nbytes);
    /* bits2octets(h1). */
    digest_to_e(ho, digest, digest_len, &ec);
    digest_to_e(eb, digest, digest_len, &ec);
    scalar_to_mont(&e_m, eb, &ec);

    memset(rb, 0, sizeof(rb));
    memset(sb, 0, sizeof(sb));

    for (guard = 0u; guard < 1000u; guard++) {
        uint8_t kb[64];

        st = rfc6979(xo, (uint32_t)nbytes, ho, (uint32_t)nbytes, hash,
                     &ec.n_bn, &k_plain);
        if (st != AEAD_OK) {
            aead_secure_zero(&d_m, sizeof(d_m));
            return st;
        }
        (void)aead_bn_to_be_fixed(kb, nbytes, &k_plain);
        pt_mul(&kg, &ec.g, &k_plain, &ec);
        if (pt_is_inf(&kg, ff) != 0) {
            continue;
        }
        pt_to_affine(&x, &y, &kg, ff);
        /* r = x mod n */
        {
            aead_bn xb;
            uint8_t xe[64];

            f_to_be(xe, &x, ff);
            aead_bn_from_be(&xb, xe, nbytes);
            if (aead_bn_cmp(&xb, &ec.n_bn) >= 0) {
                aead_bn_mod(&xb, &xb, &ec.n_bn);
            }
            if (aead_bn_is_zero(&xb)) {
                continue;
            }
            (void)aead_bn_to_be_fixed(rb, nbytes, &xb);
        }
        scalar_to_mont(&r_m, rb, &ec);
        scalar_to_mont(&k_m, kb, &ec);
        /* s = k^-1 (e + r d) mod n, all in Montgomery form. */
        f_inv(&kinv, &k_m, sf);
        fmul(&t, &r_m, &d_m, sf);
        fadd(&t, &t, &e_m, sf);
        fmul(&s_m, &kinv, &t, sf);
        scalar_from_mont(sb, &s_m, &ec);
        if (!scalar_bytes_ok(sb, &ec)) {
            continue;
        }
        aead_secure_zero(&d_m, sizeof(d_m));
        aead_secure_zero(&k_plain, sizeof(k_plain));
        aead_secure_zero(&k_m, sizeof(k_m));
        aead_secure_zero(&kinv, sizeof(kinv));
        if (der != 0) {
            aead_der dw;
            size_t mark;

            aead_der_init(&dw, sig, sig_cap);
            mark = aead_der_mark(&dw);
            aead_der_int(&dw, rb, nbytes);
            aead_der_int(&dw, sb, nbytes);
            aead_der_wrap(&dw, mark, 0x30u);
            if (dw.err != 0) {
                return AEAD_ERR_BUFFER_TOO_SMALL;
            }
            *sig_len = dw.len;
        } else {
            if (sig_cap < 2u * nbytes) {
                return AEAD_ERR_BUFFER_TOO_SMALL;
            }
            memcpy(sig, rb, nbytes);
            memcpy(sig + nbytes, sb, nbytes);
            *sig_len = 2u * nbytes;
        }
        return AEAD_OK;
    }
    aead_secure_zero(&d_m, sizeof(d_m));
    return AEAD_ERR_INTERNAL;
}

static aead_status ecdsa_verify_digest_impl(aead_ecc_curve c,
                                            const uint8_t *pub,
                                            aead_hash_alg hash,
                                            const uint8_t *digest,
                                            size_t digest_len,
                                            const uint8_t *sig,
                                            size_t sig_len, int der)
{
    ectx ec;
    const fctx *sf;
    const fctx *ff;
    aead_bn qx;
    aead_bn qy;
    aead_bn e_m;
    aead_bn s_m;
    aead_bn w_m;
    aead_bn u1_m;
    aead_bn u2_m;
    aead_bn r_plain;
    aead_bn u1;
    aead_bn u2;
    aead_bn x;
    aead_bn y;
    pt q;
    pt a;
    pt b;
    pt sum;
    uint8_t eb[64];
    uint8_t rb[64];
    uint8_t sb[64];
    uint8_t wb[64];
    size_t nbytes;

    if (pub == NULL || digest == NULL || sig == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (c != AEAD_ECC_P256 && c != AEAD_ECC_P384) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (hash_to_digest(hash) == AEAD_DIGEST_NONE || digest_len == 0u ||
        digest_len > 64u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (digest_len != aead_hash_bytes(hash)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (nist_init(c, &ec) != 0) {
        return AEAD_ERR_INTERNAL;
    }
    sf = &ec.s;
    ff = &ec.f;
    nbytes = ff->bytes;

    if (pub_decode(pub, aead_ecc_pub_bytes(c), &ec, &qx, &qy) != 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (affine_on_curve(&qx, &qy, &ec) == 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (der != 0) {
        aead_der_rd rd;
        aead_der_rd inner;
        unsigned tag;
        const uint8_t *content;
        size_t clen;
        const uint8_t *c1;
        size_t l1;
        const uint8_t *c2;
        size_t l2;

        aead_der_rd_init(&rd, sig, sig_len);
        if (aead_der_rd_tlv(&rd, &tag, &content, &clen) != 0 ||
            tag != 0x30u) {
            return AEAD_ERR_AUTH_FAILED;
        }
        if (rd.pos != rd.len) {
            return AEAD_ERR_AUTH_FAILED;
        }
        aead_der_rd_init(&inner, content, clen);
        if (aead_der_rd_tlv(&inner, &tag, &c1, &l1) != 0 || tag != 0x02u) {
            return AEAD_ERR_AUTH_FAILED;
        }
        if (aead_der_rd_tlv(&inner, &tag, &c2, &l2) != 0 || tag != 0x02u) {
            return AEAD_ERR_AUTH_FAILED;
        }
        if (inner.pos != inner.len) {
            return AEAD_ERR_AUTH_FAILED;
        }
        memset(rb, 0, sizeof(rb));
        memset(sb, 0, sizeof(sb));
        if (aead_der_rd_uint(c1, l1, rb, nbytes) != 0) {
            return AEAD_ERR_AUTH_FAILED;
        }
        if (aead_der_rd_uint(c2, l2, sb, nbytes) != 0) {
            return AEAD_ERR_AUTH_FAILED;
        }
    } else {
        if (sig_len != 2u * nbytes) {
            return AEAD_ERR_AUTH_FAILED;
        }
        memcpy(rb, sig, nbytes);
        memcpy(sb, sig + nbytes, nbytes);
    }

    if (!scalar_bytes_ok(rb, &ec) || !scalar_bytes_ok(sb, &ec)) {
        return AEAD_ERR_AUTH_FAILED;
    }
    digest_to_e(eb, digest, digest_len, &ec);
    scalar_to_mont(&e_m, eb, &ec);
    scalar_to_mont(&s_m, sb, &ec);
    scalar_to_mont(&r_plain, rb, &ec);

    /* w = s^-1; u1 = e*w; u2 = r*w, all mod n. */
    f_inv(&w_m, &s_m, sf);
    fmul(&u1_m, &e_m, &w_m, sf);
    fmul(&u2_m, &r_plain, &w_m, sf);
    scalar_from_mont(wb, &u1_m, &ec);
    aead_bn_from_be(&u1, wb, nbytes);
    scalar_from_mont(wb, &u2_m, &ec);
    aead_bn_from_be(&u2, wb, nbytes);

    pt_from_affine(&q, &qx, &qy, ff);
    pt_mul_any(&a, &ec.g, &u1, &ec);
    pt_mul_any(&b, &q, &u2, &ec);
    pt_add_full(&sum, &a, &b, ff);
    if (pt_is_inf(&sum, ff) != 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    pt_to_affine(&x, &y, &sum, ff);
    {
        aead_bn xb;
        uint8_t xe[64];

        f_to_be(xe, &x, ff);
        aead_bn_from_be(&xb, xe, nbytes);
        if (aead_bn_cmp(&xb, &ec.n_bn) >= 0) {
            aead_bn_mod(&xb, &xb, &ec.n_bn);
        }
        (void)aead_bn_to_be_fixed(xe, nbytes, &xb);
        if (aead_ct_memcmp(xe, rb, nbytes) != 0) {
            return AEAD_ERR_AUTH_FAILED;
        }
    }
    return AEAD_OK;
}

static aead_status ecdsa_sign_impl(aead_ecc_curve c, const uint8_t *priv,
                                   aead_hash_alg hash, const uint8_t *msg,
                                   size_t msg_len, uint8_t *sig,
                                   size_t sig_cap, size_t *sig_len, int der)
{
    uint8_t digest[64];
    size_t digest_len = 0u;
    aead_status st;

    if (priv == NULL || sig == NULL || sig_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (c != AEAD_ECC_P256 && c != AEAD_ECC_P384) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (hash_to_digest(hash) == AEAD_DIGEST_NONE) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_digest(hash_to_digest(hash), msg, msg_len, digest,
                     sizeof(digest), &digest_len);
    if (st != AEAD_OK) {
        return st;
    }
    st = ecdsa_sign_digest_impl(c, priv, hash, digest, digest_len, sig,
                                sig_cap, sig_len, der);
    aead_secure_zero(digest, sizeof(digest));
    return st;
}

static aead_status ecdsa_verify_impl(aead_ecc_curve c, const uint8_t *pub,
                                     aead_hash_alg hash, const uint8_t *msg,
                                     size_t msg_len, const uint8_t *sig,
                                     size_t sig_len, int der)
{
    uint8_t digest[64];
    size_t digest_len = 0u;
    aead_status st;

    if (pub == NULL || sig == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (c != AEAD_ECC_P256 && c != AEAD_ECC_P384) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (hash_to_digest(hash) == AEAD_DIGEST_NONE) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_digest(hash_to_digest(hash), msg, msg_len, digest,
                     sizeof(digest), &digest_len);
    if (st != AEAD_OK) {
        return st;
    }
    return ecdsa_verify_digest_impl(c, pub, hash, digest, digest_len, sig,
                                    sig_len, der);
}

size_t aead_ecc_sig_bytes(aead_ecc_curve c)
{
    switch (c) {
    case AEAD_ECC_P256:
        return 64u;
    case AEAD_ECC_P384:
        return 96u;
    default:
        return 0u;
    }
}

aead_status aead_ecc_ecdsa_sign(aead_ecc_curve c, const uint8_t *priv,
                                aead_hash_alg hash, const uint8_t *msg,
                                size_t msg_len, uint8_t *sig, size_t sig_cap,
                                size_t *sig_len)
{
    return ecdsa_sign_impl(c, priv, hash, msg, msg_len, sig, sig_cap, sig_len,
                           0);
}

aead_status aead_ecc_ecdsa_verify(aead_ecc_curve c, const uint8_t *pub,
                                  aead_hash_alg hash, const uint8_t *msg,
                                  size_t msg_len, const uint8_t *sig,
                                  size_t sig_len)
{
    return ecdsa_verify_impl(c, pub, hash, msg, msg_len, sig, sig_len, 0);
}

aead_status aead_ecc_ecdsa_sign_der(aead_ecc_curve c, const uint8_t *priv,
                                    aead_hash_alg hash, const uint8_t *msg,
                                    size_t msg_len, uint8_t *der,
                                    size_t der_cap, size_t *der_len)
{
    return ecdsa_sign_impl(c, priv, hash, msg, msg_len, der, der_cap, der_len,
                           1);
}

aead_status aead_ecc_ecdsa_verify_der(aead_ecc_curve c, const uint8_t *pub,
                                      aead_hash_alg hash, const uint8_t *msg,
                                      size_t msg_len, const uint8_t *der,
                                      size_t der_len)
{
    return ecdsa_verify_impl(c, pub, hash, msg, msg_len, der, der_len, 1);
}

aead_status aead_ecc_ecdsa_sign_digest(aead_ecc_curve c, const uint8_t *priv,
                                       aead_hash_alg hash,
                                       const uint8_t *digest,
                                       size_t digest_len, uint8_t *sig,
                                       size_t sig_cap, size_t *sig_len)
{
    return ecdsa_sign_digest_impl(c, priv, hash, digest, digest_len, sig,
                                  sig_cap, sig_len, 0);
}

aead_status aead_ecc_ecdsa_verify_digest(aead_ecc_curve c, const uint8_t *pub,
                                         aead_hash_alg hash,
                                         const uint8_t *digest,
                                         size_t digest_len,
                                         const uint8_t *sig, size_t sig_len)
{
    return ecdsa_verify_digest_impl(c, pub, hash, digest, digest_len, sig,
                                    sig_len, 0);
}

/* ================================================================== */
/* X25519 / X448 (RFC 7748)                                            */
/*                                                                     */
/* The Montgomery ladder is written against the same fctx field        */
/* arithmetic used by the NIST curves above, so there is exactly one   */
/* audited field implementation in this file rather than a second      */
/* hand-rolled one.  The ladder step is curve-independent; only the    */
/* modulus, the a24 constant and the value width differ.               */
/* ================================================================== */

/*
 * Modulus bytes, big-endian.
 *
 * X25519: p = 2^255 - 19, 32 bytes.
 * X448:   p = 2^448 - 2^224 - 1, 56 bytes.  The -2^224 term puts 0xfe at
 *         byte offset 27 (0-based from the left), so the string is
 *         28 bytes of ff, then fe ff*27 -- exactly 56 bytes.
 */
static const char *const mont_modulus_25519 =
    "7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffed";
static const char *const mont_modulus_448 =
    "fffffffffffffffffffffffffffffffffffffffffffffffffffffffe"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffff";

/*
 * Conditional swap of two field elements over the full fixed width.
 * `bit` must be 0 or 1; the swap is a mask, never a branch.
 */
static void mont_cswap(aead_bn *a, aead_bn *b, uint64_t bit, const fctx *f)
{
    uint64_t mask = (uint64_t)0u - (bit & 1u);
    uint32_t i;

    for (i = 0u; i < f->n; i++) {
        uint64_t t = mask & (a->w[i] ^ b->w[i]);
        a->w[i] ^= t;
        b->w[i] ^= t;
    }
}

/*
 * One Montgomery ladder over f, computing out = scalar * point.
 *
 *   scalar/point/out are `f->bytes` wide, little-endian on the wire, which is
 *   what RFC 7748 specifies (unlike the NIST curves, which are big-endian).
 *
 * Clamping is applied to a local copy of the scalar.
 */
static void mont_ladder(uint8_t *out, const uint8_t *scalar,
                        const uint8_t *point, const fctx *f, int is25519,
                        uint32_t a24)
{
    uint8_t k[64];
    uint8_t base_be[64];
    aead_bn x1, x2, z2, x3, z3;
    aead_bn a, aa, b, bb, e, c, d, da, cb, s, t, kc, tmp;
    uint32_t nbits;
    uint32_t i;
    uint64_t swap = 0u;

    memcpy(k, scalar, f->bytes);
    if (is25519 != 0) {
        k[0] &= 248u;
        k[31] &= 127u;
        k[31] |= 64u;
    } else {
        k[0] &= 252u;
        k[55] |= 128u;
    }

    /*
     * RFC 7748 section 5: "For t = bits-1 down to 0", where bits is 255 for
     * X25519 and 448 for X448.
     *
     * The loop below is written `for (i = nbits; i-- > 0u;)`, whose FIRST
     * iteration uses i = nbits - 1.  So nbits must be `bits`, not `bits - 1`:
     * setting it to bits-1 silently skips bit bits-1 entirely.
     *
     * That is not always fatal, which is what makes it a nasty bug: X25519
     * clamping clears bit 255 and sets bit 254, and bit 255 is already zero,
     * so skipping bit 255 changes nothing and every X25519 vector passes.
     * X448 clamping SETS bit 447 (k[55] |= 128), so skipping bit 447 drops a
     * set bit of the scalar and every X448 vector fails.
     */
    nbits = f->bytes * 8u;

    /*
     * RFC 7748 section 5: for X25519 the most significant bit of the final
     * byte of the u-coordinate is IGNORED, not treated as part of the number.
     * Masking is not the same as reducing modulo p: p = 2^255 - 19, so a
     * value with bit 255 set reduces to (v - 2^255) + 19, which differs from
     * (v with bit 255 cleared).  X448 has no such rule (all 448 bits are
     * used), so the mask applies to X25519 only.
     *
     * Getting this wrong still passes any vector whose u-coordinate happens to
     * have bit 255 clear, which is why RFC 7748 5.2 vector 1 passes and
     * vector 2 (u = ...93) fails.
     */
    memcpy(base_be, point, f->bytes);
    if (is25519 != 0) {
        base_be[f->bytes - 1u] &= 0x7fu;
    }
    /* f_from_be wants big-endian; RFC 7748 encodes u little-endian. */
    {
        uint8_t be[64];
        for (i = 0u; i < f->bytes; i++) {
            be[i] = base_be[f->bytes - 1u - i];
        }
        f_from_be(&x1, be, f);
        aead_secure_zero(be, sizeof(be));
    }

    /* x2 = 1, z2 = 0, x3 = x1, z3 = 1  (all in Montgomery form) */
    aead_bn_copy(&x2, &f->one);
    bn_set_limbs(&x2, f->n);
    memset(&z2, 0, sizeof(z2));
    z2.n = f->n;
    aead_bn_copy(&x3, &x1);
    aead_bn_copy(&z3, &f->one);
    bn_set_limbs(&z3, f->n);

    /* kc = a24 in Montgomery form. */
    {
        aead_bn raw;
        aead_bn_set_u64(&raw, a24);
        bn_set_limbs(&raw, f->n);
        fmul(&kc, &raw, &f->r2, f);
    }

    for (i = nbits; i-- > 0u;) {
        uint32_t byte_val = (uint32_t)k[i >> 3];
        uint64_t bit = (uint64_t)((byte_val >> (i & 7u)) & 1u);

        swap ^= bit;
        mont_cswap(&x2, &x3, swap, f);
        mont_cswap(&z2, &z3, swap, f);
        swap = bit;

        fadd(&a, &x2, &z2, f);
        fsqr(&aa, &a, f);
        fsub(&b, &x2, &z2, f);
        fsqr(&bb, &b, f);
        fsub(&e, &aa, &bb, f);
        fadd(&c, &x3, &z3, f);
        fsub(&d, &x3, &z3, f);
        fmul(&da, &d, &a, f);
        fmul(&cb, &c, &b, f);

        fadd(&s, &da, &cb, f);
        fsqr(&x3, &s, f);
        fsub(&t, &da, &cb, f);
        fsqr(&t, &t, f);
        fmul(&z3, &x1, &t, f);
        fmul(&x2, &aa, &bb, f);

        /* z2 = e * (aa + a24 * e) */
        fmul(&tmp, &e, &kc, f);
        fadd(&tmp, &aa, &tmp, f);
        fmul(&z2, &e, &tmp, f);
    }

    mont_cswap(&x2, &x3, swap, f);
    mont_cswap(&z2, &z3, swap, f);

    f_inv(&z2, &z2, f);
    fmul(&x2, &x2, &z2, f);

    /* Back to little-endian on the wire. */
    {
        uint8_t be[64];

        f_to_be(be, &x2, f);
        for (i = 0u; i < f->bytes; i++) {
            out[i] = be[f->bytes - 1u - i];
        }
        aead_secure_zero(be, sizeof(be));
    }

    aead_secure_zero(k, sizeof(k));
    aead_secure_zero(base_be, sizeof(base_be));
    aead_secure_zero(&x1, sizeof(x1));
    aead_secure_zero(&x2, sizeof(x2));
    aead_secure_zero(&z2, sizeof(z2));
    aead_secure_zero(&x3, sizeof(x3));
    aead_secure_zero(&z3, sizeof(z3));
    aead_secure_zero(&a, sizeof(a));
    aead_secure_zero(&aa, sizeof(aa));
    aead_secure_zero(&b, sizeof(b));
    aead_secure_zero(&bb, sizeof(bb));
    aead_secure_zero(&e, sizeof(e));
    aead_secure_zero(&c, sizeof(c));
    aead_secure_zero(&d, sizeof(d));
    aead_secure_zero(&da, sizeof(da));
    aead_secure_zero(&cb, sizeof(cb));
    aead_secure_zero(&s, sizeof(s));
    aead_secure_zero(&t, sizeof(t));
    aead_secure_zero(&kc, sizeof(kc));
    aead_secure_zero(&tmp, sizeof(tmp));
}

aead_status aead_ecc_x25519(uint8_t out[32], const uint8_t scalar[32],
                            const uint8_t point[32])
{
    fctx f;
    uint8_t mod[32];

    if (out == NULL || scalar == NULL || point == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    hex_decode(mont_modulus_25519, mod, 32u);
    /* 4 limbs of 64 bits hold 2^255; want_sqrt is not needed. */
    if (fctx_init(&f, mod, 4u, 32u, 0) != 0) {
        return AEAD_ERR_INTERNAL;
    }
    mont_ladder(out, scalar, point, &f, 1, 121665u);
    aead_secure_zero(&f, sizeof(f));
    return AEAD_OK;
}

aead_status aead_ecc_x448(uint8_t out[56], const uint8_t scalar[56],
                          const uint8_t point[56])
{
    fctx f;
    uint8_t mod[56];

    if (out == NULL || scalar == NULL || point == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    hex_decode(mont_modulus_448, mod, 56u);
    /* 7 limbs of 64 bits hold 2^448. */
    if (fctx_init(&f, mod, 7u, 56u, 0) != 0) {
        return AEAD_ERR_INTERNAL;
    }
    mont_ladder(out, scalar, point, &f, 0, 39081u);
    aead_secure_zero(&f, sizeof(f));
    return AEAD_OK;
}
