/*
 * rsa_soft.c -- RSA (RFC 8017) and the shared DER / PEM codecs used by the
 * DSA implementation.
 *
 * Contents:
 *   - DER writer/reader, base64 and PEM (shared with dsa_soft.c through
 *     src/core/bn_internal.h)
 *   - hash / MGF1 helpers on top of the generic digest layer
 *   - key generation, raw primitives, PKCS #1 v1.5, OAEP, PSS
 *   - PKCS #1 / PKCS #8 / SPKI DER and PEM codecs
 *
 * Constant time: every private-key exponentiation is a fixed-iteration
 * Montgomery ladder (aead_bn_modpow_ct).  Every decryption or verification
 * failure returns AEAD_ERR_AUTH_FAILED after the same work, so the return
 * value cannot be used as a padding oracle.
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
/* DER writer                                                          */
/* ================================================================== */

static size_t der_len_octets(size_t n)
{
    if (n < 128u) {
        return 1u;
    }
    if (n <= 0xffu) {
        return 2u;
    }
    if (n <= 0xffffu) {
        return 3u;
    }
    if (n <= 0xffffffu) {
        return 4u;
    }
    return 5u;
}

static void der_put_len(aead_der *d, size_t n)
{
    if (d->err != 0) {
        return;
    }
    if (n < 128u) {
        if (d->len + 1u > d->cap) {
            d->err = -1;
            return;
        }
        d->p[d->len++] = (uint8_t)n;
    } else if (n <= 0xffu) {
        if (d->len + 2u > d->cap) {
            d->err = -1;
            return;
        }
        d->p[d->len++] = 0x81u;
        d->p[d->len++] = (uint8_t)n;
    } else if (n <= 0xffffu) {
        if (d->len + 3u > d->cap) {
            d->err = -1;
            return;
        }
        d->p[d->len++] = 0x82u;
        d->p[d->len++] = (uint8_t)(n >> 8);
        d->p[d->len++] = (uint8_t)n;
    } else if (n <= 0xffffffu) {
        if (d->len + 4u > d->cap) {
            d->err = -1;
            return;
        }
        d->p[d->len++] = 0x83u;
        d->p[d->len++] = (uint8_t)(n >> 16);
        d->p[d->len++] = (uint8_t)(n >> 8);
        d->p[d->len++] = (uint8_t)n;
    } else {
        if (d->len + 5u > d->cap) {
            d->err = -1;
            return;
        }
        d->p[d->len++] = 0x84u;
        d->p[d->len++] = (uint8_t)(n >> 24);
        d->p[d->len++] = (uint8_t)(n >> 16);
        d->p[d->len++] = (uint8_t)(n >> 8);
        d->p[d->len++] = (uint8_t)n;
    }
}

void aead_der_init(aead_der *d, uint8_t *buf, size_t cap)
{
    d->p = buf;
    d->cap = cap;
    d->len = 0u;
    d->err = 0;
}

void aead_der_u8(aead_der *d, unsigned v)
{
    if (d->err != 0) {
        return;
    }
    if (d->len + 1u > d->cap) {
        d->err = -1;
        return;
    }
    d->p[d->len++] = (uint8_t)v;
}

void aead_der_bytes(aead_der *d, const void *p, size_t n)
{
    if (d->err != 0) {
        return;
    }
    if (d->len + n > d->cap) {
        d->err = -1;
        return;
    }
    if (n != 0u) {
        memcpy(d->p + d->len, p, n);
    }
    d->len += n;
}

size_t aead_der_mark(const aead_der *d)
{
    return d->len;
}

void aead_der_wrap(aead_der *d, size_t mark, unsigned tag)
{
    size_t content;
    size_t hl;
    size_t hdr;

    if (d->err != 0) {
        return;
    }
    content = d->len - mark;
    hl = der_len_octets(content);
    hdr = 1u + hl;
    if (d->len + hdr > d->cap) {
        d->err = -1;
        return;
    }
    memmove(d->p + mark + hdr, d->p + mark, content);
    d->p[mark] = (uint8_t)tag;
    {
        aead_der tmp;

        tmp.p = d->p;
        tmp.cap = d->cap;
        tmp.len = mark + 1u;
        tmp.err = 0;
        der_put_len(&tmp, content);
    }
    d->len += hdr;
}

void aead_der_tlv(aead_der *d, unsigned tag, const void *content, size_t n)
{
    aead_der_u8(d, tag);
    der_put_len(d, n);
    aead_der_bytes(d, content, n);
}

void aead_der_int(aead_der *d, const uint8_t *be, size_t len)
{
    size_t skip = 0u;
    size_t n;
    uint8_t tmp[AEAD_RSA_MAX_BYTES + 1u];

    while (skip + 1u < len && be[skip] == 0u) {
        skip++;
    }
    if (len - skip > sizeof(tmp) - 1u) {
        d->err = -1;
        return;
    }
    n = len - skip;
    if (n == 0u) {
        tmp[0] = 0u;
        n = 1u;
        aead_der_tlv(d, 0x02u, tmp, n);
        return;
    }
    if ((be[skip] & 0x80u) != 0u) {
        tmp[0] = 0u;
        memcpy(tmp + 1, be + skip, n);
        n++;
    } else {
        memcpy(tmp, be + skip, n);
    }
    aead_der_tlv(d, 0x02u, tmp, n);
}

/* ================================================================== */
/* DER reader                                                          */
/* ================================================================== */

void aead_der_rd_init(aead_der_rd *r, const uint8_t *p, size_t len)
{
    r->p = p;
    r->len = len;
    r->pos = 0u;
    r->err = 0;
}

int aead_der_rd_tlv(aead_der_rd *r, unsigned *tag, const uint8_t **content,
                    size_t *clen)
{
    size_t len;
    unsigned t;
    unsigned first;

    if (r->err != 0 || r->pos >= r->len) {
        r->err = -1;
        return -1;
    }
    t = r->p[r->pos++];
    if ((t & 0x1fu) == 0x1fu) {
        r->err = -1; /* high-tag-number form is never used here */
        return -1;
    }
    if (r->pos >= r->len) {
        r->err = -1;
        return -1;
    }
    first = r->p[r->pos++];
    if ((first & 0x80u) == 0u) {
        len = first;
    } else {
        unsigned k = first & 0x7fu;
        unsigned i;

        if (k == 0u || k > 4u || r->pos + k > r->len) {
            r->err = -1;
            return -1;
        }
        len = 0u;
        for (i = 0u; i < k; i++) {
            len = (len << 8) | r->p[r->pos++];
        }
        if (len < 128u) {
            r->err = -1; /* non-minimal length */
            return -1;
        }
    }
    if (r->pos + len > r->len) {
        r->err = -1;
        return -1;
    }
    *tag = t;
    *content = r->p + r->pos;
    *clen = len;
    r->pos += len;
    return 0;
}

int aead_der_rd_peek(const aead_der_rd *r)
{
    if (r->err != 0 || r->pos >= r->len) {
        return -1;
    }
    return (int)r->p[r->pos];
}

int aead_der_rd_uint(const uint8_t *content, size_t clen, uint8_t *out,
                     size_t out_len)
{
    size_t skip = 0u;

    if (clen == 0u) {
        return -1;
    }
    if ((content[0] & 0x80u) != 0u) {
        return -1; /* negative */
    }
    while (skip < clen && content[skip] == 0u) {
        skip++;
    }
    if (clen - skip > out_len) {
        return -1;
    }
    memset(out, 0, out_len);
    if (clen > skip) {
        memcpy(out + (out_len - (clen - skip)), content + skip, clen - skip);
    }
    return 0;
}

/* ================================================================== */
/* Base64 and PEM                                                      */
/* ================================================================== */

static const char b64_alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

size_t aead_b64_encode(const uint8_t *in, size_t len, char *out, size_t cap)
{
    size_t i = 0u;
    size_t o = 0u;

    while (i + 3u <= len) {
        uint32_t v = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8)
                   | (uint32_t)in[i + 2];

        if (o + 4u >= cap) {
            return 0u;
        }
        out[o++] = b64_alphabet[(v >> 18) & 0x3fu];
        out[o++] = b64_alphabet[(v >> 12) & 0x3fu];
        out[o++] = b64_alphabet[(v >> 6) & 0x3fu];
        out[o++] = b64_alphabet[v & 0x3fu];
        i += 3u;
    }
    if (i < len) {
        uint32_t v = (uint32_t)in[i] << 16;

        if (i + 1u < len) {
            v |= (uint32_t)in[i + 1u] << 8;
        }
        if (o + 4u >= cap) {
            return 0u;
        }
        out[o++] = b64_alphabet[(v >> 18) & 0x3fu];
        out[o++] = b64_alphabet[(v >> 12) & 0x3fu];
        out[o++] = (i + 1u < len) ? b64_alphabet[(v >> 6) & 0x3fu] : '=';
        out[o++] = '=';
    }
    if (o >= cap) {
        return 0u;
    }
    out[o] = '\0';
    return o;
}

static int b64_value(int c)
{
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    if (c == '+') {
        return 62;
    }
    if (c == '/') {
        return 63;
    }
    return -1;
}

static int b64_decode_n(const char *in, size_t in_len, uint8_t *out,
                        size_t cap, size_t *out_len)
{
    uint32_t acc = 0u;
    unsigned nbits = 0u;
    size_t o = 0u;
    int pad = 0;
    size_t i;

    for (i = 0u; i < in_len && in[i] != '\0'; i++) {
        int c = (unsigned char)in[i];
        int v;

        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        if (c == '=') {
            pad++;
            continue;
        }
        if (pad != 0) {
            return -1; /* data after padding */
        }
        v = b64_value(c);
        if (v < 0) {
            return -1;
        }
        acc = (acc << 6) | (uint32_t)v;
        nbits += 6u;
        if (nbits >= 8u) {
            nbits -= 8u;
            if (o >= cap) {
                return -1;
            }
            out[o++] = (uint8_t)((acc >> nbits) & 0xffu);
        }
    }
    if (pad > 2) {
        return -1;
    }
    /* Two '=' leave 4 spare bits, one '=' leaves 2, none leaves 0. */
    if ((pad == 0 && nbits != 0u) || (pad == 1 && nbits != 2u) ||
        (pad == 2 && nbits != 4u)) {
        return -1;
    }
    if (pad != 0 && (acc & ((1u << nbits) - 1u)) != 0u) {
        return -1;
    }
    *out_len = o;
    return 0;
}

int aead_b64_decode(const char *in, uint8_t *out, size_t cap, size_t *out_len)
{
    return b64_decode_n(in, strlen(in), out, cap, out_len);
}

size_t aead_pem_body(const uint8_t *der, size_t der_len, char *out,
                     size_t cap)
{
    size_t need = ((der_len + 2u) / 3u) * 4u;
    size_t lines = (need + 63u) / 64u;
    /* Every line ends with CRLF, including a short last one, and the caller
     * gets a NUL-terminated body, so both lines and the terminator count. */
    size_t total = need + lines * 2u + 1u;
    size_t o = 0u;
    size_t i = 0u;
    size_t col = 0u;

    if (cap < total) {
        return 0u;
    }
    /*
     * Encode with CRLF every 64 base64 columns.
     *
     * The column counter must be tracked separately from the output offset:
     * counting `o % 66` conflated the two CRLF bytes with data and emitted
     * lines of 65 characters after the first wrap.  OpenSSL (and RFC 7468)
     * require exactly 64, and a 65-column body is not readable by stricter
     * decoders even though OpenSSL itself tolerates it.
     */
    while (i + 3u <= der_len) {
        uint32_t v = ((uint32_t)der[i] << 16) | ((uint32_t)der[i + 1] << 8)
                   | (uint32_t)der[i + 2];

        out[o++] = b64_alphabet[(v >> 18) & 0x3fu];
        out[o++] = b64_alphabet[(v >> 12) & 0x3fu];
        out[o++] = b64_alphabet[(v >> 6) & 0x3fu];
        out[o++] = b64_alphabet[v & 0x3fu];
        col += 4u;
        i += 3u;
        if (col == 64u) {
            out[o++] = '\r';
            out[o++] = '\n';
            col = 0u;
        }
    }
    if (i < der_len) {
        uint32_t v = (uint32_t)der[i] << 16;

        if (i + 1u < der_len) {
            v |= (uint32_t)der[i + 1u] << 8;
        }
        out[o++] = b64_alphabet[(v >> 18) & 0x3fu];
        out[o++] = b64_alphabet[(v >> 12) & 0x3fu];
        out[o++] = (i + 1u < der_len) ? b64_alphabet[(v >> 6) & 0x3fu] : '=';
        out[o++] = '=';
        col += 4u;
        if (col == 64u) {
            out[o++] = '\r';
            out[o++] = '\n';
            col = 0u;
        }
    }
    if (col != 0u || o == 0u) {
        out[o++] = '\r';
        out[o++] = '\n';
    }
    out[o] = '\0';
    return o;
}

/* Locate "-----BEGIN <label>-----" and the matching END line.  Returns the
 * label length (0 on failure) and sets the body span. */
static int pem_find(const char *pem, const char **label, size_t *label_len,
                    const char **body, size_t *body_len)
{
    const char *b;
    const char *e;
    const char *p;

    b = strstr(pem, "-----BEGIN ");
    if (b == NULL) {
        return 0;
    }
    b += 11;
    e = strstr(b, "-----");
    if (e == NULL) {
        return 0;
    }
    *label = b;
    *label_len = (size_t)(e - b);
    p = e + 5;
    if (*p == '\r') {
        p++;
    }
    if (*p == '\n') {
        p++;
    }
    *body = p;
    e = strstr(p, "-----END ");
    if (e == NULL) {
        return 0;
    }
    *body_len = (size_t)(e - p);
    return 1;
}

aead_status aead_pem_decode(const char *pem, const char *want, uint8_t *out,
                            size_t cap, size_t *out_len)
{
    const char *label;
    size_t label_len = 0u;
    const char *body;
    size_t body_len = 0u;

    if (pem == NULL || out == NULL || out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!pem_find(pem, &label, &label_len, &body, &body_len)) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (label_len != strlen(want) || memcmp(label, want, label_len) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (b64_decode_n(body, body_len, out, cap, out_len) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    return AEAD_OK;
}

static aead_status pem_encode(const char *label, const uint8_t *der,
                              size_t der_len, char *out, size_t cap,
                              size_t *out_len)
{
    size_t o = 0u;
    size_t n;
    size_t need;

    if (out == NULL || out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    /* Exact upper bound: the two armour lines, one CRLF per 64-column body
     * line (the body itself ends every line with CRLF, including a short last
     * one), and the NUL terminator the header promises. */
    need = strlen(label) * 2u + 34u + ((der_len + 2u) / 3u) * 4u
         + ((((der_len + 2u) / 3u) * 4u + 63u) / 64u) * 2u + 1u;
    if (cap < need) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    memcpy(out + o, "-----BEGIN ", 11u);
    o += 11u;
    memcpy(out + o, label, strlen(label));
    o += strlen(label);
    memcpy(out + o, "-----\r\n", 7u);
    o += 7u;
    n = aead_pem_body(der, der_len, out + o, cap - o);
    if (n == 0u) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    o += n;
    memcpy(out + o, "-----END ", 9u);
    o += 9u;
    memcpy(out + o, label, strlen(label));
    o += strlen(label);
    memcpy(out + o, "-----\r\n", 7u);
    o += 7u;
    out[o] = '\0';
    *out_len = o;
    return AEAD_OK;
}

/* ================================================================== */
/* Hash and MGF1                                                       */
/* ================================================================== */

size_t aead_hash_bytes(aead_hash_alg alg)
{
    switch (alg) {
    case AEAD_HASH_SHA1:   return 20u;
    case AEAD_HASH_SHA224: return 28u;
    case AEAD_HASH_SHA256: return 32u;
    case AEAD_HASH_SHA384: return 48u;
    case AEAD_HASH_SHA512: return 64u;
    default:               return 0u;
    }
}

static aead_digest_alg digest_of(aead_hash_alg alg)
{
    switch (alg) {
    case AEAD_HASH_SHA1:   return AEAD_DIGEST_SHA1;
    case AEAD_HASH_SHA224: return AEAD_DIGEST_SHA224;
    case AEAD_HASH_SHA256: return AEAD_DIGEST_SHA256;
    case AEAD_HASH_SHA384: return AEAD_DIGEST_SHA384;
    case AEAD_HASH_SHA512: return AEAD_DIGEST_SHA512;
    default:               return AEAD_DIGEST_NONE;
    }
}

static aead_status hash_oneshot(aead_hash_alg alg, const uint8_t *data,
                                size_t len, uint8_t *out)
{
    size_t out_len = 0u;
    aead_digest_alg d = digest_of(alg);

    if (d == AEAD_DIGEST_NONE) {
        return AEAD_ERR_INVALID_ARG;
    }
    return aead_digest(d, data, len, out, aead_hash_bytes(alg), &out_len);
}

static aead_status mgf1(aead_hash_alg alg, const uint8_t *seed,
                        size_t seed_len, uint8_t *out, size_t out_len)
{
    uint8_t counter[4];
    uint8_t digest[64];
    size_t hlen = aead_hash_bytes(alg);
    size_t done = 0u;
    uint32_t c = 0u;
    aead_digest_ctx ctx;
    aead_status st;

    if (hlen == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    while (done < out_len) {
        size_t take;
        size_t dlen = 0u;

        counter[0] = (uint8_t)(c >> 24);
        counter[1] = (uint8_t)(c >> 16);
        counter[2] = (uint8_t)(c >> 8);
        counter[3] = (uint8_t)c;
        st = aead_digest_init(&ctx, digest_of(alg));
        if (st != AEAD_OK) {
            return st;
        }
        (void)aead_digest_update(&ctx, seed, seed_len);
        (void)aead_digest_update(&ctx, counter, 4u);
        st = aead_digest_final(&ctx, digest, sizeof(digest), &dlen);
        aead_digest_clear(&ctx);
        if (st != AEAD_OK) {
            return st;
        }
        take = out_len - done < hlen ? out_len - done : hlen;
        memcpy(out + done, digest, take);
        done += take;
        c++;
    }
    return AEAD_OK;
}

/* ================================================================== */
/* Constant-time byte helpers                                          */
/* ================================================================== */

static uint8_t ct_mask(uint32_t bit)
{
    return (uint8_t)(0u - (bit & 1u));
}

static uint32_t ct_is_zero_u32(uint32_t v)
{
    return ((v | (0u - v)) >> 31) ^ 1u;
}

static uint8_t ct_eq_u8(uint8_t a, uint8_t b)
{
    return ct_mask(ct_is_zero_u32((uint32_t)a ^ (uint32_t)b));
}

/* ================================================================== */
/* Big-integer helpers local to RSA                                    */
/* ================================================================== */

static uint32_t pub_k(const aead_rsa_pub *pub)
{
    return (pub->bits + 7u) / 8u;
}

static void bn_from_pub_n(aead_bn *n, const aead_rsa_pub *pub)
{
    /* The arrays are fixed width and left padded with zeros, so the value is
     * always parsed from the whole array; `bits` only bounds the output. */
    aead_bn_from_be(n, pub->n, AEAD_RSA_MAX_BYTES);
}

/* r = a^-1 mod m for arbitrary odd m (variable time; key generation only). */
static int bn_modinv_general(aead_bn *r, const aead_bn *a, const aead_bn *m)
{
    aead_bn u0;
    aead_bn u1;
    aead_bn x;
    aead_bn y;
    aead_bn dq;
    aead_bn dr;
    aead_bn t1;
    aead_bn t2;
    uint32_t guard = 0u;

    aead_bn_zero(&u0);
    aead_bn_set_u64(&u1, 1u);
    aead_bn_copy(&x, m);
    aead_bn_mod(&y, a, m);
    while (!aead_bn_is_zero(&y) && guard < 4u * AEAD_BN_LIMBS * 64u) {
        aead_bn_divmod(&dq, &dr, &x, &y);
        aead_bn_copy(&x, &y);
        aead_bn_copy(&y, &dr);
        aead_bn_mul(&t1, &dq, &u1);
        aead_bn_mod(&t1, &t1, m);
        if (aead_bn_cmp(&u0, &t1) >= 0) {
            (void)aead_bn_sub(&t2, &u0, &t1);
        } else {
            aead_bn sum;

            (void)aead_bn_add(&sum, &u0, m);
            (void)aead_bn_sub(&t2, &sum, &t1);
        }
        aead_bn_copy(&u0, &u1);
        aead_bn_copy(&u1, &t2);
        guard++;
    }
    if (!aead_bn_is_one(&x)) {
        return -1;
    }
    aead_bn_copy(r, &u0);
    return 0;
}

/* ================================================================== */
/* RNG hook                                                            */
/* ================================================================== */

static aead_pubkey_rng_fn g_rng = NULL;

void aead_pubkey_set_rng(aead_pubkey_rng_fn fn)
{
    g_rng = fn;
    aead_bn_set_rng(fn);
}

static aead_status random_bytes(uint8_t *out, size_t len)
{
    if (g_rng != NULL) {
        return g_rng(out, len);
    }
    if (aead_bn_random(out, len) != 0) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    return AEAD_OK;
}

/* ================================================================== */
/* RSA key generation                                                  */
/* ================================================================== */

aead_status aead_rsa_keygen(unsigned bits, unsigned rounds,
                            aead_rsa_priv *priv)
{
    aead_bn p;
    aead_bn q;
    aead_bn n;
    aead_bn e;
    aead_bn pm1;
    aead_bn qm1;
    aead_bn phi;
    aead_bn d;
    aead_bn dp;
    aead_bn dq;
    aead_bn qinv;
    aead_bn tmp;
    aead_bn one;
    uint32_t half;
    unsigned attempt = 0u;
    unsigned mr = rounds == 0u ? 64u : rounds;

    if (priv == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(priv, 0, sizeof(*priv));
    if (bits != 2048u && bits != 3072u && bits != 4096u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (mr < 32u) {
        return AEAD_ERR_INVALID_ARG;
    }
    half = bits / 2u;
    aead_bn_set_u64(&e, 65537u);
    aead_bn_set_u64(&one, 1u);

    for (attempt = 0u; attempt < 100u; attempt++) {
        if (aead_bn_gen_prime(&p, half, mr) != 0) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (aead_bn_gen_prime(&q, half, mr) != 0) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (aead_bn_cmp(&p, &q) == 0) {
            continue;
        }
        /*
         * RFC 8017 A.1.2 stores the primes with p > q.  The CRT
         * reconstruction in rsadp_core() computes t = m1 + p - m2 when
         * m1 < m2 and ignores the borrow of aead_bn_sub(); that is only
         * correct while m2 <= m1 + p, which holds for every m1, m2 exactly
         * when p >= q.  A key with q > p therefore passes priv_check and
         * then fails every decryption with AEAD_ERR_INTERNAL.  Swapping the
         * two primes (and the derived dp/dq/qinv) is free here: n, phi and
         * the public exponent are unchanged.
         */
        if (aead_bn_cmp(&q, &p) > 0) {
            aead_bn sw;

            aead_bn_copy(&sw, &p);
            aead_bn_copy(&p, &q);
            aead_bn_copy(&q, &sw);
        }
        aead_bn_mul(&n, &p, &q);
        if (aead_bn_bits(&n) != bits) {
            continue;
        }
        /* gcd(e, p-1) = gcd(e, q-1) = 1 */
        (void)aead_bn_sub(&pm1, &p, &one);
        (void)aead_bn_sub(&qm1, &q, &one);
        if (aead_bn_mod_u64_small(&pm1, 65537u) == 0u ||
            aead_bn_mod_u64_small(&qm1, 65537u) == 0u) {
            continue;
        }
        aead_bn_mul(&phi, &pm1, &qm1);
        if (bn_modinv_general(&d, &e, &phi) != 0) {
            continue;
        }
        aead_bn_mod(&dp, &d, &pm1);
        aead_bn_mod(&dq, &d, &qm1);
        aead_bn_modinv_prime(&qinv, &q, &p);
        aead_bn_mul(&tmp, &qinv, &q);
        aead_bn_mod(&tmp, &tmp, &p);
        if (!aead_bn_is_one(&tmp)) {
            continue;
        }
        break;
    }
    if (attempt >= 100u) {
        return AEAD_ERR_INTERNAL;
    }

    priv->pub.bits = bits;
    priv->pub.reserved = 0u;
    memset(priv->pub.n, 0, sizeof(priv->pub.n));
    memset(priv->pub.e, 0, sizeof(priv->pub.e));
    (void)aead_bn_to_be_fixed(priv->pub.n, AEAD_RSA_MAX_BYTES, &n);
    priv->pub.e[AEAD_RSA_MAX_BYTES - 3u] = 0x01u;
    priv->pub.e[AEAD_RSA_MAX_BYTES - 1u] = 0x01u;
    (void)aead_bn_to_be_fixed(priv->d, AEAD_RSA_MAX_BYTES, &d);
    (void)aead_bn_to_be_fixed(priv->p, AEAD_RSA_MAX_PRIME_BYTES, &p);
    (void)aead_bn_to_be_fixed(priv->q, AEAD_RSA_MAX_PRIME_BYTES, &q);
    (void)aead_bn_to_be_fixed(priv->dp, AEAD_RSA_MAX_PRIME_BYTES, &dp);
    (void)aead_bn_to_be_fixed(priv->dq, AEAD_RSA_MAX_PRIME_BYTES, &dq);
    (void)aead_bn_to_be_fixed(priv->qinv, AEAD_RSA_MAX_PRIME_BYTES, &qinv);

    aead_secure_zero(&p, sizeof(p));
    aead_secure_zero(&q, sizeof(q));
    aead_secure_zero(&d, sizeof(d));
    aead_secure_zero(&phi, sizeof(phi));
    return aead_rsa_priv_check(priv);
}

aead_status aead_rsa_pub_from_priv(aead_rsa_pub *pub,
                                   const aead_rsa_priv *priv)
{
    if (pub == NULL || priv == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memcpy(pub, &priv->pub, sizeof(*pub));
    return AEAD_OK;
}

aead_status aead_rsa_priv_check(const aead_rsa_priv *priv)
{
    aead_bn n;
    aead_bn e;
    aead_bn d;
    aead_bn p;
    aead_bn q;
    aead_bn pm1;
    aead_bn qm1;
    aead_bn dp;
    aead_bn dq;
    aead_bn qinv;
    aead_bn t;
    aead_bn one;
    aead_bn phi;

    if (priv == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (priv->pub.bits < 512u || priv->pub.bits > AEAD_RSA_MAX_BITS) {
        return AEAD_ERR_INVALID_ARG;
    }
    bn_from_pub_n(&n, &priv->pub);
    aead_bn_from_be(&e, priv->pub.e, AEAD_RSA_MAX_BYTES);
    aead_bn_from_be(&d, priv->d, AEAD_RSA_MAX_BYTES);
    aead_bn_from_be(&p, priv->p, AEAD_RSA_MAX_PRIME_BYTES);
    aead_bn_from_be(&q, priv->q, AEAD_RSA_MAX_PRIME_BYTES);
    aead_bn_from_be(&dp, priv->dp, AEAD_RSA_MAX_PRIME_BYTES);
    aead_bn_from_be(&dq, priv->dq, AEAD_RSA_MAX_PRIME_BYTES);
    aead_bn_from_be(&qinv, priv->qinv, AEAD_RSA_MAX_PRIME_BYTES);
    aead_bn_set_u64(&one, 1u);

    aead_bn_mul(&t, &p, &q);
    if (aead_bn_cmp(&t, &n) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    (void)aead_bn_sub(&pm1, &p, &one);
    (void)aead_bn_sub(&qm1, &q, &one);
    /*
     * RFC 8017 A.1.2 defines d = e^-1 mod lambda(n) with
     * lambda(n) = lcm(p-1, q-1), not mod phi(n) = (p-1)(q-1).  Both p-1 and
     * q-1 are even for odd primes, so gcd(p-1, q-1) >= 2 and the two moduli
     * differ: checking modulo phi rejects roughly half of the keys produced
     * by other implementations (OpenSSL among them) although every RFC 8017
     * invariant holds.  By CRT, e*d = 1 mod lambda(n) is exactly
     * "e*d = 1 mod (p-1) and e*d = 1 mod (q-1)", which needs no lcm.
     */
    aead_bn_mul(&t, &e, &d);
    aead_bn_mod(&phi, &t, &pm1);
    if (!aead_bn_is_one(&phi)) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_mod(&phi, &t, &qm1);
    if (!aead_bn_is_one(&phi)) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_mod(&t, &d, &pm1);
    if (aead_bn_cmp(&t, &dp) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_mod(&t, &d, &qm1);
    if (aead_bn_cmp(&t, &dq) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_mul(&t, &qinv, &q);
    aead_bn_mod(&t, &t, &p);
    if (!aead_bn_is_one(&t)) {
        return AEAD_ERR_INVALID_ARG;
    }
    return AEAD_OK;
}

/* ================================================================== */
/* Raw primitives                                                      */
/* ================================================================== */

static aead_status rsavp1_core(const aead_rsa_pub *pub, const aead_bn *m,
                               aead_bn *out)
{
    aead_bn n;
    aead_bn e;
    aead_bn_mont mc;

    bn_from_pub_n(&n, pub);
    aead_bn_from_be(&e, pub->e, AEAD_RSA_MAX_BYTES);
    if (aead_bn_cmp(m, &n) >= 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_bn_mont_init(&mc, &n) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_modpow_pub(out, m, &e, &mc);
    return AEAD_OK;
}

static aead_status rsadp_core(const aead_rsa_priv *priv, const aead_bn *c,
                              aead_bn *out)
{
    aead_bn n;
    aead_bn p;
    aead_bn q;
    aead_bn dp;
    aead_bn dq;
    aead_bn qinv;
    aead_bn cp;
    aead_bn cq;
    aead_bn m1;
    aead_bn m2;
    aead_bn h;
    aead_bn t;
    aead_bn chk;
    aead_bn_mont mcp;
    aead_bn_mont mcq;
    aead_status st;

    bn_from_pub_n(&n, &priv->pub);
    if (aead_bn_cmp(c, &n) >= 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_from_be(&p, priv->p, AEAD_RSA_MAX_PRIME_BYTES);
    aead_bn_from_be(&q, priv->q, AEAD_RSA_MAX_PRIME_BYTES);
    aead_bn_from_be(&dp, priv->dp, AEAD_RSA_MAX_PRIME_BYTES);
    aead_bn_from_be(&dq, priv->dq, AEAD_RSA_MAX_PRIME_BYTES);
    aead_bn_from_be(&qinv, priv->qinv, AEAD_RSA_MAX_PRIME_BYTES);
    if (aead_bn_mont_init(&mcp, &p) != 0 ||
        aead_bn_mont_init(&mcq, &q) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_mod(&cp, c, &p);
    aead_bn_mod(&cq, c, &q);
    aead_bn_modpow_ct(&m1, &cp, &dp, aead_bn_bits(&p), &mcp);
    aead_bn_modpow_ct(&m2, &cq, &dq, aead_bn_bits(&q), &mcq);

    /* h = qinv * (m1 - m2) mod p.  m1 < p and m2 < q, so the difference is
     * reduced modulo p: add p once and subtract, which is non-negative
     * whenever p >= q. */
    if (aead_bn_cmp(&m1, &m2) >= 0) {
        (void)aead_bn_sub(&t, &m1, &m2);
    } else {
        (void)aead_bn_add(&t, &m1, &p);
        (void)aead_bn_sub(&t, &t, &m2);
    }
    {
        aead_bn tm;
        aead_bn qm;
        aead_bn hm;

        aead_bn_mont_to(&tm, &t, &mcp);
        aead_bn_mont_to(&qm, &qinv, &mcp);
        aead_bn_mont_mul(&hm, &tm, &qm, &mcp);
        aead_bn_mont_from(&h, &hm, &mcp);
    }
    /* m = m2 + h*q */
    aead_bn_mul(&t, &h, &q);
    (void)aead_bn_add(out, &m2, &t);

    /* Fault check with the public exponent. */
    st = rsavp1_core(&priv->pub, out, &chk);
    if (st != AEAD_OK || aead_bn_cmp(&chk, c) != 0) {
        aead_bn_zero(out);
        return AEAD_ERR_INTERNAL;
    }
    aead_secure_zero(&dp, sizeof(dp));
    aead_secure_zero(&dq, sizeof(dq));
    aead_secure_zero(&m1, sizeof(m1));
    aead_secure_zero(&m2, sizeof(m2));
    aead_secure_zero(&h, sizeof(h));
    return AEAD_OK;
}

static aead_status raw_out(aead_bn *v, uint8_t *out, size_t out_cap,
                           size_t *out_len, uint32_t k)
{
    if (out_cap < k) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (aead_bn_to_be_fixed(out, k, v) != 0) {
        return AEAD_ERR_INTERNAL;
    }
    if (out_len != NULL) {
        *out_len = k;
    }
    return AEAD_OK;
}

static aead_status raw_in(aead_bn *v, const uint8_t *in, size_t in_len,
                          uint32_t k)
{
    if (in_len != k) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_from_be(v, in, in_len);
    return AEAD_OK;
}

aead_status aead_rsa_rsaep(const aead_rsa_pub *pub, const uint8_t *in,
                           size_t in_len, uint8_t *out, size_t out_cap,
                           size_t *out_len)
{
    aead_bn m;
    aead_bn c;
    aead_status st;
    uint32_t k;

    if (pub == NULL || in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (pub->bits < 512u || pub->bits > AEAD_RSA_MAX_BITS) {
        return AEAD_ERR_INVALID_ARG;
    }
    k = pub_k(pub);
    st = raw_in(&m, in, in_len, k);
    if (st != AEAD_OK) {
        return st;
    }
    st = rsavp1_core(pub, &m, &c);
    if (st != AEAD_OK) {
        return st;
    }
    return raw_out(&c, out, out_cap, out_len, k);
}

aead_status aead_rsa_rsadp(const aead_rsa_priv *priv, const uint8_t *in,
                           size_t in_len, uint8_t *out, size_t out_cap,
                           size_t *out_len)
{
    aead_bn c;
    aead_bn m;
    aead_status st;
    uint32_t k;

    if (priv == NULL || in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    k = pub_k(&priv->pub);
    st = raw_in(&c, in, in_len, k);
    if (st != AEAD_OK) {
        return st;
    }
    st = rsadp_core(priv, &c, &m);
    if (st != AEAD_OK) {
        return st;
    }
    return raw_out(&m, out, out_cap, out_len, k);
}

aead_status aead_rsa_rsasp1(const aead_rsa_priv *priv, const uint8_t *in,
                            size_t in_len, uint8_t *out, size_t out_cap,
                            size_t *out_len)
{
    return aead_rsa_rsadp(priv, in, in_len, out, out_cap, out_len);
}

aead_status aead_rsa_rsavp1(const aead_rsa_pub *pub, const uint8_t *in,
                            size_t in_len, uint8_t *out, size_t out_cap,
                            size_t *out_len)
{
    return aead_rsa_rsaep(pub, in, in_len, out, out_cap, out_len);
}

/* ================================================================== */
/* RSAES-PKCS1-v1_5                                                    */
/* ================================================================== */

static aead_status v15_pad(const aead_rsa_pub *pub, const uint8_t *msg,
                           size_t msg_len, const uint8_t *seed,
                           size_t seed_len, uint8_t *em, uint32_t k)
{
    size_t ps_len;
    size_t i;

    if (msg_len > (size_t)k) {
        return AEAD_ERR_INVALID_ARG;
    }
    if ((size_t)k < msg_len + 11u) {
        return AEAD_ERR_INVALID_ARG;
    }
    ps_len = (size_t)k - msg_len - 3u;
    em[0] = 0x00u;
    em[1] = 0x02u;
    if (seed != NULL) {
        if (seed_len != ps_len) {
            return AEAD_ERR_INVALID_ARG;
        }
        for (i = 0u; i < ps_len; i++) {
            if (seed[i] == 0u) {
                return AEAD_ERR_INVALID_ARG;
            }
            em[2u + i] = seed[i];
        }
    } else {
        size_t done = 0u;

        while (done < ps_len) {
            uint8_t buf[64];
            size_t want = ps_len - done < sizeof(buf) ? ps_len - done
                                                      : sizeof(buf);
            size_t j;
            aead_status st = random_bytes(buf, want);

            if (st != AEAD_OK) {
                return st;
            }
            for (j = 0u; j < want; j++) {
                if (buf[j] != 0u) {
                    em[2u + done] = buf[j];
                    done++;
                }
            }
        }
    }
    em[2u + ps_len] = 0x00u;
    memcpy(em + 3u + ps_len, msg, msg_len);
    (void)pub;
    return AEAD_OK;
}

static aead_status v15_encrypt_common(const aead_rsa_pub *pub,
                                      const uint8_t *msg, size_t msg_len,
                                      const uint8_t *seed, size_t seed_len,
                                      uint8_t *out, size_t out_cap,
                                      size_t *out_len)
{
    uint8_t em[AEAD_RSA_MAX_BYTES];
    aead_bn m;
    aead_bn c;
    aead_status st;
    uint32_t k;

    if (pub == NULL || msg == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (pub->bits < 512u || pub->bits > AEAD_RSA_MAX_BITS) {
        return AEAD_ERR_INVALID_ARG;
    }
    k = pub_k(pub);
    st = v15_pad(pub, msg, msg_len, seed, seed_len, em, k);
    if (st != AEAD_OK) {
        return st;
    }
    aead_bn_from_be(&m, em, k);
    st = rsavp1_core(pub, &m, &c);
    if (st == AEAD_OK) {
        st = raw_out(&c, out, out_cap, out_len, k);
    }
    aead_secure_zero(em, sizeof(em));
    return st;
}

aead_status aead_rsa_v15_encrypt(const aead_rsa_pub *pub, const uint8_t *msg,
                                 size_t msg_len, uint8_t *out, size_t out_cap,
                                 size_t *out_len)
{
    return v15_encrypt_common(pub, msg, msg_len, NULL, 0u, out, out_cap,
                              out_len);
}

aead_status aead_rsa_v15_encrypt_seed(const aead_rsa_pub *pub,
                                      const uint8_t *msg, size_t msg_len,
                                      const uint8_t *seed, size_t seed_len,
                                      uint8_t *out, size_t out_cap,
                                      size_t *out_len)
{
    if (seed == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    return v15_encrypt_common(pub, msg, msg_len, seed, seed_len, out, out_cap,
                              out_len);
}

static aead_status v15_decrypt_common(const aead_rsa_priv *priv,
                                      const uint8_t *ct, size_t ct_len,
                                      uint8_t *out, size_t out_cap,
                                      size_t *out_len)
{
    uint8_t em[AEAD_RSA_MAX_BYTES];
    aead_bn c;
    aead_bn m;
    aead_status st;
    uint32_t k;
    size_t i;
    uint32_t seen = 0u;
    uint32_t sep = 0u;
    uint32_t nz = 0u;
    uint32_t good;
    size_t mlen;

    if (priv == NULL || ct == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    k = pub_k(&priv->pub);
    if (ct_len != (size_t)k) {
        aead_secure_zero(out, out_cap);
        return AEAD_ERR_AUTH_FAILED;
    }
    st = raw_in(&c, ct, ct_len, k);
    if (st != AEAD_OK) {
        aead_secure_zero(out, out_cap);
        return AEAD_ERR_AUTH_FAILED;
    }
    st = rsadp_core(priv, &c, &m);
    if (st != AEAD_OK) {
        aead_secure_zero(out, out_cap);
        return AEAD_ERR_AUTH_FAILED;
    }
    if (aead_bn_to_be_fixed(em, k, &m) != 0) {
        aead_secure_zero(out, out_cap);
        return AEAD_ERR_AUTH_FAILED;
    }
    good = (uint32_t)(ct_eq_u8(em[0], 0x00u) & ct_eq_u8(em[1], 0x02u)) & 1u;
    /* The padding string is every byte before the first 0x00; the scheme
     * requires at least 8 of them and requires every one to be non-zero,
     * which is automatic when the separator is the first zero byte. */
    for (i = 2u; i < (size_t)k; i++) {
        uint8_t iszero = ct_eq_u8(em[i], 0x00u);
        uint8_t first = (uint8_t)(~ct_mask(seen) & iszero);

        if (first != 0u) {
            sep = (uint32_t)i;
        }
        seen |= (uint32_t)(iszero & 1u);
    }
    good &= seen;
    good &= (sep >= 10u) ? 1u : 0u;
    (void)nz;
    mlen = good != 0u ? (size_t)k - (size_t)sep - 1u : 0u;
    if (good == 0u || mlen > out_cap) {
        aead_secure_zero(em, sizeof(em));
        aead_secure_zero(out, out_cap);
        if (good != 0u) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        return AEAD_ERR_AUTH_FAILED;
    }
    memcpy(out, em + sep + 1u, mlen);
    if (out_len != NULL) {
        *out_len = mlen;
    }
    aead_secure_zero(em, sizeof(em));
    return AEAD_OK;
}

aead_status aead_rsa_v15_decrypt(const aead_rsa_priv *priv, const uint8_t *ct,
                                 size_t ct_len, uint8_t *out, size_t out_cap,
                                 size_t *out_len)
{
    return v15_decrypt_common(priv, ct, ct_len, out, out_cap, out_len);
}

/* ================================================================== */
/* RSAES-OAEP                                                          */
/* ================================================================== */

static int oaep_hash_ok(aead_hash_alg hash)
{
    return hash == AEAD_HASH_SHA1 || hash == AEAD_HASH_SHA256;
}

static aead_status oaep_encrypt_common(const aead_rsa_pub *pub,
                                       aead_hash_alg hash,
                                       const uint8_t *label, size_t label_len,
                                       const uint8_t *msg, size_t msg_len,
                                       const uint8_t *seed,
                                       uint8_t *out, size_t out_cap,
                                       size_t *out_len)
{
    uint8_t em[AEAD_RSA_MAX_BYTES];
    uint8_t lhash[64];
    uint8_t db[AEAD_RSA_MAX_BYTES];
    uint8_t dbmask[AEAD_RSA_MAX_BYTES];
    uint8_t seedmask[64];
    uint8_t seedbuf[64];
    aead_bn m;
    aead_bn c;
    aead_status st;
    size_t hlen = aead_hash_bytes(hash);
    uint32_t k;
    size_t dblen;
    size_t i;

    if (pub == NULL || msg == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (label == NULL && label_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!oaep_hash_ok(hash)) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (pub->bits < 512u || pub->bits > AEAD_RSA_MAX_BITS) {
        return AEAD_ERR_INVALID_ARG;
    }
    k = pub_k(pub);
    if ((size_t)k < 2u * hlen + 2u || msg_len > (size_t)k - 2u * hlen - 2u) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = hash_oneshot(hash, label, label_len, lhash);
    if (st != AEAD_OK) {
        return st;
    }
    if (seed != NULL) {
        memcpy(seedbuf, seed, hlen);
    } else {
        st = random_bytes(seedbuf, hlen);
        if (st != AEAD_OK) {
            return st;
        }
    }
    dblen = (size_t)k - hlen - 1u;
    memcpy(db, lhash, hlen);
    memset(db + hlen, 0, dblen - hlen - msg_len - 1u);
    db[dblen - msg_len - 1u] = 0x01u;
    memcpy(db + dblen - msg_len, msg, msg_len);
    st = mgf1(hash, seedbuf, hlen, dbmask, dblen);
    if (st != AEAD_OK) {
        return st;
    }
    for (i = 0u; i < dblen; i++) {
        db[i] ^= dbmask[i];
    }
    st = mgf1(hash, db, dblen, seedmask, hlen);
    if (st != AEAD_OK) {
        return st;
    }
    em[0] = 0x00u;
    for (i = 0u; i < hlen; i++) {
        em[1u + i] = (uint8_t)(seedbuf[i] ^ seedmask[i]);
    }
    memcpy(em + 1u + hlen, db, dblen);
    aead_bn_from_be(&m, em, k);
    st = rsavp1_core(pub, &m, &c);
    if (st == AEAD_OK) {
        st = raw_out(&c, out, out_cap, out_len, k);
    }
    aead_secure_zero(em, sizeof(em));
    aead_secure_zero(db, sizeof(db));
    aead_secure_zero(seedbuf, sizeof(seedbuf));
    aead_secure_zero(dbmask, sizeof(dbmask));
    return st;
}

aead_status aead_rsa_oaep_encrypt(const aead_rsa_pub *pub, aead_hash_alg hash,
                                  const uint8_t *label, size_t label_len,
                                  const uint8_t *msg, size_t msg_len,
                                  uint8_t *out, size_t out_cap,
                                  size_t *out_len)
{
    return oaep_encrypt_common(pub, hash, label, label_len, msg, msg_len, NULL,
                               out, out_cap, out_len);
}

aead_status aead_rsa_oaep_encrypt_seed(const aead_rsa_pub *pub,
                                       aead_hash_alg hash,
                                       const uint8_t *label, size_t label_len,
                                       const uint8_t *msg, size_t msg_len,
                                       const uint8_t *seed, uint8_t *out,
                                       size_t out_cap, size_t *out_len)
{
    if (seed == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    return oaep_encrypt_common(pub, hash, label, label_len, msg, msg_len, seed,
                               out, out_cap, out_len);
}

aead_status aead_rsa_oaep_decrypt(const aead_rsa_priv *priv,
                                  aead_hash_alg hash,
                                  const uint8_t *label, size_t label_len,
                                  const uint8_t *ct, size_t ct_len,
                                  uint8_t *out, size_t out_cap,
                                  size_t *out_len)
{
    uint8_t em[AEAD_RSA_MAX_BYTES];
    uint8_t lhash[64];
    uint8_t db[AEAD_RSA_MAX_BYTES];
    uint8_t dbmask[AEAD_RSA_MAX_BYTES];
    uint8_t seedmask[64];
    uint8_t seedbuf[64];
    aead_bn c;
    aead_bn m;
    aead_status st;
    size_t hlen = aead_hash_bytes(hash);
    uint32_t k;
    size_t dblen;
    size_t i;
    uint32_t good;
    uint32_t seen = 0u;
    uint32_t sep = 0u;
    uint32_t nz = 0u;
    size_t mlen;

    if (priv == NULL || ct == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (label == NULL && label_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!oaep_hash_ok(hash)) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    k = pub_k(&priv->pub);
    if (ct_len != (size_t)k || (size_t)k < 2u * hlen + 2u) {
        return AEAD_ERR_AUTH_FAILED;
    }
    st = raw_in(&c, ct, ct_len, k);
    if (st != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    st = rsadp_core(priv, &c, &m);
    if (st != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (aead_bn_to_be_fixed(em, k, &m) != 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    dblen = (size_t)k - hlen - 1u;
    memcpy(seedbuf, em + 1u, hlen);
    st = mgf1(hash, em + 1u + hlen, dblen, seedmask, hlen);
    if (st != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    for (i = 0u; i < hlen; i++) {
        seedbuf[i] ^= seedmask[i];
    }
    st = mgf1(hash, seedbuf, hlen, dbmask, dblen);
    if (st != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    for (i = 0u; i < dblen; i++) {
        db[i] = (uint8_t)(em[1u + hlen + i] ^ dbmask[i]);
    }
    st = hash_oneshot(hash, label, label_len, lhash);
    if (st != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    good = (uint32_t)(ct_eq_u8(em[0], 0x00u) & 1u);
    good &= (uint32_t)(aead_ct_memcmp(db, lhash, hlen) == 0 ? 1u : 0u);
    /* DB = lHash || PS || 0x01 || M: the first non-zero byte after lHash
     * must be the 0x01 separator. */
    for (i = hlen; i < dblen; i++) {
        uint8_t iszero = ct_eq_u8(db[i], 0x00u);
        uint8_t first = (uint8_t)(~ct_mask(seen) & (uint8_t)(0u - (uint8_t)(1u - iszero)));

        if (first != 0u) {
            sep = (uint32_t)i;
            nz = (uint32_t)(ct_eq_u8(db[i], 0x01u) & 1u);
        }
        seen |= (uint32_t)((uint8_t)(0u - (uint8_t)(1u - iszero)) & 1u);
    }
    good &= seen;
    good &= nz;
    mlen = good != 0u ? dblen - (size_t)sep - 1u : 0u;
    if (good == 0u || mlen > out_cap) {
        aead_secure_zero(out, out_cap);
        aead_secure_zero(em, sizeof(em));
        aead_secure_zero(db, sizeof(db));
        if (good != 0u) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        return AEAD_ERR_AUTH_FAILED;
    }
    memcpy(out, db + sep + 1u, mlen);
    if (out_len != NULL) {
        *out_len = mlen;
    }
    aead_secure_zero(em, sizeof(em));
    aead_secure_zero(db, sizeof(db));
    aead_secure_zero(seedbuf, sizeof(seedbuf));
    return AEAD_OK;
}

/* ================================================================== */
/* RSASSA-PKCS1-v1_5                                                   */
/* ================================================================== */

static size_t v15_prefix(aead_hash_alg hash, uint8_t *out)
{
    static const uint8_t p_sha1[] = {
        0x30, 0x21, 0x30, 0x09, 0x06, 0x05, 0x2b, 0x0e, 0x03, 0x02, 0x1a,
        0x05, 0x00, 0x04, 0x14
    };
    static const uint8_t p_sha224[] = {
        0x30, 0x2d, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65,
        0x03, 0x04, 0x02, 0x04, 0x05, 0x00, 0x04, 0x1c
    };
    static const uint8_t p_sha256[] = {
        0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65,
        0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20
    };
    static const uint8_t p_sha384[] = {
        0x30, 0x41, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65,
        0x03, 0x04, 0x02, 0x02, 0x05, 0x00, 0x04, 0x30
    };
    static const uint8_t p_sha512[] = {
        0x30, 0x51, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65,
        0x03, 0x04, 0x02, 0x03, 0x05, 0x00, 0x04, 0x40
    };
    const uint8_t *p = NULL;
    size_t n = 0u;

    switch (hash) {
    case AEAD_HASH_SHA1:   p = p_sha1;   n = sizeof(p_sha1);   break;
    case AEAD_HASH_SHA224: p = p_sha224; n = sizeof(p_sha224); break;
    case AEAD_HASH_SHA256: p = p_sha256; n = sizeof(p_sha256); break;
    case AEAD_HASH_SHA384: p = p_sha384; n = sizeof(p_sha384); break;
    case AEAD_HASH_SHA512: p = p_sha512; n = sizeof(p_sha512); break;
    default: break;
    }
    if (p != NULL) {
        memcpy(out, p, n);
    }
    return n;
}

static aead_status v15_sign_common(const aead_rsa_priv *priv,
                                   aead_hash_alg hash,
                                   const uint8_t *digest, size_t digest_len,
                                   uint8_t *sig, size_t sig_cap,
                                   size_t *sig_len)
{
    uint8_t em[AEAD_RSA_MAX_BYTES];
    uint8_t di[AEAD_RSA_MAX_BYTES];
    size_t plen;
    size_t tlen;
    size_t hlen = aead_hash_bytes(hash);
    aead_bn m;
    aead_bn s;
    aead_status st;
    uint32_t k;

    if (priv == NULL || digest == NULL || sig == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (hlen == 0u || digest_len != hlen) {
        return AEAD_ERR_INVALID_ARG;
    }
    k = pub_k(&priv->pub);
    plen = v15_prefix(hash, di);
    if (plen == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    memcpy(di + plen, digest, hlen);
    tlen = plen + hlen;
    if ((size_t)k < tlen + 11u) {
        return AEAD_ERR_INVALID_ARG;
    }
    em[0] = 0x00u;
    em[1] = 0x01u;
    memset(em + 2u, 0xff, (size_t)k - tlen - 3u);
    em[(size_t)k - tlen - 1u] = 0x00u;
    memcpy(em + (size_t)k - tlen, di, tlen);
    aead_bn_from_be(&m, em, k);
    st = rsadp_core(priv, &m, &s);
    if (st == AEAD_OK) {
        st = raw_out(&s, sig, sig_cap, sig_len, k);
    }
    aead_secure_zero(em, sizeof(em));
    return st;
}

static aead_status v15_verify_common(const aead_rsa_pub *pub,
                                     aead_hash_alg hash,
                                     const uint8_t *digest, size_t digest_len,
                                     const uint8_t *sig, size_t sig_len)
{
    uint8_t em[AEAD_RSA_MAX_BYTES];
    uint8_t expect[AEAD_RSA_MAX_BYTES];
    uint8_t di[AEAD_RSA_MAX_BYTES];
    size_t plen;
    size_t tlen;
    size_t hlen = aead_hash_bytes(hash);
    aead_bn s;
    aead_bn m;
    aead_status st;
    uint32_t k;
    int ok;

    if (pub == NULL || digest == NULL || sig == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (hlen == 0u || digest_len != hlen) {
        return AEAD_ERR_INVALID_ARG;
    }
    k = pub_k(pub);
    if (sig_len != (size_t)k) {
        return AEAD_ERR_AUTH_FAILED;
    }
    plen = v15_prefix(hash, di);
    if (plen == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    memcpy(di + plen, digest, hlen);
    tlen = plen + hlen;
    if ((size_t)k < tlen + 11u) {
        return AEAD_ERR_AUTH_FAILED;
    }
    expect[0] = 0x00u;
    expect[1] = 0x01u;
    memset(expect + 2u, 0xff, (size_t)k - tlen - 3u);
    expect[(size_t)k - tlen - 1u] = 0x00u;
    memcpy(expect + (size_t)k - tlen, di, tlen);
    st = raw_in(&s, sig, sig_len, k);
    if (st != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    st = rsavp1_core(pub, &s, &m);
    if (st != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (aead_bn_to_be_fixed(em, k, &m) != 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    ok = aead_ct_memcmp(em, expect, (size_t)k) == 0;
    aead_secure_zero(em, sizeof(em));
    aead_secure_zero(expect, sizeof(expect));
    return ok ? AEAD_OK : AEAD_ERR_AUTH_FAILED;
}

aead_status aead_rsa_v15_sign_digest(const aead_rsa_priv *priv,
                                     aead_hash_alg hash,
                                     const uint8_t *digest, size_t digest_len,
                                     uint8_t *sig, size_t sig_cap,
                                     size_t *sig_len)
{
    return v15_sign_common(priv, hash, digest, digest_len, sig, sig_cap,
                           sig_len);
}

aead_status aead_rsa_v15_verify_digest(const aead_rsa_pub *pub,
                                       aead_hash_alg hash,
                                       const uint8_t *digest,
                                       size_t digest_len, const uint8_t *sig,
                                       size_t sig_len)
{
    return v15_verify_common(pub, hash, digest, digest_len, sig, sig_len);
}

aead_status aead_rsa_v15_sign(const aead_rsa_priv *priv, aead_hash_alg hash,
                              const uint8_t *msg, size_t msg_len,
                              uint8_t *sig, size_t sig_cap, size_t *sig_len)
{
    uint8_t digest[64];
    aead_status st;

    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    st = hash_oneshot(hash, msg, msg_len, digest);
    if (st != AEAD_OK) {
        return st;
    }
    st = v15_sign_common(priv, hash, digest, aead_hash_bytes(hash), sig,
                         sig_cap, sig_len);
    aead_secure_zero(digest, sizeof(digest));
    return st;
}

aead_status aead_rsa_v15_verify(const aead_rsa_pub *pub, aead_hash_alg hash,
                                const uint8_t *msg, size_t msg_len,
                                const uint8_t *sig, size_t sig_len)
{
    uint8_t digest[64];
    aead_status st;

    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    st = hash_oneshot(hash, msg, msg_len, digest);
    if (st != AEAD_OK) {
        return st;
    }
    return v15_verify_common(pub, hash, digest, aead_hash_bytes(hash), sig,
                             sig_len);
}

/* ================================================================== */
/* RSASSA-PSS                                                          */
/* ================================================================== */

static aead_status pss_encode(aead_hash_alg hash, const uint8_t *digest,
                              size_t digest_len, const uint8_t *salt,
                              size_t salt_len, uint32_t em_bits, uint8_t *em,
                              size_t *em_len)
{
    size_t hlen = aead_hash_bytes(hash);
    size_t emlen = ((size_t)em_bits + 7u) / 8u;
    uint8_t mprime[8u + 64u + 64u];
    uint8_t h[64];
    uint8_t db[AEAD_RSA_MAX_BYTES];
    uint8_t dbmask[AEAD_RSA_MAX_BYTES];
    size_t dblen;
    size_t i;
    aead_status st;
    size_t unused;

    if (hlen == 0u || digest_len != hlen) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (emlen < hlen + salt_len + 2u || salt_len > 64u) {
        return AEAD_ERR_INVALID_ARG;
    }
    memset(mprime, 0, 8u);
    memcpy(mprime + 8u, digest, hlen);
    memcpy(mprime + 8u + hlen, salt, salt_len);
    st = hash_oneshot(hash, mprime, 8u + hlen + salt_len, h);
    if (st != AEAD_OK) {
        return st;
    }
    dblen = emlen - hlen - 1u;
    memset(db, 0, dblen - salt_len - 1u);
    db[dblen - salt_len - 1u] = 0x01u;
    memcpy(db + dblen - salt_len, salt, salt_len);
    st = mgf1(hash, h, hlen, dbmask, dblen);
    if (st != AEAD_OK) {
        return st;
    }
    for (i = 0u; i < dblen; i++) {
        db[i] ^= dbmask[i];
    }
    unused = 8u * emlen - (size_t)em_bits;
    if (unused != 0u) {
        db[0] &= (uint8_t)(0xffu >> unused);
    }
    memcpy(em, db, dblen);
    memcpy(em + dblen, h, hlen);
    em[emlen - 1u] = 0xbcu;
    *em_len = emlen;
    aead_secure_zero(mprime, sizeof(mprime));
    aead_secure_zero(db, sizeof(db));
    return AEAD_OK;
}

static aead_status pss_sign_common(const aead_rsa_priv *priv,
                                   aead_hash_alg hash,
                                   const uint8_t *digest, size_t digest_len,
                                   const uint8_t *salt, size_t salt_len,
                                   uint8_t *sig, size_t sig_cap,
                                   size_t *sig_len)
{
    uint8_t em[AEAD_RSA_MAX_BYTES];
    aead_bn m;
    aead_bn s;
    aead_status st;
    uint32_t k;
    size_t emlen = 0u;
    uint32_t em_bits;

    if (priv == NULL || digest == NULL || sig == NULL || salt == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    k = pub_k(&priv->pub);
    em_bits = priv->pub.bits - 1u;
    st = pss_encode(hash, digest, digest_len, salt, salt_len, em_bits, em,
                    &emlen);
    if (st != AEAD_OK) {
        return st;
    }
    memset(em + emlen, 0, (size_t)k - emlen);
    aead_bn_from_be(&m, em, k);
    st = rsadp_core(priv, &m, &s);
    if (st == AEAD_OK) {
        st = raw_out(&s, sig, sig_cap, sig_len, k);
    }
    aead_secure_zero(em, sizeof(em));
    return st;
}

aead_status aead_rsa_pss_sign_salt(const aead_rsa_priv *priv,
                                   aead_hash_alg hash, const uint8_t *msg,
                                   size_t msg_len, const uint8_t *salt,
                                   size_t salt_len, uint8_t *sig,
                                   size_t sig_cap, size_t *sig_len)
{
    uint8_t digest[64];
    aead_status st;

    if (msg == NULL && msg_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    st = hash_oneshot(hash, msg, msg_len, digest);
    if (st != AEAD_OK) {
        return st;
    }
    st = pss_sign_common(priv, hash, digest, aead_hash_bytes(hash), salt,
                         salt_len, sig, sig_cap, sig_len);
    aead_secure_zero(digest, sizeof(digest));
    return st;
}

aead_status aead_rsa_pss_sign(const aead_rsa_priv *priv, aead_hash_alg hash,
                              uint32_t salt_len, const uint8_t *msg,
                              size_t msg_len, uint8_t *sig, size_t sig_cap,
                              size_t *sig_len)
{
    uint8_t salt[64];
    size_t hlen = aead_hash_bytes(hash);
    aead_status st;

    if (hlen == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (salt_len == AEAD_RSA_PSS_AUTO_SALT) {
        salt_len = (uint32_t)hlen;
    }
    if (salt_len > 64u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (salt_len != 0u) {
        st = random_bytes(salt, salt_len);
        if (st != AEAD_OK) {
            return st;
        }
    }
    st = aead_rsa_pss_sign_salt(priv, hash, msg, msg_len, salt, salt_len, sig,
                                sig_cap, sig_len);
    aead_secure_zero(salt, sizeof(salt));
    return st;
}

aead_status aead_rsa_pss_verify(const aead_rsa_pub *pub, aead_hash_alg hash,
                                uint32_t salt_len, const uint8_t *msg,
                                size_t msg_len, const uint8_t *sig,
                                size_t sig_len)
{
    uint8_t em[AEAD_RSA_MAX_BYTES];
    uint8_t digest[64];
    uint8_t mprime[8u + 64u + 64u];
    uint8_t h[64];
    uint8_t db[AEAD_RSA_MAX_BYTES];
    uint8_t dbmask[AEAD_RSA_MAX_BYTES];
    size_t hlen = aead_hash_bytes(hash);
    size_t emlen;
    size_t dblen;
    size_t i;
    uint32_t k;
    uint32_t em_bits;
    aead_bn s;
    aead_bn m;
    aead_status st;
    size_t unused;
    size_t found_salt = 0u;
    int ok = 0;

    if (pub == NULL || msg == NULL || sig == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (hlen == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    k = pub_k(pub);
    em_bits = pub->bits - 1u;
    emlen = ((size_t)em_bits + 7u) / 8u;
    if (sig_len != (size_t)k || emlen < hlen + 2u) {
        return AEAD_ERR_AUTH_FAILED;
    }
    st = raw_in(&s, sig, sig_len, k);
    if (st != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    st = rsavp1_core(pub, &s, &m);
    if (st != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    memset(em, 0, sizeof(em));
    if (aead_bn_to_be_fixed(em, k, &m) != 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (em[emlen - 1u] != 0xbcu) {
        return AEAD_ERR_AUTH_FAILED;
    }
    dblen = emlen - hlen - 1u;
    unused = 8u * emlen - (size_t)em_bits;
    if (unused != 0u && (em[0] & (uint8_t)(0xffu << (8u - unused))) != 0u) {
        return AEAD_ERR_AUTH_FAILED;
    }
    st = mgf1(hash, em + dblen, hlen, dbmask, dblen);
    if (st != AEAD_OK) {
        return AEAD_ERR_AUTH_FAILED;
    }
    for (i = 0u; i < dblen; i++) {
        db[i] = (uint8_t)(em[i] ^ dbmask[i]);
    }
    if (unused != 0u) {
        db[0] &= (uint8_t)(0xffu >> unused);
    }
    /* PS || 0x01 || salt */
    {
        size_t j = 0u;
        int seen = 0;

        while (j < dblen) {
            if (db[j] == 0x00u) {
                j++;
                continue;
            }
            if (db[j] == 0x01u) {
                seen = 1;
                j++;
            }
            break;
        }
        if (!seen) {
            return AEAD_ERR_AUTH_FAILED;
        }
        found_salt = dblen - j;
        if (salt_len != AEAD_RSA_PSS_AUTO_SALT &&
            (size_t)salt_len != found_salt) {
            return AEAD_ERR_AUTH_FAILED;
        }
        if (found_salt > 64u) {
            return AEAD_ERR_AUTH_FAILED;
        }
        st = hash_oneshot(hash, msg, msg_len, digest);
        if (st != AEAD_OK) {
            return AEAD_ERR_AUTH_FAILED;
        }
        memset(mprime, 0, 8u);
        memcpy(mprime + 8u, digest, hlen);
        memcpy(mprime + 8u + hlen, db + j, found_salt);
        st = hash_oneshot(hash, mprime, 8u + hlen + found_salt, h);
        if (st != AEAD_OK) {
            return AEAD_ERR_AUTH_FAILED;
        }
        ok = aead_ct_memcmp(h, em + dblen, hlen) == 0;
    }
    aead_secure_zero(em, sizeof(em));
    aead_secure_zero(db, sizeof(db));
    return ok ? AEAD_OK : AEAD_ERR_AUTH_FAILED;
}

/* ================================================================== */
/* RSA DER / PEM                                                       */
/* ================================================================== */

static const uint8_t oid_rsa[] = {
    0x06, 0x09, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x01
};

static void der_algid_rsa(aead_der *d)
{
    size_t mark = aead_der_mark(d);

    aead_der_bytes(d, oid_rsa, sizeof(oid_rsa));
    aead_der_tlv(d, 0x05u, NULL, 0u);
    aead_der_wrap(d, mark, 0x30u);
}

static aead_status rsa_pkcs1_priv_der(const aead_rsa_priv *priv, uint8_t *out,
                                      size_t cap, size_t *out_len)
{
    aead_der d;
    size_t mark;
    size_t seq;

    aead_der_init(&d, out, cap);
    seq = aead_der_mark(&d);
    {
        uint8_t zero = 0u;

        aead_der_tlv(&d, 0x02u, &zero, 1u);
    }
    aead_der_int(&d, priv->pub.n, AEAD_RSA_MAX_BYTES);
    aead_der_int(&d, priv->pub.e, AEAD_RSA_MAX_BYTES);
    aead_der_int(&d, priv->d, AEAD_RSA_MAX_BYTES);
    aead_der_int(&d, priv->p, AEAD_RSA_MAX_PRIME_BYTES);
    aead_der_int(&d, priv->q, AEAD_RSA_MAX_PRIME_BYTES);
    aead_der_int(&d, priv->dp, AEAD_RSA_MAX_PRIME_BYTES);
    aead_der_int(&d, priv->dq, AEAD_RSA_MAX_PRIME_BYTES);
    aead_der_int(&d, priv->qinv, AEAD_RSA_MAX_PRIME_BYTES);
    mark = seq;
    aead_der_wrap(&d, mark, 0x30u);
    if (d.err != 0) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    *out_len = d.len;
    return AEAD_OK;
}

static aead_status rsa_pkcs1_pub_der(const aead_rsa_pub *pub, uint8_t *out,
                                     size_t cap, size_t *out_len)
{
    aead_der d;
    size_t seq;

    aead_der_init(&d, out, cap);
    seq = aead_der_mark(&d);
    aead_der_int(&d, pub->n, AEAD_RSA_MAX_BYTES);
    aead_der_int(&d, pub->e, AEAD_RSA_MAX_BYTES);
    aead_der_wrap(&d, seq, 0x30u);
    if (d.err != 0) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    *out_len = d.len;
    return AEAD_OK;
}

aead_status aead_rsa_priv_to_der(const aead_rsa_priv *priv,
                                 aead_rsa_format format, uint8_t *out,
                                 size_t out_cap, size_t *out_len)
{
    uint8_t inner[AEAD_RSA_MAX_BYTES * 8u];
    size_t inner_len = 0u;
    aead_status st;
    aead_der d;
    size_t seq;

    if (priv == NULL || out == NULL || out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (aead_rsa_priv_check(priv) != AEAD_OK) {
        return AEAD_ERR_INVALID_ARG;
    }
    switch (format) {
    case AEAD_RSA_FORMAT_PKCS1_PRIVATE:
        return rsa_pkcs1_priv_der(priv, out, out_cap, out_len);
    case AEAD_RSA_FORMAT_PKCS8:
        st = rsa_pkcs1_priv_der(priv, inner, sizeof(inner), &inner_len);
        if (st != AEAD_OK) {
            return st;
        }
        aead_der_init(&d, out, out_cap);
        seq = aead_der_mark(&d);
        {
            uint8_t zero = 0u;

            aead_der_tlv(&d, 0x02u, &zero, 1u);
        }
        der_algid_rsa(&d);
        aead_der_tlv(&d, 0x04u, inner, inner_len);
        aead_der_wrap(&d, seq, 0x30u);
        if (d.err != 0) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        *out_len = d.len;
        return AEAD_OK;
    default:
        return AEAD_ERR_INVALID_ARG;
    }
}

aead_status aead_rsa_pub_to_der(const aead_rsa_pub *pub,
                                aead_rsa_format format, uint8_t *out,
                                size_t out_cap, size_t *out_len)
{
    uint8_t inner[AEAD_RSA_MAX_BYTES * 2u + 16u];
    size_t inner_len = 0u;
    aead_status st;
    aead_der d;
    size_t seq;

    if (pub == NULL || out == NULL || out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (pub->bits < 512u || pub->bits > AEAD_RSA_MAX_BITS) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (format == AEAD_RSA_FORMAT_PKCS1_PUBLIC) {
        return rsa_pkcs1_pub_der(pub, out, out_cap, out_len);
    }
    if (format != AEAD_RSA_FORMAT_SPKI) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = rsa_pkcs1_pub_der(pub, inner, sizeof(inner), &inner_len);
    if (st != AEAD_OK) {
        return st;
    }
    aead_der_init(&d, out, out_cap);
    seq = aead_der_mark(&d);
    der_algid_rsa(&d);
    {
        uint8_t *bits = NULL;
        uint8_t tmp[AEAD_RSA_MAX_BYTES * 2u + 16u];
        size_t blen;

        tmp[0] = 0x00u;
        memcpy(tmp + 1u, inner, inner_len);
        blen = inner_len + 1u;
        aead_der_tlv(&d, 0x03u, tmp, blen);
        (void)bits;
    }
    aead_der_wrap(&d, seq, 0x30u);
    if (d.err != 0) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    *out_len = d.len;
    return AEAD_OK;
}

/* Read an RSAPrivateKey SEQUENCE from an already-positioned reader. */
static aead_status rsa_read_priv_seq(aead_der_rd *r, aead_rsa_priv *priv)
{
    unsigned tag = 0u;
    const uint8_t *c = NULL;
    size_t clen = 0u;
    aead_der_rd inner;
    uint8_t version[4];

    if (aead_der_rd_tlv(r, &tag, &c, &clen) != 0 || tag != 0x30u) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_der_rd_init(&inner, c, clen);
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_uint(c, clen, version, sizeof(version)) != 0 ||
        version[3] != 0u) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, priv->pub.n, AEAD_RSA_MAX_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, priv->pub.e, AEAD_RSA_MAX_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, priv->d, AEAD_RSA_MAX_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, priv->p, AEAD_RSA_MAX_PRIME_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, priv->q, AEAD_RSA_MAX_PRIME_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, priv->dp, AEAD_RSA_MAX_PRIME_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, priv->dq, AEAD_RSA_MAX_PRIME_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, priv->qinv, AEAD_RSA_MAX_PRIME_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_peek(&inner) >= 0) {
        return AEAD_ERR_NOT_SUPPORTED; /* multi-prime */
    }
    {
        aead_bn n;

        aead_bn_from_be(&n, priv->pub.n, AEAD_RSA_MAX_BYTES);
        priv->pub.bits = aead_bn_bits(&n);
        priv->pub.reserved = 0u;
    }
    return AEAD_OK;
}

static aead_status rsa_read_pub_seq(aead_der_rd *r, aead_rsa_pub *pub)
{
    unsigned tag = 0u;
    const uint8_t *c = NULL;
    size_t clen = 0u;
    aead_der_rd inner;
    aead_bn n;

    if (aead_der_rd_tlv(r, &tag, &c, &clen) != 0 || tag != 0x30u) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_der_rd_init(&inner, c, clen);
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, pub->n, AEAD_RSA_MAX_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (aead_der_rd_tlv(&inner, &tag, &c, &clen) != 0 || tag != 0x02u ||
        aead_der_rd_uint(c, clen, pub->e, AEAD_RSA_MAX_BYTES) != 0) {
        return AEAD_ERR_INVALID_ARG;
    }
    aead_bn_from_be(&n, pub->n, AEAD_RSA_MAX_BYTES);
    pub->bits = aead_bn_bits(&n);
    pub->reserved = 0u;
    if (pub->bits < 512u || pub->bits > AEAD_RSA_MAX_BITS) {
        return AEAD_ERR_INVALID_ARG;
    }
    return AEAD_OK;
}

static aead_status rsa_skip_algid(aead_der_rd *r)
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
    if (clen != sizeof(oid_rsa) - 2u ||
        memcmp(c, oid_rsa + 2, clen) != 0) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    return AEAD_OK;
}

aead_status aead_rsa_priv_from_der(aead_rsa_priv *priv, aead_rsa_format format,
                                   const uint8_t *der, size_t der_len)
{
    aead_der_rd r;
    aead_status st;

    if (priv == NULL || der == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(priv, 0, sizeof(*priv));
    aead_der_rd_init(&r, der, der_len);
    if (format == AEAD_RSA_FORMAT_PKCS1_PRIVATE) {
        st = rsa_read_priv_seq(&r, priv);
    } else if (format == AEAD_RSA_FORMAT_PKCS8) {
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
        st = rsa_skip_algid(&top);
        if (st != AEAD_OK) {
            return st;
        }
        if (aead_der_rd_tlv(&top, &tag, &c, &clen) != 0 || tag != 0x04u) {
            return AEAD_ERR_INVALID_ARG;
        }
        {
            aead_der_rd oct;

            aead_der_rd_init(&oct, c, clen);
            st = rsa_read_priv_seq(&oct, priv);
        }
    } else {
        return AEAD_ERR_INVALID_ARG;
    }
    if (st != AEAD_OK) {
        memset(priv, 0, sizeof(*priv));
        return st;
    }
    st = aead_rsa_priv_check(priv);
    if (st != AEAD_OK) {
        memset(priv, 0, sizeof(*priv));
    }
    return st;
}

aead_status aead_rsa_pub_from_der(aead_rsa_pub *pub, aead_rsa_format format,
                                  const uint8_t *der, size_t der_len)
{
    aead_der_rd r;
    aead_status st;

    if (pub == NULL || der == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(pub, 0, sizeof(*pub));
    aead_der_rd_init(&r, der, der_len);
    if (format == AEAD_RSA_FORMAT_PKCS1_PUBLIC) {
        st = rsa_read_pub_seq(&r, pub);
    } else if (format == AEAD_RSA_FORMAT_SPKI) {
        unsigned tag = 0u;
        const uint8_t *c = NULL;
        size_t clen = 0u;
        aead_der_rd top;

        if (aead_der_rd_tlv(&r, &tag, &c, &clen) != 0 || tag != 0x30u) {
            return AEAD_ERR_INVALID_ARG;
        }
        aead_der_rd_init(&top, c, clen);
        st = rsa_skip_algid(&top);
        if (st != AEAD_OK) {
            return st;
        }
        if (aead_der_rd_tlv(&top, &tag, &c, &clen) != 0 || tag != 0x03u ||
            clen < 1u || c[0] != 0x00u) {
            return AEAD_ERR_INVALID_ARG;
        }
        {
            aead_der_rd bits;

            aead_der_rd_init(&bits, c + 1, clen - 1u);
            st = rsa_read_pub_seq(&bits, pub);
        }
    } else {
        return AEAD_ERR_INVALID_ARG;
    }
    if (st != AEAD_OK) {
        memset(pub, 0, sizeof(*pub));
    }
    return st;
}

static const char *rsa_priv_label(aead_rsa_format f)
{
    return f == AEAD_RSA_FORMAT_PKCS8 ? "PRIVATE KEY" : "RSA PRIVATE KEY";
}

static const char *rsa_pub_label(aead_rsa_format f)
{
    return f == AEAD_RSA_FORMAT_SPKI ? "PUBLIC KEY" : "RSA PUBLIC KEY";
}

aead_status aead_rsa_priv_to_pem(const aead_rsa_priv *priv,
                                 aead_rsa_format format, char *out,
                                 size_t out_cap, size_t *out_len)
{
    uint8_t der[AEAD_RSA_MAX_BYTES * 8u];
    size_t der_len = 0u;
    aead_status st;

    if (format != AEAD_RSA_FORMAT_PKCS8 && format != AEAD_RSA_FORMAT_PKCS1_PRIVATE) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_rsa_priv_to_der(priv, format, der, sizeof(der), &der_len);
    if (st != AEAD_OK) {
        return st;
    }
    return pem_encode(rsa_priv_label(format), der, der_len, out, out_cap,
                      out_len);
}

aead_status aead_rsa_priv_from_pem(aead_rsa_priv *priv, aead_rsa_format format,
                                   const char *pem)
{
    uint8_t der[AEAD_RSA_MAX_BYTES * 8u];
    size_t der_len = 0u;
    aead_status st;

    if (format != AEAD_RSA_FORMAT_PKCS8 && format != AEAD_RSA_FORMAT_PKCS1_PRIVATE) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_pem_decode(pem, rsa_priv_label(format), der, sizeof(der), &der_len);
    if (st != AEAD_OK) {
        return st;
    }
    return aead_rsa_priv_from_der(priv, format, der, der_len);
}

aead_status aead_rsa_pub_to_pem(const aead_rsa_pub *pub, aead_rsa_format format,
                                char *out, size_t out_cap, size_t *out_len)
{
    uint8_t der[AEAD_RSA_MAX_BYTES * 2u + 64u];
    size_t der_len = 0u;
    aead_status st;

    if (format != AEAD_RSA_FORMAT_SPKI && format != AEAD_RSA_FORMAT_PKCS1_PUBLIC) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_rsa_pub_to_der(pub, format, der, sizeof(der), &der_len);
    if (st != AEAD_OK) {
        return st;
    }
    return pem_encode(rsa_pub_label(format), der, der_len, out, out_cap,
                      out_len);
}

aead_status aead_rsa_pub_from_pem(aead_rsa_pub *pub, aead_rsa_format format,
                                  const char *pem)
{
    uint8_t der[AEAD_RSA_MAX_BYTES * 2u + 64u];
    size_t der_len = 0u;
    aead_status st;

    if (format != AEAD_RSA_FORMAT_SPKI && format != AEAD_RSA_FORMAT_PKCS1_PUBLIC) {
        return AEAD_ERR_INVALID_ARG;
    }
    st = aead_pem_decode(pem, rsa_pub_label(format), der, sizeof(der), &der_len);
    if (st != AEAD_OK) {
        return st;
    }
    return aead_rsa_pub_from_der(pub, format, der, der_len);
}
