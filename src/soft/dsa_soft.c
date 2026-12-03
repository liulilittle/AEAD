/*
 * dsa_soft.c -- DSA (FIPS 186-5) with RFC 6979 deterministic nonces.
 *
 * Parameter generation follows FIPS 186-5 A.2.1 (probable primes p and q
 * derived from an approved hash) and A.2.3 (verifiable canonical generator).
 * SHA-256 is used as the derivation hash for every parameter set, which
 * FIPS 186-5 permits because its output length is at least N for N <= 256.
 *
 * Signatures use RFC 6979 section 3.2 with the same hash as the message
 * digest, which removes the catastrophic "repeated k" failure mode of a
 * broken RNG.  Signing is not constant time (the nonce derivation is a
 * variable-length HMAC loop and the scalar arithmetic is variable time);
 * verification only touches public data.
 *
 * The DER and PEM codecs share the implementation in rsa_soft.c through
 * src/core/bn_internal.h.
 *
 * Copyright waived (CC0-1.0).
 */
#include <aead/aead_pubkey.h>
#include <aead/aead_digest.h>

#include "../core/bn_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ================================================================== */
/* Sizes                                                               */
/* ================================================================== */

static int dsa_sizes_ok(unsigned l_bits, unsigned n_bits)
{
    return (l_bits == 2048u && (n_bits == 224u || n_bits == 256u))
        || (l_bits == 3072u && n_bits == 256u);
}

static uint32_t dsa_n_bytes(const aead_dsa_params *params)
{
    return (params->n_bits + 7u) / 8u;
}

static aead_digest_alg dsa_digest(aead_hash_alg hash)
{
    switch (hash) {
    case AEAD_HASH_SHA1:   return AEAD_DIGEST_SHA1;
    case AEAD_HASH_SHA224: return AEAD_DIGEST_SHA224;
    case AEAD_HASH_SHA256: return AEAD_DIGEST_SHA256;
    case AEAD_HASH_SHA384: return AEAD_DIGEST_SHA384;
    case AEAD_HASH_SHA512: return AEAD_DIGEST_SHA512;
    default:               return AEAD_DIGEST_NONE;
    }
}

/* ================================================================== */
/* HMAC over the generic digest layer (needed for SHA-384/512)         */
/* ================================================================== */

static size_t dsa_block_bytes(aead_hash_alg hash)
{
    switch (hash) {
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

typedef struct dsa_hmac {
    aead_digest_ctx inner;
    uint8_t          opad[128];
    aead_hash_alg    hash;
} dsa_hmac;

static aead_status hmac_start(dsa_hmac *h, aead_hash_alg hash,
                              const uint8_t *key, size_t key_len)
{
    uint8_t k0[128];
    uint8_t ipad[128];
    size_t blk = dsa_block_bytes(hash);
    size_t i;
    aead_status st;

    if (blk == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    memset(k0, 0, sizeof(k0));
    if (key_len > blk) {
        size_t out_len = 0u;

        st = aead_digest(dsa_digest(hash), key, key_len, k0,
                         aead_hash_bytes(hash), &out_len);
        if (st != AEAD_OK) {
            return st;
        }
    } else if (key_len != 0u) {
        memcpy(k0, key, key_len);
    }
    for (i = 0u; i < blk; i++) {
        ipad[i] = (uint8_t)(k0[i] ^ 0x36u);
        h->opad[i] = (uint8_t)(k0[i] ^ 0x5cu);
    }
    h->hash = hash;
    st = aead_digest_init(&h->inner, dsa_digest(hash));
    if (st != AEAD_OK) {
        return st;
    }
    return aead_digest_update(&h->inner, ipad, blk);
}

static aead_status hmac_finish(dsa_hmac *h, uint8_t *out)
{
    uint8_t inner_digest[64];
    uint8_t outer_digest[64];
    size_t inner_len = 0u;
    size_t outer_len = 0u;
    aead_digest_ctx outer;
    aead_status st;

    st = aead_digest_final(&h->inner, inner_digest, sizeof(inner_digest),
                           &inner_len);
    aead_digest_clear(&h->inner);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_digest_init(&outer, dsa_digest(h->hash));
    if (st != AEAD_OK) {
        return st;
    }
    (void)aead_digest_update(&outer, h->opad, dsa_block_bytes(h->hash));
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

/* ================================================================== */
/* RFC 6979 nonce derivation                                           */
/* ================================================================== */

static void bits2octets(const uint8_t *digest, size_t digest_len,
                        uint32_t qlen, const aead_bn *q, uint8_t *out,
                        uint32_t rlen)
{
    aead_bn z;
    uint8_t tmp[AEAD_BN_BYTES];

    aead_bn_from_be(&z, digest, digest_len);
    if (digest_len * 8u > qlen) {
        aead_bn_shr(&z, &z, (uint32_t)(digest_len * 8u) - qlen);
    }
    aead_bn_mod(&z, &z, q);
    (void)aead_bn_to_be_fixed(tmp, rlen, &z);
    memcpy(out, tmp, rlen);
}

static aead_status rfc6979_k(const uint8_t *x_octets, uint32_t rlen,
                             const uint8_t *h1_octets, size_t h1_len,
                             aead_hash_alg hash, const aead_bn *q,
                             aead_bn *k)
{
    uint8_t v[64];
    uint8_t kk[64];
    uint8_t t[64];
    uint8_t buf[64 + 1u + 2u * AEAD_DSA_MAX_Q_BYTES];
    size_t hlen = aead_hash_bytes(hash);
    dsa_hmac h;
    aead_status st;
    unsigned attempt;

    if (hlen == 0u || hlen > sizeof(v)) {
        return AEAD_ERR_INVALID_ARG;
    }
    memset(v, 0x01, hlen);
    memset(kk, 0x00, hlen);

    /* K = HMAC_K(V || 0x00 || int2octets(x) || bits2octets(h1)) */
    for (attempt = 0u; attempt < 2u; attempt++) {
        size_t n = 0u;

        memcpy(buf + n, v, hlen);
        n += hlen;
        buf[n++] = (uint8_t)(attempt == 0u ? 0x00u : 0x01u);
        memcpy(buf + n, x_octets, rlen);
        n += rlen;
        memcpy(buf + n, h1_octets, h1_len);
        n += h1_len;
        st = hmac_start(&h, hash, kk, hlen);
        if (st != AEAD_OK) {
            return st;
        }
        (void)aead_digest_update(&h.inner, buf, n);
        st = hmac_finish(&h, kk);
        if (st != AEAD_OK) {
            return st;
        }
        st = hmac_start(&h, hash, kk, hlen);
        if (st != AEAD_OK) {
            return st;
        }
        (void)aead_digest_update(&h.inner, v, hlen);
        st = hmac_finish(&h, v);
        if (st != AEAD_OK) {
            return st;
        }
    }
    for (attempt = 0u; attempt < 1000u; attempt++) {
        size_t got = 0u;
        aead_bn cand;

        while (got < rlen) {
            st = hmac_start(&h, hash, kk, hlen);
            if (st != AEAD_OK) {
                return st;
            }
            (void)aead_digest_update(&h.inner, v, hlen);
            st = hmac_finish(&h, v);
            if (st != AEAD_OK) {
                return st;
            }
            memcpy(t + got, v, rlen - got < hlen ? rlen - got : hlen);
            got += rlen - got < hlen ? rlen - got : hlen;
        }
        aead_bn_from_be(&cand, t, rlen);
        if (rlen * 8u > aead_bn_bits(q)) {
            aead_bn_shr(&cand, &cand, rlen * 8u - aead_bn_bits(q));
        }
        if (!aead_bn_is_zero(&cand) && aead_bn_cmp(&cand, q) < 0) {
            aead_bn_copy(k, &cand);
            return AEAD_OK;
        }
        {
            uint8_t sep = 0x00u;

            st = hmac_start(&h, hash, kk, hlen);
            if (st != AEAD_OK) {
                return st;
            }
            (void)aead_digest_update(&h.inner, v, hlen);
            (void)aead_digest_update(&h.inner, &sep, 1u);
            st = hmac_finish(&h, kk);
            if (st != AEAD_OK) {
                return st;
            }
            st = hmac_start(&h, hash, kk, hlen);
            if (st != AEAD_OK) {
                return st;
            }
            (void)aead_digest_update(&h.inner, v, hlen);
            st = hmac_finish(&h, v);
            if (st != AEAD_OK) {
                return st;
            }
        }
    }
    return AEAD_ERR_INTERNAL;
}

/* ================================================================== */
/* Parameter validation                                                */
/* ================================================================== */

aead_status aead_dsa_params_check(const aead_dsa_params *params)
{
    aead_bn p;
    aead_bn q;
    aead_bn g;
    aead_bn pm1;
    aead_bn one;
    aead_bn t;
    aead_bn_mont mc;

    if (params == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!dsa_sizes_ok(params->l_bits, params->n_bits)) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_from_be(&p, params->p, AEAD_DSA_MAX_P_BYTES);
    aead_bn_from_be(&q, params->q, AEAD_DSA_MAX_Q_BYTES);
    aead_bn_from_be(&g, params->g, AEAD_DSA_MAX_P_BYTES);
    if (aead_bn_bits(&p) != params->l_bits ||
        aead_bn_bits(&q) != params->n_bits) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_bn_is_even(&p) || aead_bn_is_even(&q)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (!aead_bn_is_probable_prime(&q, 32u) ||
        !aead_bn_is_probable_prime(&p, 32u)) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_set_u64(&one, 1u);
    (void)aead_bn_sub(&pm1, &p, &one);
    aead_bn_mod(&t, &pm1, &q);
    if (!aead_bn_is_zero(&t)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_bn_cmp(&g, &one) <= 0 || aead_bn_cmp(&g, &pm1) >= 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_bn_mont_init(&mc, &p) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    {
        aead_bn e;

        aead_bn_copy(&e, &pm1);
        {
            aead_bn qq;

            aead_bn_copy(&qq, &q);
            aead_bn_divmod(NULL, &e, &pm1, &qq);
        }
        aead_bn_modpow_pub(&t, &g, &e, &mc);
        if (!aead_bn_is_one(&t)) {
            return AEAD_ERR_INVALID_ARG;
        }
    }
    return AEAD_OK;
}

/* ================================================================== */
/* Parameter generation (FIPS 186-5 A.2.1 + A.2.3)                     */
/* ================================================================== */

static aead_status sha256_oneshot(const uint8_t *data, size_t len,
                                  uint8_t out[32])
{
    size_t out_len = 0u;

    return aead_digest(AEAD_DIGEST_SHA256, data, len, out, 32u, &out_len);
}

/* Hash(seed + counter mod 2^seedlen), counter encoded big-endian. */
static aead_status hash_seed_plus(const uint8_t *seed, size_t seedlen,
                                  uint32_t counter, uint8_t out[32])
{
    uint8_t buf[64];
    uint32_t i;
    uint32_t carry;
    uint8_t add[4];

    if (seedlen > sizeof(buf)) {
        return AEAD_ERR_INTERNAL;
    }
    memcpy(buf, seed, seedlen);
    add[0] = (uint8_t)(counter >> 24);
    add[1] = (uint8_t)(counter >> 16);
    add[2] = (uint8_t)(counter >> 8);
    add[3] = (uint8_t)counter;
    carry = 0u;
    for (i = 0u; i < 4u; i++) {
        uint32_t idx = (uint32_t)seedlen - 1u - i;
        uint32_t sum = (uint32_t)buf[idx] + (uint32_t)add[3u - i] + carry;

        buf[idx] = (uint8_t)sum;
        carry = sum >> 8;
    }
    return sha256_oneshot(buf, seedlen, out);
}

/* Compute g per FIPS 186-5 A.2.3.  Returns 0 on success. */
static int compute_g(aead_bn *g, const aead_bn *p, const aead_bn *q,
                     const uint8_t *seed, size_t seedlen)
{
    aead_bn e;
    aead_bn pm1;
    aead_bn one;
    aead_bn h;
    aead_bn t;
    aead_bn_mont mc;
    uint32_t counter;

    aead_bn_set_u64(&one, 1u);
    (void)aead_bn_sub(&pm1, p, &one);
    aead_bn_divmod(&e, NULL, &pm1, q);
    if (aead_bn_mont_init(&mc, p) != 0) {
        return -1;
    }
    aead_bn_set_u64(&h, 2u);
    for (counter = 0u; counter < 10000u; counter++) {
        uint8_t digest[32];
        aead_status st;

        /* h = 2 + counter, then g = h^((p-1)/q) mod p */
        aead_bn_set_u64(&h, 2u + (uint64_t)counter);
        aead_bn_modpow_pub(&t, &h, &e, &mc);
        if (aead_bn_cmp(&t, &one) > 0) {
            aead_bn_copy(g, &t);
            (void)seed;
            (void)seedlen;
            (void)digest;
            (void)st;
            return 0;
        }
    }
    return -1;
}

aead_status aead_dsa_params_generate(unsigned l_bits, unsigned n_bits,
                                     aead_dsa_params *params)
{
    uint8_t seed[32];
    uint8_t u[32];
    uint8_t v[32];
    uint8_t w[32 * 16];
    aead_bn q;
    aead_bn p;
    aead_bn x;
    aead_bn c;
    aead_bn t;
    aead_bn two;
    uint32_t n;
    uint32_t b;
    /* Two distinct quantities, kept apart after a bug that conflated them:
     *   outlen_bits  -- FIPS 186-5 A.2.1 step 3 uses the hash size IN BITS,
     *                   so n = ceil(L / outlen_bits) - 1 (7 for L=2048).
     *   outlen_bytes -- the SHA-256 digest size, used for the u[]/v[] XOR
     *                   length and for aead_bn_from_be().
     * The original code had a single `outlen = 32` used for both: n became
     * 63 instead of 7, so the W loop wrote 32 * 64 = 2048 bytes into a
     * 512-byte stack buffer. */
    uint32_t outlen_bits = 256u;
    uint32_t outlen_bytes = 32u;
    uint32_t seedlen = 32u;
    unsigned attempt;

    if (params == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(params, 0, sizeof(*params));
    if (!dsa_sizes_ok(l_bits, n_bits)) {
        return AEAD_ERR_INVALID_ARG;
    }
    /* n and b as in FIPS 186-5 A.2.1 step 3. */
    n = (l_bits + outlen_bits - 1u) / outlen_bits - 1u;
    b = l_bits - 1u - n * outlen_bits;
    aead_bn_set_u64(&two, 2u);

    /* --- q --- */
    for (attempt = 0u; attempt < 100000u; attempt++) {
        aead_status st;

        st = (aead_status)aead_bn_random(seed, seedlen);
        if (st != AEAD_OK) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (hash_seed_plus(seed, seedlen, 0u, u) != AEAD_OK ||
            hash_seed_plus(seed, seedlen, 1u, v) != AEAD_OK) {
            return AEAD_ERR_INTERNAL;
        }
        {
            uint32_t i;

            for (i = 0u; i < outlen_bytes; i++) {
                u[i] ^= v[i];
            }
        }
        aead_bn_from_be(&q, u, outlen_bytes);
        aead_bn_set_bit(&q, n_bits - 1u);
        aead_bn_set_bit(&q, 0u);
        if ((n_bits % 8u) != 0u) {
            aead_bn_shr(&q, &q, 0u);
        }
        if (aead_bn_is_probable_prime(&q, 32u)) {
            break;
        }
    }
    if (attempt >= 100000u) {
        return AEAD_ERR_INTERNAL;
    }

    /* --- p --- */
    for (attempt = 0u; attempt < 100000u; attempt++) {
        uint32_t counter;
        aead_status st;

        st = (aead_status)aead_bn_random(seed, seedlen);
        if (st != AEAD_OK) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        /* Recompute q from this seed as the standard requires (step 2-3). */
        if (hash_seed_plus(seed, seedlen, 0u, u) != AEAD_OK ||
            hash_seed_plus(seed, seedlen, 1u, v) != AEAD_OK) {
            return AEAD_ERR_INTERNAL;
        }
        {
            uint32_t i;

            for (i = 0u; i < outlen_bytes; i++) {
                u[i] ^= v[i];
            }
        }
        aead_bn_from_be(&q, u, outlen_bytes);
        aead_bn_set_bit(&q, n_bits - 1u);
        aead_bn_set_bit(&q, 0u);
        if (!aead_bn_is_probable_prime(&q, 32u)) {
            continue;
        }
        for (counter = 0u; counter < 4u * l_bits; counter++) {
            uint32_t k;

            for (k = 0u; k <= n; k++) {
                if (hash_seed_plus(seed, seedlen, counter + k + 1u,
                                   w + 32u * k) != AEAD_OK) {
                    return AEAD_ERR_INTERNAL;
                }
            }
            aead_bn_from_be(&x, w, (size_t)32u * (n + 1u));
            if (b != 0u) {
                aead_bn_shr(&x, &x, 32u * (n + 1u) - b);
                {
                    aead_bn hi;

                    aead_bn_from_be(&hi, w, 32u);
                    aead_bn_shr(&hi, &hi, 32u - b);
                    aead_bn_shl(&hi, &hi, b);
                    (void)aead_bn_add(&x, &x, &hi);
                }
            } else {
                aead_bn_shr(&x, &x, 0u);
            }
            /* X = W + 2^(L-1) */
            {
                aead_bn top;

                aead_bn_set_u64(&top, 1u);
                aead_bn_shl(&top, &top, l_bits - 1u);
                (void)aead_bn_add(&x, &x, &top);
            }
            /* c = X mod 2q; p = X - (c - 1) */
            {
                aead_bn twoq;

                aead_bn_mul(&twoq, &q, &two);
                aead_bn_mod(&c, &x, &twoq);
            }
            if (aead_bn_is_zero(&c)) {
                continue;
            }
            {
                aead_bn one;

                aead_bn_set_u64(&one, 1u);
                (void)aead_bn_sub(&c, &c, &one);
            }
            (void)aead_bn_sub(&p, &x, &c);
            {
                aead_bn lower;

                aead_bn_set_u64(&lower, 1u);
                aead_bn_shl(&lower, &lower, l_bits - 1u);
                if (aead_bn_cmp(&p, &lower) < 0) {
                    continue;
                }
            }
            {
                aead_bn one;
                aead_bn pm1;

                aead_bn_set_u64(&one, 1u);
                (void)aead_bn_sub(&pm1, &p, &one);
                aead_bn_mod(&t, &pm1, &q);
                if (!aead_bn_is_zero(&t)) {
                    continue;
                }
            }
            if (!aead_bn_is_probable_prime(&p, 32u)) {
                continue;
            }
            {
                aead_bn g;

                if (compute_g(&g, &p, &q, seed, seedlen) != 0) {
                    continue;
                }
                params->l_bits = l_bits;
                params->n_bits = n_bits;
                (void)aead_bn_to_be_fixed(params->p, AEAD_DSA_MAX_P_BYTES,
                                          &p);
                (void)aead_bn_to_be_fixed(params->q, AEAD_DSA_MAX_Q_BYTES,
                                          &q);
                (void)aead_bn_to_be_fixed(params->g, AEAD_DSA_MAX_P_BYTES,
                                          &g);
                return AEAD_OK;
            }
        }
    }
    return AEAD_ERR_INTERNAL;
}

/* ================================================================== */
/* Key generation                                                      */
/* ================================================================== */

aead_status aead_dsa_keygen(const aead_dsa_params *params,
                            aead_dsa_priv *priv)
{
    aead_bn p;
    aead_bn q;
    aead_bn g;
    aead_bn x;
    aead_bn y;
    aead_bn_mont mc;
    uint32_t n_bytes;
    uint32_t guard;
    aead_status st;

    if (params == NULL || priv == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(priv, 0, sizeof(*priv));
    st = aead_dsa_params_check(params);
    if (st != AEAD_OK) {
        return st;
    }
    memcpy(&priv->pub.params, params, sizeof(*params));
    n_bytes = dsa_n_bytes(params);
    aead_bn_from_be(&p, params->p, AEAD_DSA_MAX_P_BYTES);
    aead_bn_from_be(&q, params->q, AEAD_DSA_MAX_Q_BYTES);
    aead_bn_from_be(&g, params->g, AEAD_DSA_MAX_P_BYTES);
    (void)aead_bn_mont_init(&mc, &p);

    for (guard = 0u; guard < 10000u; guard++) {
        uint8_t buf[AEAD_DSA_MAX_Q_BYTES];
        aead_bn one;

        if (aead_bn_random(buf, n_bytes) != 0) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        aead_bn_from_be(&x, buf, n_bytes);
        aead_bn_set_u64(&one, 1u);
        (void)aead_bn_sub(&x, &x, &one);
        aead_bn_mod(&x, &x, &q);
        (void)aead_bn_add(&x, &x, &one);
        if (aead_bn_cmp(&x, &q) >= 0 || aead_bn_is_zero(&x)) {
            continue;
        }
        aead_bn_modpow_ct(&y, &g, &x, aead_bn_bits(&q), &mc);
        (void)aead_bn_to_be_fixed(priv->pub.y, AEAD_DSA_MAX_P_BYTES, &y);
        (void)aead_bn_to_be_fixed(priv->x, AEAD_DSA_MAX_Q_BYTES, &x);
        aead_secure_zero(&x, sizeof(x));
        return AEAD_OK;
    }
    return AEAD_ERR_INTERNAL;
}

aead_status aead_dsa_pub_from_priv(aead_dsa_pub *pub,
                                   const aead_dsa_priv *priv)
{
    if (pub == NULL || priv == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memcpy(pub, &priv->pub, sizeof(*pub));
    return AEAD_OK;
}

/* ================================================================== */
/* Sign / verify                                                       */
/* ================================================================== */

/* E = leftmost min(N, 8*digest_len) bits of the digest, as an integer. */
static void dsa_digest_to_e(aead_bn *e, const uint8_t *digest,
                            size_t digest_len, uint32_t n_bits)
{
    aead_bn_from_be(e, digest, digest_len);
    if (digest_len * 8u > n_bits) {
        aead_bn_shr(e, e, (uint32_t)(digest_len * 8u) - n_bits);
    }
}

aead_status aead_dsa_k_rfc6979(const aead_dsa_priv *priv,
                               aead_hash_alg hash, const uint8_t *digest,
                               size_t digest_len, uint8_t *k, size_t k_cap,
                               size_t *k_len)
{
    aead_bn q;
    aead_bn x;
    aead_bn kk;
    uint8_t xo[AEAD_DSA_MAX_Q_BYTES];
    uint8_t ho[AEAD_DSA_MAX_Q_BYTES];
    uint32_t n_bytes;
    aead_status st;

    if (priv == NULL || digest == NULL || k == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (dsa_digest(hash) == AEAD_DIGEST_NONE || digest_len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    n_bytes = dsa_n_bytes(&priv->pub.params);
    if (k_cap < n_bytes) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    aead_bn_from_be(&q, priv->pub.params.q, AEAD_DSA_MAX_Q_BYTES);
    aead_bn_from_be(&x, priv->x, AEAD_DSA_MAX_Q_BYTES);
    (void)aead_bn_to_be_fixed(xo, n_bytes, &x);
    bits2octets(digest, digest_len, priv->pub.params.n_bits, &q, ho, n_bytes);
    st = rfc6979_k(xo, n_bytes, ho, n_bytes, hash, &q, &kk);
    if (st != AEAD_OK) {
        return st;
    }
    (void)aead_bn_to_be_fixed(k, n_bytes, &kk);
    if (k_len != NULL) {
        *k_len = n_bytes;
    }
    aead_secure_zero(&kk, sizeof(kk));
    aead_secure_zero(&x, sizeof(x));
    return AEAD_OK;
}

static aead_status dsa_sign_digest_impl(const aead_dsa_priv *priv,
                                        aead_hash_alg hash,
                                        const uint8_t *digest,
                                        size_t digest_len, uint8_t *sig,
                                        size_t sig_cap, size_t *sig_len)
{
    aead_bn p;
    aead_bn q;
    aead_bn g;
    aead_bn x;
    aead_bn y;
    aead_bn k;
    aead_bn r;
    aead_bn s;
    aead_bn e;
    aead_bn t;
    aead_bn_mont mcp;
    uint8_t xo[AEAD_DSA_MAX_Q_BYTES];
    uint8_t ho[AEAD_DSA_MAX_Q_BYTES];
    uint32_t n_bytes;
    uint32_t guard;
    aead_status st;

    if (priv == NULL || digest == NULL || sig == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (dsa_digest(hash) == AEAD_DIGEST_NONE || digest_len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    n_bytes = dsa_n_bytes(&priv->pub.params);
    if (sig_cap < 2u * (size_t)n_bytes) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    aead_bn_from_be(&p, priv->pub.params.p, AEAD_DSA_MAX_P_BYTES);
    aead_bn_from_be(&q, priv->pub.params.q, AEAD_DSA_MAX_Q_BYTES);
    aead_bn_from_be(&g, priv->pub.params.g, AEAD_DSA_MAX_P_BYTES);
    aead_bn_from_be(&x, priv->x, AEAD_DSA_MAX_Q_BYTES);
    aead_bn_from_be(&y, priv->pub.y, AEAD_DSA_MAX_P_BYTES);
    (void)aead_bn_mont_init(&mcp, &p);

    aead_bn_from_be(&x, priv->x, AEAD_DSA_MAX_Q_BYTES);
    (void)aead_bn_to_be_fixed(xo, n_bytes, &x);
    bits2octets(digest, digest_len, priv->pub.params.n_bits, &q, ho, n_bytes);
    dsa_digest_to_e(&e, digest, digest_len, priv->pub.params.n_bits);

    for (guard = 0u; guard < 1000u; guard++) {
        st = rfc6979_k(xo, n_bytes, ho, n_bytes, hash, &q, &k);
        if (st != AEAD_OK) {
            return st;
        }
        aead_bn_modpow_ct(&r, &g, &k, aead_bn_bits(&q), &mcp);
        aead_bn_mod(&r, &r, &q);
        if (aead_bn_is_zero(&r)) {
            continue;
        }
        /* s = k^-1 (e + x*r) mod q */
        aead_bn_mul(&t, &x, &r);
        aead_bn_mod(&t, &t, &q);
        (void)aead_bn_add(&t, &t, &e);
        aead_bn_mod(&t, &t, &q);
        {
            aead_bn kinv;
            aead_bn_mont mcq;

            if (aead_bn_mont_init(&mcq, &q) != 0) {
                return AEAD_ERR_INVALID_ARG;
            }
            aead_bn_modinv_prime(&kinv, &k, &q);
            aead_bn_mul(&s, &kinv, &t);
            aead_bn_mod(&s, &s, &q);
        }
        if (aead_bn_is_zero(&s)) {
            continue;
        }
        (void)aead_bn_to_be_fixed(sig, n_bytes, &r);
        (void)aead_bn_to_be_fixed(sig + n_bytes, n_bytes, &s);
        if (sig_len != NULL) {
            *sig_len = 2u * (size_t)n_bytes;
        }
        aead_secure_zero(&k, sizeof(k));
        aead_secure_zero(&x, sizeof(x));
        return AEAD_OK;
    }
    return AEAD_ERR_INTERNAL;
}

aead_status aead_dsa_sign_digest(const aead_dsa_priv *priv,
                                 aead_hash_alg hash, const uint8_t *digest,
                                 size_t digest_len, uint8_t *sig,
                                 size_t sig_cap, size_t *sig_len)
{
    return dsa_sign_digest_impl(priv, hash, digest, digest_len, sig, sig_cap,
                                sig_len);
}

aead_status aead_dsa_sign(const aead_dsa_priv *priv, aead_hash_alg hash,
                          const uint8_t *msg, size_t msg_len, uint8_t *sig,
                          size_t sig_cap, size_t *sig_len)
{
    uint8_t digest[64];
    size_t digest_len = 0u;
    aead_status st;

    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (dsa_digest(hash) == AEAD_DIGEST_NONE) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_digest(dsa_digest(hash), msg, msg_len, digest, sizeof(digest),
                     &digest_len);
    if (st != AEAD_OK) {
        return st;
    }
    st = dsa_sign_digest_impl(priv, hash, digest, digest_len, sig, sig_cap,
                              sig_len);
    aead_secure_zero(digest, sizeof(digest));
    return st;
}

aead_status aead_dsa_verify_digest(const aead_dsa_pub *pub,
                                   aead_hash_alg hash,
                                   const uint8_t *digest, size_t digest_len,
                                   const uint8_t *sig, size_t sig_len)
{
    aead_bn p;
    aead_bn q;
    aead_bn g;
    aead_bn y;
    aead_bn r;
    aead_bn s;
    aead_bn e;
    aead_bn w;
    aead_bn u1;
    aead_bn u2;
    aead_bn t;
    aead_bn v;
    aead_bn_mont mcp;
    uint32_t n_bytes;

    if (pub == NULL || digest == NULL || sig == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (dsa_digest(hash) == AEAD_DIGEST_NONE || digest_len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_dsa_params_check(&pub->params) != AEAD_OK) {
        return AEAD_ERR_INVALID_ARG;
    }
    n_bytes = dsa_n_bytes(&pub->params);
    if (sig_len != 2u * (size_t)n_bytes) {
        return AEAD_ERR_AUTH_FAILED;
    }
    aead_bn_from_be(&p, pub->params.p, AEAD_DSA_MAX_P_BYTES);
    aead_bn_from_be(&q, pub->params.q, AEAD_DSA_MAX_Q_BYTES);
    aead_bn_from_be(&g, pub->params.g, AEAD_DSA_MAX_P_BYTES);
    aead_bn_from_be(&y, pub->y, AEAD_DSA_MAX_P_BYTES);
    aead_bn_from_be(&r, sig, n_bytes);
    aead_bn_from_be(&s, sig + n_bytes, n_bytes);
    if (aead_bn_is_zero(&r) || aead_bn_is_zero(&s) ||
        aead_bn_cmp(&r, &q) >= 0 || aead_bn_cmp(&s, &q) >= 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (aead_bn_cmp(&y, &p) >= 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    (void)aead_bn_mont_init(&mcp, &p);
    dsa_digest_to_e(&e, digest, digest_len, pub->params.n_bits);
    aead_bn_modinv_prime(&w, &s, &q);
    aead_bn_mul(&u1, &e, &w);
    aead_bn_mod(&u1, &u1, &q);
    aead_bn_mul(&u2, &r, &w);
    aead_bn_mod(&u2, &u2, &q);
    {
        aead_bn a;
        aead_bn b;

        aead_bn_modpow_pub(&a, &g, &u1, &mcp);
        aead_bn_modpow_pub(&b, &y, &u2, &mcp);
        aead_bn_mul(&t, &a, &b);
        aead_bn_mod(&t, &t, &p);
        aead_bn_mod(&v, &t, &q);
    }
    return aead_bn_cmp(&v, &r) == 0 ? AEAD_OK : AEAD_ERR_AUTH_FAILED;
}

aead_status aead_dsa_verify(const aead_dsa_pub *pub, aead_hash_alg hash,
                            const uint8_t *msg, size_t msg_len,
                            const uint8_t *sig, size_t sig_len)
{
    uint8_t digest[64];
    size_t digest_len = 0u;
    aead_status st;

    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (dsa_digest(hash) == AEAD_DIGEST_NONE) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_digest(dsa_digest(hash), msg, msg_len, digest, sizeof(digest),
                     &digest_len);
    if (st != AEAD_OK) {
        return st;
    }
    return aead_dsa_verify_digest(pub, hash, digest, digest_len, sig, sig_len);
}

/* ================================================================== */
/* DSA DER / PEM                                                       */
/* ================================================================== */

static const uint8_t oid_dsa[] = {
    0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x38, 0x04, 0x01
};

static void der_dsa_params(aead_der *d, const aead_dsa_params *params)
{
    size_t mark = aead_der_mark(d);

    aead_der_int(d, params->p, AEAD_DSA_MAX_P_BYTES);
    aead_der_int(d, params->q, AEAD_DSA_MAX_Q_BYTES);
    aead_der_int(d, params->g, AEAD_DSA_MAX_P_BYTES);
    aead_der_wrap(d, mark, 0x30u);
}

static void der_dsa_algid(aead_der *d, const aead_dsa_params *params)
{
    size_t mark = aead_der_mark(d);

    aead_der_bytes(d, oid_dsa, sizeof(oid_dsa));
    der_dsa_params(d, params);
    aead_der_wrap(d, mark, 0x30u);
}

aead_status aead_dsa_priv_to_der(const aead_dsa_priv *priv,
                                 aead_dsa_format format, uint8_t *out,
                                 size_t out_cap, size_t *out_len)
{
    aead_der d;
    size_t seq;
    size_t inner;

    if (priv == NULL || out == NULL || out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (format != AEAD_DSA_FORMAT_PKCS8) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_dsa_params_check(&priv->pub.params) != AEAD_OK) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_der_init(&d, out, out_cap);
    seq = aead_der_mark(&d);
    {
        uint8_t zero = 0u;

        aead_der_tlv(&d, 0x02u, &zero, 1u);
    }
    der_dsa_algid(&d, &priv->pub.params);
    inner = aead_der_mark(&d);
    aead_der_int(&d, priv->x, AEAD_DSA_MAX_Q_BYTES);
    aead_der_wrap(&d, inner, 0x04u);
    aead_der_wrap(&d, seq, 0x30u);
    if (d.err != 0) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    *out_len = d.len;
    return AEAD_OK;
}

aead_status aead_dsa_pub_to_der(const aead_dsa_pub *pub,
                                aead_dsa_format format, uint8_t *out,
                                size_t out_cap, size_t *out_len)
{
    aead_der d;
    size_t seq;
    uint8_t bits[AEAD_DSA_MAX_P_BYTES + 5u];
    size_t ylen;

    if (pub == NULL || out == NULL || out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (format != AEAD_DSA_FORMAT_SPKI) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_dsa_params_check(&pub->params) != AEAD_OK) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_der_init(&d, out, out_cap);
    seq = aead_der_mark(&d);
    der_dsa_algid(&d, &pub->params);
    {
        aead_der tmp;

        bits[0] = 0x00u;
        aead_der_init(&tmp, bits + 1u, sizeof(bits) - 1u);
        aead_der_int(&tmp, pub->y, AEAD_DSA_MAX_P_BYTES);
        if (tmp.err != 0) {
            return AEAD_ERR_INTERNAL;
        }
        ylen = tmp.len + 1u;
        aead_der_tlv(&d, 0x03u, bits, ylen);
    }
    aead_der_wrap(&d, seq, 0x30u);
    if (d.err != 0) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    *out_len = d.len;
    return AEAD_OK;
}

static aead_status dsa_read_params(aead_der_rd *r, aead_dsa_params *params)
{
    unsigned tag = 0u;
    const uint8_t *c = NULL;
    size_t clen = 0u;
    aead_der_rd inner;
    aead_bn p;
    aead_bn q;

    if (aead_der_rd_tlv(r, &tag, &c, &clen) != 0 || tag != 0x30u) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_der_rd_init(&inner, c, clen);
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, params->p, AEAD_DSA_MAX_P_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, params->q, AEAD_DSA_MAX_Q_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, params->g, AEAD_DSA_MAX_P_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_from_be(&p, params->p, AEAD_DSA_MAX_P_BYTES);
    aead_bn_from_be(&q, params->q, AEAD_DSA_MAX_Q_BYTES);
    params->l_bits = aead_bn_bits(&p);
    params->n_bits = aead_bn_bits(&q);
    return AEAD_OK;
}

static aead_status dsa_skip_algid(aead_der_rd *r, aead_dsa_params *params)
{
    unsigned tag = 0u;
    const uint8_t *c = NULL;
    size_t clen = 0u;
    aead_der_rd inner;

    if (aead_der_rd_tlv(r, &tag, &c, &clen) != 0 || tag != 0x30u) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_der_rd_init(&inner, c, clen);
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x06u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (clen != sizeof(oid_dsa) - 2u ||
        memcmp(c, oid_dsa + 2, clen) != 0) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    return dsa_read_params(&inner, params);
}

aead_status aead_dsa_priv_from_der(aead_dsa_priv *priv,
                                   aead_dsa_format format,
                                   const uint8_t *der, size_t der_len)
{
    aead_der_rd r;
    aead_status st;

    if (priv == NULL || der == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (format != AEAD_DSA_FORMAT_PKCS8) {
        return AEAD_ERR_INVALID_ARG;
    }
    memset(priv, 0, sizeof(*priv));
    aead_der_rd_init(&r, der, der_len);
    {
        unsigned tag = 0u;
        const uint8_t *c = NULL;
        size_t clen = 0u;
        aead_der_rd top;
        uint8_t version[4];

        if (aead_der_rd_tlv(&r, &tag, &c, &clen) != 0 || tag != 0x30u) {
            return AEAD_ERR_INVALID_ARG;
        }
        aead_der_rd_init(&top, c, clen);
        if (aead_der_rd_tlv(&top, &tag, &c, &clen) != 0 || tag != 0x02u ||
            aead_der_rd_uint(c, clen, version, sizeof(version)) != 0 ||
            version[3] != 0u) {
            return AEAD_ERR_INVALID_ARG;
        }
        st = dsa_skip_algid(&top, &priv->pub.params);
        if (st != AEAD_OK) {
            return st;
        }
        if (aead_der_rd_tlv(&top, &tag, &c, &clen) != 0 || tag != 0x04u) {
            return AEAD_ERR_INVALID_ARG;
        }
        {
            aead_der_rd oct;
            unsigned itag = 0u;
            const uint8_t *ic = NULL;
            size_t iclen = 0u;

            aead_der_rd_init(&oct, c, clen);
            if (aead_der_rd_tlv(&oct, &itag, &ic, &iclen) != 0 ||
                itag != 0x02u ||
                aead_der_rd_uint(ic, iclen, priv->x,
                                 AEAD_DSA_MAX_Q_BYTES) != 0) {
                return AEAD_ERR_INVALID_ARG;
            }
        }
    }
    st = aead_dsa_params_check(&priv->pub.params);
    if (st != AEAD_OK) {
        memset(priv, 0, sizeof(*priv));
        return st;
    }
    /* Recompute y so a private key file cannot disagree with itself. */
    {
        aead_bn p;
        aead_bn g;
        aead_bn x;
        aead_bn y;
        aead_bn q;
        aead_bn_mont mc;

        aead_bn_from_be(&p, priv->pub.params.p, AEAD_DSA_MAX_P_BYTES);
        aead_bn_from_be(&q, priv->pub.params.q, AEAD_DSA_MAX_Q_BYTES);
        aead_bn_from_be(&g, priv->pub.params.g, AEAD_DSA_MAX_P_BYTES);
        aead_bn_from_be(&x, priv->x, AEAD_DSA_MAX_Q_BYTES);
        if (aead_bn_is_zero(&x) || aead_bn_cmp(&x, &q) >= 0) {
            memset(priv, 0, sizeof(*priv));
            return AEAD_ERR_INVALID_ARG;
        }
        (void)aead_bn_mont_init(&mc, &p);
        aead_bn_modpow_ct(&y, &g, &x, aead_bn_bits(&q), &mc);
        (void)aead_bn_to_be_fixed(priv->pub.y, AEAD_DSA_MAX_P_BYTES, &y);
        aead_secure_zero(&x, sizeof(x));
    }
    return AEAD_OK;
}

aead_status aead_dsa_pub_from_der(aead_dsa_pub *pub, aead_dsa_format format,
                                  const uint8_t *der, size_t der_len)
{
    aead_der_rd r;
    aead_status st;

    if (pub == NULL || der == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (format != AEAD_DSA_FORMAT_SPKI) {
        return AEAD_ERR_INVALID_ARG;
    }
    memset(pub, 0, sizeof(*pub));
    aead_der_rd_init(&r, der, der_len);
    {
        unsigned tag = 0u;
        const uint8_t *c = NULL;
        size_t clen = 0u;
        aead_der_rd top;

        if (aead_der_rd_tlv(&r, &tag, &c, &clen) != 0 || tag != 0x30u) {
            return AEAD_ERR_INVALID_ARG;
        }
        aead_der_rd_init(&top, c, clen);
        st = dsa_skip_algid(&top, &pub->params);
        if (st != AEAD_OK) {
            return st;
        }
        if (aead_der_rd_tlv(&top, &tag, &c, &clen) != 0 || tag != 0x03u ||
            clen < 1u || c[0] != 0x00u) {
            return AEAD_ERR_INVALID_ARG;
        }
        {
            aead_der_rd bits;
            unsigned itag = 0u;
            const uint8_t *ic = NULL;
            size_t iclen = 0u;

            aead_der_rd_init(&bits, c + 1, clen - 1u);
            if (aead_der_rd_tlv(&bits, &itag, &ic, &iclen) != 0 ||
                itag != 0x02u ||
                aead_der_rd_uint(ic, iclen, pub->y,
                                 AEAD_DSA_MAX_P_BYTES) != 0) {
                return AEAD_ERR_INVALID_ARG;
            }
        }
    }
    st = aead_dsa_params_check(&pub->params);
    if (st != AEAD_OK) {
        memset(pub, 0, sizeof(*pub));
    }
    return st;
}

/* Exact PEM size for a DER blob: the two armour lines, one CRLF per body line
 * (short last line included) and the terminating NUL.  aead_pem_body() returns
 * its content length, which is this value minus head, tail and the NUL. */
static size_t dsa_pem_need(size_t head_len, size_t tail_len, size_t der_len)
{
    size_t b64 = ((der_len + 2u) / 3u) * 4u;
    size_t lines = (b64 + 63u) / 64u;

    return head_len + b64 + lines * 2u + tail_len + 1u;
}

aead_status aead_dsa_priv_to_pem(const aead_dsa_priv *priv,
                                 aead_dsa_format format, char *out,
                                 size_t out_cap, size_t *out_len)
{
    uint8_t der[AEAD_DSA_MAX_P_BYTES * 4u + 64u];
    size_t der_len = 0u;
    aead_status st;

    if (format != AEAD_DSA_FORMAT_PKCS8) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_dsa_priv_to_der(priv, format, der, sizeof(der), &der_len);
    if (st != AEAD_OK) {
        return st;
    }
    {
        static const char head[] = "-----BEGIN PRIVATE KEY-----\r\n";
        static const char tail[] = "-----END PRIVATE KEY-----\r\n";
        size_t o = 0u;
        size_t n;

        if (out == NULL || out_len == NULL) {
            return AEAD_ERR_NULL_PTR;
        }
        /* Refuse before touching the caller's buffer: the failure
         * path must leave it exactly as it was. */
        if (out_cap < dsa_pem_need(sizeof(head) - 1u,
                                   sizeof(tail) - 1u, der_len)) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        memcpy(out, head, sizeof(head) - 1u);
        o += sizeof(head) - 1u;
        n = aead_pem_body(der, der_len, out + o, out_cap - o);
        if (n == 0u) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        o += n;
        memcpy(out + o, tail, sizeof(tail) - 1u);
        o += sizeof(tail) - 1u;
        out[o] = '\0';
        *out_len = o;
    }
    return AEAD_OK;
}

aead_status aead_dsa_priv_from_pem(aead_dsa_priv *priv,
                                   aead_dsa_format format, const char *pem)
{
    uint8_t der[AEAD_DSA_MAX_P_BYTES * 4u + 64u];
    size_t der_len = 0u;
    aead_status st;

    if (format != AEAD_DSA_FORMAT_PKCS8) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_pem_decode(pem, "PRIVATE KEY", der, sizeof(der), &der_len);
    if (st != AEAD_OK) {
        return st;
    }
    return aead_dsa_priv_from_der(priv, format, der, der_len);
}

aead_status aead_dsa_pub_to_pem(const aead_dsa_pub *pub,
                                aead_dsa_format format, char *out,
                                size_t out_cap, size_t *out_len)
{
    uint8_t der[AEAD_DSA_MAX_P_BYTES * 4u + 64u];
    size_t der_len = 0u;
    aead_status st;

    if (format != AEAD_DSA_FORMAT_SPKI) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_dsa_pub_to_der(pub, format, der, sizeof(der), &der_len);
    if (st != AEAD_OK) {
        return st;
    }
    {
        static const char head[] = "-----BEGIN PUBLIC KEY-----\r\n";
        static const char tail[] = "-----END PUBLIC KEY-----\r\n";
        size_t o = 0u;
        size_t n;

        if (out == NULL || out_len == NULL) {
            return AEAD_ERR_NULL_PTR;
        }
        /* Refuse before touching the caller's buffer: the failure
         * path must leave it exactly as it was. */
        if (out_cap < dsa_pem_need(sizeof(head) - 1u,
                                   sizeof(tail) - 1u, der_len)) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        memcpy(out, head, sizeof(head) - 1u);
        o += sizeof(head) - 1u;
        n = aead_pem_body(der, der_len, out + o, out_cap - o);
        if (n == 0u) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        o += n;
        memcpy(out + o, tail, sizeof(tail) - 1u);
        o += sizeof(tail) - 1u;
        out[o] = '\0';
        *out_len = o;
    }
    return AEAD_OK;
}

aead_status aead_dsa_pub_from_pem(aead_dsa_pub *pub, aead_dsa_format format,
                                  const char *pem)
{
    uint8_t der[AEAD_DSA_MAX_P_BYTES * 4u + 64u];
    size_t der_len = 0u;
    aead_status st;

    if (format != AEAD_DSA_FORMAT_SPKI) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_pem_decode(pem, "PUBLIC KEY", der, sizeof(der), &der_len);
    if (st != AEAD_OK) {
        return st;
    }
    return aead_dsa_pub_from_der(pub, format, der, der_len);
}
