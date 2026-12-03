/*
 * bn_soft.c -- fixed-width big unsigned integers, Montgomery arithmetic and
 * modular exponentiation for the portable RSA and DSA implementations.
 *
 * See src/core/bn_internal.h for the constant-time contract.  This file is
 * deliberately dependency free: it only needs <string.h> and the OS CSPRNG.
 *
 * The Montgomery reduction is the coarsely integrated operand scanning (CIOS)
 * variant.  Every column sum is a 128-bit value formed from a 64x64 product
 * plus two 64-bit addends, so no intermediate can overflow (the sum is
 * bounded by 2^128 - 1).  The 64x64->128 product is `__int128` on GCC/Clang
 * and `_umul128` on MSVC/x64; a 32-bit-halves fallback keeps the code
 * portable to compilers with neither.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/bn_internal.h"

#include <string.h>

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <fcntl.h>
#  include <unistd.h>
#endif

/* ------------------------------------------------------------------ */
/* 64x64 -> 128 multiplication                                         */
/* ------------------------------------------------------------------ */

#if defined(_MSC_VER) && defined(_M_X64) && !defined(__clang__)
#  include <intrin.h>
static void bn_mul64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    *lo = _umul128(a, b, hi);
}
#elif defined(__SIZEOF_INT128__)
__extension__ typedef unsigned __int128 bn_uint128;
static void bn_mul64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    bn_uint128 p = (bn_uint128)a * (bn_uint128)b;
    *lo = (uint64_t)p;
    *hi = (uint64_t)(p >> 64);
}
#else
static void bn_mul64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    uint64_t a0 = a & 0xffffffffu, a1 = a >> 32;
    uint64_t b0 = b & 0xffffffffu, b1 = b >> 32;
    uint64_t p00 = a0 * b0;
    uint64_t p01 = a0 * b1;
    uint64_t p10 = a1 * b0;
    uint64_t p11 = a1 * b1;
    uint64_t mid = (p00 >> 32) + (p01 & 0xffffffffu) + (p10 & 0xffffffffu);

    *lo = (p00 & 0xffffffffu) | (mid << 32);
    *hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}
#endif

static uint32_t bn_clz64(uint64_t v)
{
#if defined(_MSC_VER) && !defined(__clang__)
    unsigned long idx;

    if (v == 0u) {
        return 64u;
    }
    (void)_BitScanReverse64(&idx, v);
    return (uint32_t)(63u - idx);
#else
    return v == 0u ? 64u : (uint32_t)__builtin_clzll(v);
#endif
}

static uint32_t bn_ctz64(uint64_t v)
{
    uint64_t low = v & ((uint64_t)0 - v);

    return 63u - bn_clz64(low);
}

/* ------------------------------------------------------------------ */
/* CSPRNG                                                              */
/* ------------------------------------------------------------------ */

static aead_bn_rng_fn g_bn_rng = NULL;

void aead_bn_set_rng(aead_bn_rng_fn fn)
{
    g_bn_rng = fn;
}

int aead_bn_random(uint8_t *out, size_t len)
{
    if (g_bn_rng != NULL && len != 0u) {
        if (out == NULL) {
            return -1;
        }
        return g_bn_rng(out, len) == AEAD_OK ? 0 : -1;
    }
    if (out == NULL && len != 0u) {
        return -1;
    }
    if (len == 0u) {
        return 0;
    }
#if defined(_WIN32)
    {
        HMODULE lib;
        FARPROC raw;

        if (len > (size_t)0xffffffffu) {
            return -1;
        }
        lib = LoadLibraryA("advapi32.dll");
        if (lib == NULL) {
            return -1;
        }
        raw = GetProcAddress(lib, "SystemFunction036");
        if (raw == NULL) {
            FreeLibrary(lib);
            return -1;
        }
        if (raw(out, (ULONG)len) == 0) {
            FreeLibrary(lib);
            return -1;
        }
        FreeLibrary(lib);
        return 0;
    }
#else
    {
        int fd;
        size_t done = 0u;

        fd = open("/dev/urandom", O_RDONLY);
        if (fd < 0) {
            return -1;
        }
        while (done < len) {
            ssize_t got = read(fd, out + done, len - done);

            if (got <= 0) {
                (void)close(fd);
                return -1;
            }
            done += (size_t)got;
        }
        (void)close(fd);
        return 0;
    }
#endif
}

/* ------------------------------------------------------------------ */
/* Housekeeping                                                        */
/* ------------------------------------------------------------------ */

void aead_bn_zero(aead_bn *a)
{
    memset(a->w, 0, sizeof(a->w));
    a->n = 0u;
}

void aead_bn_set_u64(aead_bn *a, uint64_t v)
{
    aead_bn_zero(a);
    if (v != 0u) {
        a->w[0] = v;
        a->n = 1u;
    }
}

void aead_bn_copy(aead_bn *r, const aead_bn *a)
{
    if (r != a) {
        memcpy(r->w, a->w, sizeof(r->w));
        r->n = a->n;
    }
}

uint32_t aead_bn_norm(aead_bn *a)
{
    while (a->n > 0u && a->w[a->n - 1u] == 0u) {
        a->n--;
    }
    return a->n;
}

int aead_bn_is_zero(const aead_bn *a)
{
    uint64_t acc = 0u;
    uint32_t i;

    for (i = 0u; i < a->n; i++) {
        acc |= a->w[i];
    }
    return acc == 0u;
}

int aead_bn_is_one(const aead_bn *a)
{
    return a->n == 1u && a->w[0] == 1u;
}

int aead_bn_is_even(const aead_bn *a)
{
    return a->n == 0u || (a->w[0] & 1u) == 0u;
}

uint32_t aead_bn_bits(const aead_bn *a)
{
    uint64_t top;

    if (a->n == 0u) {
        return 0u;
    }
    top = a->w[a->n - 1u];
    return (a->n - 1u) * 64u + (64u - bn_clz64(top));
}

int aead_bn_bit(const aead_bn *a, uint32_t i)
{
    uint32_t limb = i / 64u;
    uint32_t off = i % 64u;

    if (limb >= a->n) {
        return 0;
    }
    return (int)((a->w[limb] >> off) & 1u);
}

void aead_bn_set_bit(aead_bn *a, uint32_t i)
{
    uint32_t limb = i / 64u;
    uint32_t off = i % 64u;

    if (limb >= AEAD_BN_LIMBS) {
        return;
    }
    a->w[limb] |= (uint64_t)1u << off;
    if (a->n <= limb) {
        a->n = limb + 1u;
    }
}

uint32_t aead_bn_trailing_zeros(const aead_bn *a)
{
    uint32_t i;

    for (i = 0u; i < a->n; i++) {
        if (a->w[i] != 0u) {
            return i * 64u + bn_ctz64(a->w[i]);
        }
    }
    return 0u;
}

int aead_bn_cmp_n(const aead_bn *a, const aead_bn *b, uint32_t n)
{
    uint64_t borrow = 0u;
    uint64_t diff = 0u;
    uint32_t i;

    for (i = 0u; i < n; i++) {
        uint64_t av = i < a->n ? a->w[i] : 0u;
        uint64_t bv = i < b->n ? b->w[i] : 0u;
        uint64_t lt = av < bv ? 1u : 0u;
        uint64_t eq = av == bv ? 1u : 0u;

        borrow = lt | (eq & borrow);
        diff |= av ^ bv;
    }
    if (borrow != 0u) {
        return -1;
    }
    return diff != 0u ? 1 : 0;
}

int aead_bn_cmp(const aead_bn *a, const aead_bn *b)
{
    uint32_t n = a->n > b->n ? a->n : b->n;

    return aead_bn_cmp_n(a, b, n);
}

/* ------------------------------------------------------------------ */
/* Addition / subtraction                                              */
/* ------------------------------------------------------------------ */

uint32_t aead_bn_add(aead_bn *r, const aead_bn *a, const aead_bn *b)
{
    uint32_t n = a->n > b->n ? a->n : b->n;
    uint32_t i;
    uint64_t carry = 0u;

    for (i = 0u; i < n; i++) {
        uint64_t av = i < a->n ? a->w[i] : 0u;
        uint64_t bv = i < b->n ? b->w[i] : 0u;
        uint64_t s = av + bv;
        uint64_t c1 = s < av ? 1u : 0u;
        uint64_t s2 = s + carry;
        uint64_t c2 = s2 < s ? 1u : 0u;

        r->w[i] = s2;
        carry = c1 | c2;
    }
    r->n = n;
    if (carry != 0u) {
        if (n >= AEAD_BN_LIMBS) {
            return 1u;
        }
        r->w[n] = carry;
        r->n = n + 1u;
    }
    return 0u;
}

uint32_t aead_bn_sub(aead_bn *r, const aead_bn *a, const aead_bn *b)
{
    uint32_t n = a->n > b->n ? a->n : b->n;
    uint32_t i;
    uint64_t borrow = 0u;

    for (i = 0u; i < n; i++) {
        uint64_t av = i < a->n ? a->w[i] : 0u;
        uint64_t bv = i < b->n ? b->w[i] : 0u;
        uint64_t lt = av < bv ? 1u : 0u;
        uint64_t eq = av == bv ? 1u : 0u;

        r->w[i] = av - bv - borrow;
        borrow = lt | (eq & borrow);
    }
    r->n = n;
    (void)aead_bn_norm(r);
    return (uint32_t)borrow;
}

void aead_bn_mul(aead_bn *r, const aead_bn *a, const aead_bn *b)
{
    uint64_t t[AEAD_BN_LIMBS];
    uint32_t i;
    uint32_t j;
    uint32_t an = a->n;
    uint32_t bn = b->n;

    memset(t, 0, sizeof(t));
    if (an == 0u || bn == 0u || an + bn > AEAD_BN_LIMBS) {
        aead_bn_zero(r);
        return;
    }
    for (i = 0u; i < an; i++) {
        uint64_t carry = 0u;

        for (j = 0u; j < bn; j++) {
            uint64_t ph;
            uint64_t pl;
            uint64_t s;
            uint64_t c1;
            uint64_t s2;
            uint64_t c2;

            bn_mul64(a->w[i], b->w[j], &ph, &pl);
            s = t[i + j] + pl;
            c1 = s < t[i + j] ? 1u : 0u;
            s2 = s + carry;
            c2 = s2 < s ? 1u : 0u;
            t[i + j] = s2;
            carry = ph + c1 + c2;
        }
        t[i + bn] = carry;
    }
    memcpy(r->w, t, (size_t)(an + bn) * sizeof(uint64_t));
    r->n = an + bn;
    (void)aead_bn_norm(r);
}

void aead_bn_shr(aead_bn *r, const aead_bn *a, uint32_t bits)
{
    uint32_t limbs = bits / 64u;
    uint32_t off = bits % 64u;
    uint32_t i;

    if (limbs >= a->n) {
        aead_bn_zero(r);
        return;
    }
    if (off == 0u) {
        for (i = 0u; i + limbs < a->n; i++) {
            r->w[i] = a->w[i + limbs];
        }
        r->n = a->n - limbs;
    } else {
        uint32_t cnt = a->n - limbs;

        for (i = 0u; i < cnt; i++) {
            uint64_t lo = a->w[i + limbs] >> off;
            uint64_t hi = (i + limbs + 1u < a->n)
                              ? (a->w[i + limbs + 1u] << (64u - off))
                              : 0u;
            r->w[i] = lo | hi;
        }
        r->n = cnt;
    }
    (void)aead_bn_norm(r);
}

void aead_bn_shl(aead_bn *r, const aead_bn *a, uint32_t bits)
{
    uint64_t out[AEAD_BN_LIMBS];
    uint32_t limbs = bits / 64u;
    uint32_t off = bits % 64u;
    uint32_t i;

    memset(out, 0, sizeof(out));
    if (a->n == 0u || limbs >= AEAD_BN_LIMBS) {
        aead_bn_zero(r);
        return;
    }
    if (off == 0u) {
        for (i = 0u; i < a->n && i + limbs < AEAD_BN_LIMBS; i++) {
            out[i + limbs] = a->w[i];
        }
        r->n = a->n + limbs <= AEAD_BN_LIMBS ? a->n + limbs : AEAD_BN_LIMBS;
    } else {
        for (i = 0u; i < a->n && i + limbs < AEAD_BN_LIMBS; i++) {
            uint64_t v = a->w[i];

            out[i + limbs] |= v << off;
            if (i + limbs + 1u < AEAD_BN_LIMBS) {
                out[i + limbs + 1u] |= v >> (64u - off);
            }
        }
        r->n = a->n + limbs + 1u <= AEAD_BN_LIMBS ? a->n + limbs + 1u
                                                  : AEAD_BN_LIMBS;
    }
    memcpy(r->w, out, sizeof(out));
    (void)aead_bn_norm(r);
}

/* ------------------------------------------------------------------ */
/* Division and reduction                                              */
/* ------------------------------------------------------------------ */

void aead_bn_divmod(aead_bn *q, aead_bn *r, const aead_bn *a,
                    const aead_bn *b)
{
    /* The remainder is kept in mn + 1 limbs: after a left shift it can need
     * one bit more than the modulus, and dropping that bit would make the
     * remainder exceed the modulus. */
    uint64_t rem[AEAD_BN_LIMBS + 1u];
    uint32_t mn = b->n;
    uint32_t rn;
    uint32_t bits;
    uint32_t i;
    uint32_t j;

    if (q != NULL) {
        aead_bn_zero(q);
    }
    if (mn == 0u) {
        if (r != NULL) {
            aead_bn_zero(r);
        }
        return;
    }
    rn = mn + 1u;
    memset(rem, 0, ((size_t)rn) * sizeof(uint64_t));
    bits = aead_bn_bits(a);
    for (i = bits; i-- > 0u;) {
        uint64_t carry = (uint64_t)(aead_bn_bit(a, i) ? 1u : 0u);
        uint64_t borrow = 0u;
        uint64_t sub[AEAD_BN_LIMBS + 1u];
        uint64_t mask;

        for (j = 0u; j < rn; j++) {
            uint64_t nv = (rem[j] << 1) | carry;

            carry = rem[j] >> 63;
            rem[j] = nv;
        }
        for (j = 0u; j < rn; j++) {
            uint64_t mv = j < mn ? b->w[j] : 0u;
            uint64_t lt = rem[j] < mv ? 1u : 0u;
            uint64_t eq = rem[j] == mv ? 1u : 0u;

            sub[j] = rem[j] - mv - borrow;
            borrow = lt | (eq & borrow);
        }
        mask = (uint64_t)0 - (uint64_t)(borrow ^ 1u);
        for (j = 0u; j < rn; j++) {
            rem[j] = (sub[j] & mask) | (rem[j] & ~mask);
        }
        if (q != NULL && borrow == 0u) {
            q->w[i / 64u] |= (uint64_t)1u << (i % 64u);
        }
    }
    if (q != NULL) {
        q->n = (bits + 63u) / 64u;
        (void)aead_bn_norm(q);
    }
    if (r != NULL) {
        memcpy(r->w, rem, (size_t)rn * sizeof(uint64_t));
        r->n = rn;
        (void)aead_bn_norm(r);
    }
}

void aead_bn_mod(aead_bn *r, const aead_bn *a, const aead_bn *m)
{
    aead_bn_divmod(NULL, r, a, m);
}

uint32_t aead_bn_mod_u64_small(const aead_bn *a, uint32_t m)
{
    uint64_t rem = 0u;
    uint32_t i;

    if (m == 0u) {
        return 0u;
    }
    for (i = a->n; i-- > 0u;) {
        rem = ((rem << 32) % m + (a->w[i] >> 32)) % (uint64_t)m;
        rem = ((rem << 32) % m + (a->w[i] & 0xffffffffu)) % (uint64_t)m;
    }
    return (uint32_t)rem;
}

void aead_bn_divmod_u64(aead_bn *q, uint32_t *rem, const aead_bn *a,
                        uint32_t d)
{
    uint64_t r = 0u;
    uint32_t i;

    if (d == 0u) {
        aead_bn_zero(q);
        *rem = 0u;
        return;
    }
    q->n = a->n;
    for (i = a->n; i-- > 0u;) {
        uint64_t qhi;
        uint64_t qlo;

        r = (r << 32) | (a->w[i] >> 32);
        qhi = r / d;
        r = r % d;
        r = (r << 32) | (a->w[i] & 0xffffffffu);
        qlo = r / d;
        r = r % d;
        q->w[i] = (qhi << 32) | qlo;
    }
    *rem = (uint32_t)r;
    (void)aead_bn_norm(q);
}

/* ------------------------------------------------------------------ */
/* GCD (variable time; public inputs only)                             */
/* ------------------------------------------------------------------ */

void aead_bn_gcd(aead_bn *r, const aead_bn *a, const aead_bn *b)
{
    aead_bn x;
    aead_bn y;
    aead_bn t;
    uint32_t shift = 0u;

    aead_bn_copy(&x, a);
    aead_bn_copy(&y, b);
    if (aead_bn_is_zero(&x)) {
        aead_bn_copy(r, &y);
        return;
    }
    if (aead_bn_is_zero(&y)) {
        aead_bn_copy(r, &x);
        return;
    }
    while (aead_bn_is_even(&x) && aead_bn_is_even(&y)) {
        aead_bn_shr(&x, &x, 1u);
        aead_bn_shr(&y, &y, 1u);
        shift++;
    }
    while (!aead_bn_is_zero(&x) && !aead_bn_is_zero(&y)) {
        while (aead_bn_is_even(&x)) {
            aead_bn_shr(&x, &x, 1u);
        }
        while (aead_bn_is_even(&y)) {
            aead_bn_shr(&y, &y, 1u);
        }
        if (aead_bn_cmp(&x, &y) >= 0) {
            (void)aead_bn_sub(&t, &x, &y);
            aead_bn_copy(&x, &t);
        } else {
            (void)aead_bn_sub(&t, &y, &x);
            aead_bn_copy(&y, &t);
        }
    }
    aead_bn_copy(&t, aead_bn_is_zero(&x) ? &y : &x);
    if (shift != 0u) {
        aead_bn_shl(r, &t, shift);
    } else {
        aead_bn_copy(r, &t);
    }
}

/* ------------------------------------------------------------------ */
/* Byte conversion                                                     */
/* ------------------------------------------------------------------ */

void aead_bn_from_be(aead_bn *r, const uint8_t *in, size_t len)
{
    size_t i;

    aead_bn_zero(r);
    if (len > (size_t)AEAD_BN_BYTES) {
        len = (size_t)AEAD_BN_BYTES;
    }
    for (i = 0u; i < len; i++) {
        uint8_t byte = in[len - 1u - i];
        uint32_t limb = (uint32_t)(i / 8u);
        uint32_t off = (uint32_t)(i % 8u) * 8u;

        r->w[limb] |= (uint64_t)byte << off;
    }
    r->n = (uint32_t)((len + 7u) / 8u);
    (void)aead_bn_norm(r);
}

size_t aead_bn_to_be(uint8_t *out, size_t cap, const aead_bn *a)
{
    size_t bytes;
    uint32_t i;

    if (aead_bn_is_zero(a)) {
        if (cap < 1u) {
            return 0u;
        }
        out[0] = 0u;
        return 1u;
    }
    bytes = ((size_t)aead_bn_bits(a) + 7u) / 8u;
    if (cap < bytes) {
        return 0u;
    }
    for (i = 0u; i < (uint32_t)bytes; i++) {
        /* index i counts from the least significant byte */
        uint32_t limb = i / 8u;
        uint32_t off = (i % 8u) * 8u;

        out[bytes - 1u - (size_t)i] =
            (uint8_t)((a->w[limb] >> off) & 0xffu);
    }
    return bytes;
}

int aead_bn_to_be_fixed(uint8_t *out, size_t len, const aead_bn *a)
{
    size_t need = aead_bn_is_zero(a) ? 0u
                                     : (((size_t)aead_bn_bits(a) + 7u) / 8u);

    if (need > len) {
        return -1;
    }
    memset(out, 0, len);
    if (need != 0u) {
        (void)aead_bn_to_be(out + (len - need), need, a);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Montgomery arithmetic                                               */
/* ------------------------------------------------------------------ */

int aead_bn_mont_init(aead_bn_mont *mc, const aead_bn *m)
{
    uint64_t x = 1u;
    unsigned i;

    if (m->n == 0u || (m->w[0] & 1u) == 0u) {
        return -1;
    }
    aead_bn_copy(&mc->m, m);
    mc->n = mc->m.n;
    for (i = 0u; i < 7u; i++) {
        x *= 2u - mc->m.w[0] * x;
    }
    mc->n0inv = (uint64_t)0 - x;
    return 0;
}

void aead_bn_mont_mul(aead_bn *r, const aead_bn *a, const aead_bn *b,
                      const aead_bn_mont *mc)
{
    uint64_t x[AEAD_BN_LIMBS];
    uint64_t y[AEAD_BN_LIMBS];
    uint64_t t[AEAD_BN_LIMBS + 2u];
    uint32_t n = mc->n;
    uint32_t i;
    uint32_t j;

    for (i = 0u; i < n; i++) {
        x[i] = i < a->n ? a->w[i] : 0u;
        y[i] = i < b->n ? b->w[i] : 0u;
    }
    memset(t, 0, ((size_t)n + 2u) * sizeof(uint64_t));

    for (i = 0u; i < n; i++) {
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

            bn_mul64(x[i], y[j], &ph, &pl);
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

        u = t[0] * mc->n0inv;
        c = 0u;
        for (j = 0u; j < n; j++) {
            uint64_t ph;
            uint64_t pl;
            uint64_t s1;
            uint64_t c1;
            uint64_t s2;
            uint64_t c2;

            bn_mul64(u, mc->m.w[j], &ph, &pl);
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
            uint64_t mv = j < n ? mc->m.w[j] : 0u;
            uint64_t lt = t[j] < mv ? 1u : 0u;
            uint64_t eq = t[j] == mv ? 1u : 0u;

            sub[j] = t[j] - mv - borrow;
            borrow = lt | (eq & borrow);
        }
        mask = (uint64_t)0 - (uint64_t)(borrow ^ 1u);
        for (j = 0u; j < n; j++) {
            r->w[j] = (sub[j] & mask) | (t[j] & ~mask);
        }
        r->n = n;
        (void)aead_bn_norm(r);
    }
}

void aead_bn_mont_to(aead_bn *r, const aead_bn *a, const aead_bn_mont *mc)
{
    aead_bn red;
    uint64_t t[AEAD_BN_LIMBS + 1u];
    uint32_t n = mc->n;
    uint32_t i;
    uint32_t j;

    aead_bn_mod(&red, a, &mc->m);
    for (j = 0u; j < n; j++) {
        t[j] = j < red.n ? red.w[j] : 0u;
    }
    t[n] = 0u;
    for (i = 0u; i < 64u * n; i++) {
        uint64_t carry = 0u;
        uint64_t borrow = 0u;
        uint64_t sub[AEAD_BN_LIMBS + 1u];
        uint64_t mask;

        for (j = 0u; j <= n; j++) {
            uint64_t nv = (t[j] << 1) | carry;

            carry = t[j] >> 63;
            t[j] = nv;
        }
        for (j = 0u; j <= n; j++) {
            uint64_t mv = j < n ? mc->m.w[j] : 0u;
            uint64_t lt = t[j] < mv ? 1u : 0u;
            uint64_t eq = t[j] == mv ? 1u : 0u;

            sub[j] = t[j] - mv - borrow;
            borrow = lt | (eq & borrow);
        }
        mask = (uint64_t)0 - (uint64_t)(borrow ^ 1u);
        for (j = 0u; j <= n; j++) {
            t[j] = (sub[j] & mask) | (t[j] & ~mask);
        }
    }
    memcpy(r->w, t, (size_t)n * sizeof(uint64_t));
    r->n = n;
    (void)aead_bn_norm(r);
}

void aead_bn_mont_from(aead_bn *r, const aead_bn *a, const aead_bn_mont *mc)
{
    aead_bn one;

    aead_bn_set_u64(&one, 1u);
    aead_bn_mont_mul(r, a, &one, mc);
}

/* ------------------------------------------------------------------ */
/* Modular exponentiation                                              */
/* ------------------------------------------------------------------ */

static void bn_cswap(aead_bn *a, aead_bn *b, uint64_t bit)
{
    uint64_t mask = (uint64_t)0 - (bit & 1u);
    uint32_t i;
    uint32_t tn;

    for (i = 0u; i < AEAD_BN_LIMBS; i++) {
        uint64_t t = mask & (a->w[i] ^ b->w[i]);

        a->w[i] ^= t;
        b->w[i] ^= t;
    }
    tn = a->n ^ b->n;
    tn &= (uint32_t)mask;
    a->n ^= tn;
    b->n ^= tn;
}

void aead_bn_modpow_ct(aead_bn *r, const aead_bn *base, const aead_bn *exp,
                       uint32_t exp_bits, const aead_bn_mont *mc)
{
    aead_bn bmod;
    aead_bn r0;
    aead_bn r1;
    aead_bn t;
    aead_bn u;
    aead_bn one;
    uint32_t i;

    aead_bn_mod(&bmod, base, &mc->m);
    aead_bn_mont_to(&r1, &bmod, mc);
    aead_bn_set_u64(&one, 1u);
    aead_bn_mont_to(&r0, &one, mc);
    for (i = exp_bits; i-- > 0u;) {
        uint64_t bit = (uint64_t)(aead_bn_bit(exp, i) ? 1u : 0u);

        bn_cswap(&r0, &r1, bit);
        aead_bn_mont_mul(&t, &r0, &r1, mc);
        aead_bn_mont_mul(&u, &r0, &r0, mc);
        aead_bn_copy(&r1, &t);
        aead_bn_copy(&r0, &u);
        bn_cswap(&r0, &r1, bit);
    }
    aead_bn_mont_from(r, &r0, mc);
}

void aead_bn_modpow_pub(aead_bn *r, const aead_bn *base, const aead_bn *exp,
                        const aead_bn_mont *mc)
{
    aead_bn bmod;
    aead_bn tbl[16];
    aead_bn acc;
    aead_bn one;
    uint32_t bits = aead_bn_bits(exp);
    uint32_t width;
    uint32_t pos;
    uint32_t i;

    aead_bn_mod(&bmod, base, &mc->m);
    aead_bn_set_u64(&one, 1u);
    aead_bn_mont_to(&acc, &one, mc);
    if (bits == 0u) {
        aead_bn_mont_from(r, &acc, mc);
        return;
    }
    aead_bn_mont_to(&tbl[0], &one, mc);
    aead_bn_mont_to(&tbl[1], &bmod, mc);
    for (i = 2u; i < 16u; i++) {
        aead_bn_mont_mul(&tbl[i], &tbl[i - 1u], &tbl[1], mc);
    }
    width = ((bits + 3u) / 4u) * 4u;
    for (pos = width; pos > 0u; pos -= 4u) {
        unsigned b;
        uint32_t chunk = 0u;

        for (b = 0u; b < 4u; b++) {
            aead_bn_mont_mul(&acc, &acc, &acc, mc);
        }
        for (b = 0u; b < 4u; b++) {
            uint32_t idx = pos - 1u - b;

            chunk = (chunk << 1) | (uint32_t)(aead_bn_bit(exp, idx) ? 1u : 0u);
        }
        if (chunk != 0u) {
            aead_bn_mont_mul(&acc, &acc, &tbl[chunk], mc);
        }
    }
    aead_bn_mont_from(r, &acc, mc);
}

void aead_bn_modinv_prime(aead_bn *r, const aead_bn *a, const aead_bn *p)
{
    aead_bn_mont mc;
    aead_bn amod;
    aead_bn exp;
    aead_bn two;

    if (aead_bn_mont_init(&mc, p) != 0) {
        aead_bn_zero(r);
        return;
    }
    aead_bn_set_u64(&two, 2u);
    (void)aead_bn_sub(&exp, p, &two);
    aead_bn_mod(&amod, a, p);
    aead_bn_modpow_ct(r, &amod, &exp, aead_bn_bits(p), &mc);
}

/* ------------------------------------------------------------------ */
/* Primality                                                           */
/* ------------------------------------------------------------------ */

static void bn_small_primes(uint16_t *out, uint32_t *count)
{
    uint8_t composite[10000];
    uint32_t i;
    uint32_t k = 0u;

    memset(composite, 0, sizeof(composite));
    for (i = 2u; i < 10000u; i++) {
        if (composite[i] == 0u) {
            uint32_t j;

            out[k++] = (uint16_t)i;
            for (j = i * i; j < 10000u; j += i) {
                composite[j] = 1u;
            }
        }
    }
    *count = k;
}

static int bn_mr_round(const aead_bn *n, const aead_bn *nm1,
                       const aead_bn *d, uint32_t s, const aead_bn *a,
                       const aead_bn_mont *mc)
{
    aead_bn x;
    aead_bn t;
    uint32_t i;

    aead_bn_modpow_pub(&x, a, d, mc);
    if (aead_bn_is_one(&x)) {
        return 1;
    }
    if (aead_bn_cmp(&x, nm1) == 0) {
        return 1;
    }
    for (i = 1u; i < s; i++) {
        aead_bn_mul(&t, &x, &x);
        aead_bn_mod(&x, &t, n);
        if (aead_bn_cmp(&x, nm1) == 0) {
            return 1;
        }
        if (aead_bn_is_one(&x)) {
            return 0;
        }
    }
    return 0;
}

int aead_bn_is_probable_prime(const aead_bn *n, unsigned rounds)
{
    uint16_t primes[1300];
    uint32_t count = 0u;
    uint32_t i;
    aead_bn nm1;
    aead_bn d;
    aead_bn a;
    aead_bn nm3;
    aead_bn_mont mc;
    uint32_t s;
    unsigned r;
    size_t bytes;

    if (aead_bn_bits(n) < 2u) {
        return 0;
    }
    if (aead_bn_is_even(n)) {
        return n->n == 1u && n->w[0] == 2u;
    }
    bn_small_primes(primes, &count);
    for (i = 0u; i < count; i++) {
        if (aead_bn_mod_u64_small(n, primes[i]) == 0u) {
            aead_bn pv;

            aead_bn_set_u64(&pv, primes[i]);
            return aead_bn_cmp(n, &pv) == 0 ? 1 : 0;
        }
    }
    if (aead_bn_mont_init(&mc, n) != 0) {
        return 0;
    }
    aead_bn_set_u64(&nm1, 1u);
    (void)aead_bn_sub(&nm1, n, &nm1);
    s = aead_bn_trailing_zeros(&nm1);
    aead_bn_shr(&d, &nm1, s);
    aead_bn_set_u64(&nm3, 3u);
    (void)aead_bn_sub(&nm3, n, &nm3);
    bytes = ((size_t)aead_bn_bits(n) + 7u) / 8u;
    for (r = 0u; r < rounds; r++) {
        uint8_t buf[AEAD_BN_BYTES];
        aead_bn cand;

        if (aead_bn_random(buf, bytes) != 0) {
            return 0;
        }
        if ((aead_bn_bits(n) % 8u) != 0u) {
            buf[0] &= (uint8_t)(0xffu >> (8u - (aead_bn_bits(n) % 8u)));
        }
        aead_bn_from_be(&cand, buf, bytes);
        aead_bn_mod(&a, &cand, &nm3);
        aead_bn_set_u64(&cand, 2u);
        (void)aead_bn_add(&a, &a, &cand);
        if (!bn_mr_round(n, &nm1, &d, s, &a, &mc)) {
            aead_bn_zero(&a);
            return 0;
        }
    }
    aead_bn_zero(&a);
    return 1;
}

int aead_bn_gen_prime(aead_bn *p, uint32_t bits, unsigned rounds)
{
    size_t bytes;
    uint32_t guard;

    if (bits < 16u || bits > AEAD_BN_LIMBS * 64u) {
        return -1;
    }
    bytes = ((size_t)bits + 7u) / 8u;
    while (1) {
        uint8_t buf[AEAD_BN_BYTES];

        if (aead_bn_random(buf, bytes) != 0) {
            return -1;
        }
        if ((bits % 8u) != 0u) {
            buf[0] &= (uint8_t)(0xffu >> (8u - (bits % 8u)));
        }
        aead_bn_from_be(p, buf, bytes);
        aead_bn_set_bit(p, bits - 1u);
        aead_bn_set_bit(p, bits - 2u);
        aead_bn_set_bit(p, 0u);
        for (guard = 0u; guard < 20000u; guard++) {
            aead_bn two;

            if (aead_bn_is_probable_prime(p, rounds)) {
                return 0;
            }
            aead_bn_set_u64(&two, 2u);
            if (aead_bn_add(p, p, &two) != 0u) {
                break;
            }
            if (aead_bn_bits(p) > bits) {
                break;
            }
        }
    }
}
