/*
 * ossl_oracle.c -- OpenSSL differential test oracle.
 *
 * This program is NOT part of the library under test.  It links against
 * libcrypto and answers one request per line so that a candidate
 * implementation can be diffed against OpenSSL on large numbers of random
 * and boundary cases.
 *
 * Protocol (normative description in PROTOCOL.md):
 *
 *     <op> [key=<hex>] [iv=<hex>] [aad=<hex>]... [in=<hex>] [tag=<hex>]
 *          [taglen=<dec>] [len=<dec>] [counter=<dec>] [dir=enc|dec]
 *
 * An empty value is written "-" (a single hyphen).  Every response is
 * exactly one line:
 *
 *     OK <hex>
 *     OK ct=<hex> tag=<hex>
 *     OK pt=<hex>
 *     ERR <code> <message>
 *
 * Every reversible operation is self-checked (decrypt-after-encrypt or
 * encrypt-after-decrypt).  A mismatch is reported as "ERR selfcheck ..."
 * and never as a normal result.
 *
 * Build:
 *   gcc -std=c99 -O2 -Wall -Wextra -Werror -o ossl_oracle ossl_oracle.c -lcrypto
 */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/types.h>

#include <openssl/evp.h>
#include <openssl/err.h>
#include <openssl/kdf.h>
#include <openssl/core_names.h>
#include <openssl/params.h>
#include <openssl/crypto.h>

#define MAX_AAD 8

typedef struct {
    unsigned char *p;
    size_t n;
} buf_t;

typedef struct {
    char op[64];
    buf_t key;
    buf_t iv;
    buf_t aad[MAX_AAD];
    int naad;
    buf_t in;
    buf_t tag;
    int taglen;
    int outlen;
    long counter;
    int have_counter;
    int dir; /* 1 = encrypt, 0 = decrypt */
} req_t;

/* ------------------------------------------------------------------ */
/* utilities                                                          */
/* ------------------------------------------------------------------ */

static void die_oom(void)
{
    fprintf(stderr, "out of memory\n");
    exit(2);
}

static void buf_alloc(buf_t *b, size_t n)
{
    b->n = n;
    b->p = malloc(n == 0 ? 1 : n);
    if (b->p == NULL)
        die_oom();
    memset(b->p, 0, n == 0 ? 1 : n);
}

static void buf_free(buf_t *b)
{
    if (b->p != NULL) {
        OPENSSL_cleanse(b->p, b->n);
        free(b->p);
    }
    b->p = NULL;
    b->n = 0;
}

static int buf_eq(const buf_t *a, const buf_t *b)
{
    if (a->n != b->n)
        return 0;
    if (a->n == 0)
        return 1;
    return memcmp(a->p, b->p, a->n) == 0;
}

static int hexval(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* Empty input yields a zero-length buffer.  Returns 1 on success. */
static int hex_decode(const char *s, size_t slen, buf_t *out)
{
    size_t i;

    if (slen == 1 && s[0] == '-') {
        buf_alloc(out, 0);
        return 1;
    }
    if ((slen & 1u) != 0)
        return 0;
    buf_alloc(out, slen / 2);
    for (i = 0; i < slen / 2; i++) {
        int hi = hexval((unsigned char)s[i * 2]);
        int lo = hexval((unsigned char)s[i * 2 + 1]);
        if (hi < 0 || lo < 0) {
            buf_free(out);
            return 0;
        }
        out->p[i] = (unsigned char)((hi << 4) | lo);
    }
    return 1;
}

static void print_hex(const unsigned char *p, size_t n)
{
    size_t i;
    if (n == 0) {
        putchar('-');
        return;
    }
    for (i = 0; i < n; i++)
        printf("%02x", p[i]);
}

static void print_buf(const buf_t *b)
{
    print_hex(b->p, b->n);
}

/* ------------------------------------------------------------------ */
/* algorithm table                                                    */
/* ------------------------------------------------------------------ */

typedef enum {
    K_BLOCK,       /* ECB / CBC: length must be a multiple of block size */
    K_STREAM,      /* CFB128 / OFB / CTR                                 */
    K_XTS,
    K_GCM,
    K_CCM,
    K_OCB,
    K_SIV,
    K_CHACHA20,
    K_CHACHA20_POLY,
    K_POLY1305,
    K_CMAC,
    K_GMAC,
    K_GHASH,
    K_SHA256,
    K_HKDF
} kind_t;

typedef struct {
    const char *op;
    const char *fetch; /* EVP_CIPHER_fetch name, NULL when not a cipher */
    kind_t kind;
    int keylen;        /* bytes; SIV uses twice this                   */
    int ivlen;         /* fixed IV length, -1 = caller chooses         */
    int blocksize;
    int taglen;        /* default AEAD tag length                      */
} algo_t;

static const algo_t algos[] = {
    { "aes-128-ecb",   "AES-128-ECB",  K_BLOCK,  16, 0,  16, 0 },
    { "aes-192-ecb",   "AES-192-ECB",  K_BLOCK,  24, 0,  16, 0 },
    { "aes-256-ecb",   "AES-256-ECB",  K_BLOCK,  32, 0,  16, 0 },
    { "aes-128-cbc",   "AES-128-CBC",  K_BLOCK,  16, 16, 16, 0 },
    { "aes-192-cbc",   "AES-192-CBC",  K_BLOCK,  24, 16, 16, 0 },
    { "aes-256-cbc",   "AES-256-CBC",  K_BLOCK,  32, 16, 16, 0 },
    { "aes-128-cfb128","AES-128-CFB",  K_STREAM, 16, 16, 16, 0 },
    { "aes-192-cfb128","AES-192-CFB",  K_STREAM, 24, 16, 16, 0 },
    { "aes-256-cfb128","AES-256-CFB",  K_STREAM, 32, 16, 16, 0 },
    { "aes-128-ofb",   "AES-128-OFB",  K_STREAM, 16, 16, 16, 0 },
    { "aes-192-ofb",   "AES-192-OFB",  K_STREAM, 24, 16, 16, 0 },
    { "aes-256-ofb",   "AES-256-OFB",  K_STREAM, 32, 16, 16, 0 },
    { "aes-128-ctr",   "AES-128-CTR",  K_STREAM, 16, 16, 16, 0 },
    { "aes-192-ctr",   "AES-192-CTR",  K_STREAM, 24, 16, 16, 0 },
    { "aes-256-ctr",   "AES-256-CTR",  K_STREAM, 32, 16, 16, 0 },
    { "aes-128-xts",   "AES-128-XTS",  K_XTS,    32, 16, 16, 0 },
    { "aes-256-xts",   "AES-256-XTS",  K_XTS,    64, 16, 16, 0 },
    { "aes-128-gcm",   "AES-128-GCM",  K_GCM,    16, -1, 16, 16 },
    { "aes-192-gcm",   "AES-192-GCM",  K_GCM,    24, -1, 16, 16 },
    { "aes-256-gcm",   "AES-256-GCM",  K_GCM,    32, -1, 16, 16 },
    { "aes-128-ccm",   "AES-128-CCM",  K_CCM,    16, -1, 16, 16 },
    { "aes-192-ccm",   "AES-192-CCM",  K_CCM,    24, -1, 16, 16 },
    { "aes-256-ccm",   "AES-256-CCM",  K_CCM,    32, -1, 16, 16 },
    { "aes-128-ocb",   "AES-128-OCB",  K_OCB,    16, -1, 16, 16 },
    { "aes-192-ocb",   "AES-192-OCB",  K_OCB,    24, -1, 16, 16 },
    { "aes-256-ocb",   "AES-256-OCB",  K_OCB,    32, -1, 16, 16 },
    { "aes-128-siv",   "AES-128-SIV",  K_SIV,    16, 0,  16, 16 },
    { "aes-192-siv",   "AES-192-SIV",  K_SIV,    24, 0,  16, 16 },
    { "aes-256-siv",   "AES-256-SIV",  K_SIV,    32, 0,  16, 16 },
    { "aes-128-cmac",  NULL,           K_CMAC,   16, 0,  16, 16 },
    { "aes-256-cmac",  NULL,           K_CMAC,   32, 0,  16, 16 },
    { "aes-128-gmac",  NULL,           K_GMAC,   16, 12, 16, 16 },
    { "aes-256-gmac",  NULL,           K_GMAC,   32, 12, 16, 16 },
    { "sm4-ecb",       "SM4-ECB",      K_BLOCK,  16, 0,  16, 0 },
    { "sm4-cbc",       "SM4-CBC",      K_BLOCK,  16, 16, 16, 0 },
    { "sm4-cfb128",    "SM4-CFB",      K_STREAM, 16, 16, 16, 0 },
    { "sm4-ofb",       "SM4-OFB",      K_STREAM, 16, 16, 16, 0 },
    { "sm4-ctr",       "SM4-CTR",      K_STREAM, 16, 16, 16, 0 },
    { "sm4-gcm",       "SM4-GCM",      K_GCM,    16, -1, 16, 16 },
    { "sm4-ccm",       "SM4-CCM",      K_CCM,    16, -1, 16, 16 },
    { "chacha20",      "ChaCha20",     K_CHACHA20, 32, -1, 1, 0 },
    { "chacha20-poly1305", "ChaCha20-Poly1305", K_CHACHA20_POLY, 32, 12, 1, 16 },
    { "poly1305",      NULL,           K_POLY1305, 32, 0, 1, 16 },
    { "ghash",         NULL,           K_GHASH,  16, 12, 16, 16 },
    { "sha256",        NULL,           K_SHA256, 0,  0,  1, 32 },
    { "hkdf-sha256",   NULL,           K_HKDF,   0,  0,  1, 32 },
    { NULL, NULL, K_BLOCK, 0, 0, 0, 0 }
};

static const algo_t *find_algo(const char *name)
{
    int i;
    for (i = 0; algos[i].op != NULL; i++)
        if (strcmp(algos[i].op, name) == 0)
            return &algos[i];
    return NULL;
}

static void print_ossl_error(const char *code)
{
    unsigned long e = ERR_get_error();
    if (e == 0)
        printf("ERR %s openssl-failure\n", code);
    else
        printf("ERR %s %s\n", code, ERR_reason_error_string(e));
    ERR_clear_error();
}

/* ------------------------------------------------------------------ */
/* raw block / stream ciphers                                         */
/* ------------------------------------------------------------------ */

static int cipher_simple(const algo_t *a, int enc, const buf_t *key,
                         const buf_t *iv, const buf_t *in, buf_t *out)
{
    EVP_CIPHER *cipher = NULL;
    EVP_CIPHER_CTX *ctx = NULL;
    int outl = 0, outl2 = 0, ok = 0;

    if (key->n != (size_t)a->keylen) {
        printf("ERR badreq key-length-must-be-%d\n", a->keylen);
        return -1;
    }
    if (a->ivlen >= 0 && iv->n != (size_t)a->ivlen) {
        printf("ERR badreq iv-length-must-be-%d\n", a->ivlen);
        return -1;
    }
    if (a->kind == K_BLOCK && (in->n % (size_t)a->blocksize) != 0) {
        printf("ERR badreq input-length-not-multiple-of-%d\n", a->blocksize);
        return -1;
    }
    if (a->kind == K_XTS && in->n < 16) {
        printf("ERR badreq xts-requires-len-ge-16\n");
        return -1;
    }

    cipher = EVP_CIPHER_fetch(NULL, a->fetch, NULL);
    if (cipher == NULL) {
        printf("ERR unsupported %s-not-provided-by-this-openssl\n", a->op);
        ERR_clear_error();
        return -1;
    }
    buf_alloc(out, in->n + (size_t)a->blocksize);

    ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL)
        die_oom();
    if (EVP_CipherInit_ex(ctx, cipher, NULL, key->p, iv->n ? iv->p : NULL, enc) != 1)
        goto done;
    if (EVP_CIPHER_CTX_set_padding(ctx, 0) != 1)
        goto done;
    if (EVP_CipherUpdate(ctx, out->p, &outl, in->p, (int)in->n) != 1)
        goto done;
    if (EVP_CipherFinal_ex(ctx, out->p + outl, &outl2) != 1)
        goto done;
    out->n = (size_t)outl + (size_t)outl2;
    ok = 1;
done:
    if (!ok) {
        print_ossl_error("crypto");
        buf_free(out);
    }
    EVP_CIPHER_CTX_free(ctx);
    EVP_CIPHER_free(cipher);
    return ok ? 1 : -1;
}

/* ------------------------------------------------------------------ */
/* AEAD                                                               */
/* ------------------------------------------------------------------ */

static int aead_evp(const algo_t *a, int enc, const buf_t *key, const buf_t *iv,
                    const buf_t *aad, const buf_t *in, const buf_t *tag,
                    int taglen, buf_t *out, buf_t *out_tag)
{
    EVP_CIPHER *cipher = NULL;
    EVP_CIPHER_CTX *ctx = NULL;
    int outl = 0, outl2 = 0, ok = 0;

    if (key->n != (size_t)a->keylen) {
        printf("ERR badreq key-length-must-be-%d\n", a->keylen);
        return -1;
    }
    if (taglen <= 0 || taglen > 16) {
        printf("ERR badreq taglen-out-of-range\n");
        return -1;
    }
    if (a->kind == K_CCM) {
        if (iv->n < 7 || iv->n > 13) {
            printf("ERR badreq ccm-nonce-length-must-be-7..13\n");
            return -1;
        }
        if (taglen < 4 || (taglen & 1) != 0) {
            printf("ERR badreq ccm-taglen-must-be-even-4..16\n");
            return -1;
        }
    } else if (a->kind == K_OCB) {
        if (iv->n < 1 || iv->n > 15) {
            printf("ERR badreq ocb-nonce-length-must-be-1..15\n");
            return -1;
        }
        if (taglen != 16) {
            printf("ERR unsupported ocb-tag-length-fixed-at-16-in-openssl-3.0\n");
            return -1;
        }
    } else if (a->kind == K_CHACHA20_POLY) {
        if (iv->n != 12) {
            printf("ERR badreq chacha20-poly1305-nonce-must-be-12\n");
            return -1;
        }
    } else {
        if (iv->n < 1 || iv->n > 64) {
            printf("ERR badreq nonce-length-must-be-1..64\n");
            return -1;
        }
    }

    cipher = EVP_CIPHER_fetch(NULL, a->fetch, NULL);
    if (cipher == NULL) {
        printf("ERR unsupported %s-not-provided-by-this-openssl\n", a->op);
        ERR_clear_error();
        return -1;
    }
    buf_alloc(out, in->n + 32);
    buf_alloc(out_tag, (size_t)taglen);

    ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL)
        die_oom();

    if (enc) {
        if (EVP_EncryptInit_ex(ctx, cipher, NULL, NULL, NULL) != 1)
            goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_IVLEN, (int)iv->n, NULL) != 1)
            goto done;
        if (a->kind == K_CCM &&
            EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_CCM_SET_TAG, taglen, NULL) != 1)
            goto done;
        if (EVP_EncryptInit_ex(ctx, NULL, NULL, key->p, iv->p) != 1)
            goto done;
        if (a->kind == K_CCM) {
            /*
             * CCM is not an online mode: OpenSSL requires the total plaintext
             * length to be announced before any data is processed.
             */
            int total = 0;
            if (EVP_EncryptUpdate(ctx, NULL, &total, NULL, (int)in->n) != 1)
                goto done;
        }
        if (aad->n != 0 &&
            EVP_EncryptUpdate(ctx, NULL, &outl, aad->p, (int)aad->n) != 1)
            goto done;
        if (EVP_EncryptUpdate(ctx, out->p, &outl, in->p, (int)in->n) != 1)
            goto done;
        if (EVP_EncryptFinal_ex(ctx, out->p + outl, &outl2) != 1)
            goto done;
        out->n = (size_t)outl + (size_t)outl2;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_GET_TAG, taglen,
                                out_tag->p) != 1)
            goto done;
    } else {
        if (EVP_DecryptInit_ex(ctx, cipher, NULL, NULL, NULL) != 1)
            goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_IVLEN, (int)iv->n, NULL) != 1)
            goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_TAG, taglen,
                                (void *)tag->p) != 1)
            goto done;
        if (EVP_DecryptInit_ex(ctx, NULL, NULL, key->p, iv->p) != 1)
            goto done;
        if (a->kind == K_CCM) {
            int total = 0;
            if (EVP_DecryptUpdate(ctx, NULL, &total, NULL, (int)in->n) != 1)
                goto done;
        }
        if (aad->n != 0 &&
            EVP_DecryptUpdate(ctx, NULL, &outl, aad->p, (int)aad->n) != 1)
            goto done;
        if (EVP_DecryptUpdate(ctx, out->p, &outl, in->p, (int)in->n) != 1)
            goto done;
        if (EVP_DecryptFinal_ex(ctx, out->p + outl, &outl2) != 1) {
            printf("ERR auth tag-mismatch\n");
            ERR_clear_error();
            buf_free(out);
            buf_free(out_tag);
            EVP_CIPHER_CTX_free(ctx);
            EVP_CIPHER_free(cipher);
            return -1;
        }
        out->n = (size_t)outl + (size_t)outl2;
    }
    ok = 1;
done:
    if (!ok) {
        print_ossl_error("crypto");
        buf_free(out);
        buf_free(out_tag);
    }
    EVP_CIPHER_CTX_free(ctx);
    EVP_CIPHER_free(cipher);
    return ok ? 1 : -1;
}

/*
 * AES-SIV.  The key is twice the AES key length and there is no IV.  Each
 * "aad=" token is a separate associated-data component.  OpenSSL returns the
 * ciphertext only: the 16-byte tag comes from EVP_CTRL_AEAD_GET_TAG and must
 * be supplied again through EVP_CTRL_AEAD_SET_TAG when decrypting.  The RFC
 * 5297 wire format (tag prepended to the ciphertext) is therefore *not* what
 * this call returns, and callers must not assume it.
 */
static int aead_siv(const algo_t *a, int enc, const buf_t *key,
                    const buf_t *aad, int naad, const buf_t *in,
                    const buf_t *tag, buf_t *out, buf_t *out_tag)
{
    EVP_CIPHER *cipher = NULL;
    EVP_CIPHER_CTX *ctx = NULL;
    int outl = 0, outl2 = 0, ok = 0, i;

    if (key->n != (size_t)a->keylen * 2) {
        printf("ERR badreq siv-key-length-must-be-%d\n", a->keylen * 2);
        return -1;
    }
    /*
     * OpenSSL 3.0's SIV provider never registers an empty plaintext with the
     * S2V state (siv_cipher returns early for inl == 0 when out != NULL), so
     * EncryptFinal_ex fails and the tag stays zero.  There is no way to obtain
     * a correct tag for an empty message through EVP, hence the explicit
     * refusal instead of a bogus zero tag.
     */
    if (in->n == 0) {
        printf("ERR unsupported siv-empty-plaintext-not-supported-by-openssl-3.0\n");
        return -1;
    }
    cipher = EVP_CIPHER_fetch(NULL, a->fetch, NULL);
    if (cipher == NULL) {
        printf("ERR unsupported %s-not-provided-by-this-openssl\n", a->op);
        ERR_clear_error();
        return -1;
    }
    buf_alloc(out, in->n + 32);
    buf_alloc(out_tag, 16);

    ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL)
        die_oom();
    if (enc) {
        if (EVP_EncryptInit_ex(ctx, cipher, NULL, key->p, NULL) != 1)
            goto done;
        for (i = 0; i < naad; i++) {
            if (aad[i].n == 0)
                continue;
            if (EVP_EncryptUpdate(ctx, NULL, &outl, aad[i].p,
                                  (int)aad[i].n) != 1)
                goto done;
        }
        if (EVP_EncryptUpdate(ctx, out->p, &outl, in->p, (int)in->n) != 1)
            goto done;
        if (EVP_EncryptFinal_ex(ctx, out->p + outl, &outl2) != 1)
            goto done;
        out->n = (size_t)outl + (size_t)outl2;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_GET_TAG, 16,
                                out_tag->p) != 1)
            goto done;
    } else {
        if (EVP_DecryptInit_ex(ctx, cipher, NULL, key->p, NULL) != 1)
            goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_TAG, 16,
                                (void *)tag->p) != 1)
            goto done;
        for (i = 0; i < naad; i++) {
            if (aad[i].n == 0)
                continue;
            if (EVP_DecryptUpdate(ctx, NULL, &outl, aad[i].p,
                                  (int)aad[i].n) != 1)
                goto done;
        }
        if (EVP_DecryptUpdate(ctx, out->p, &outl, in->p, (int)in->n) != 1)
            goto done;
        if (EVP_DecryptFinal_ex(ctx, out->p + outl, &outl2) != 1) {
            printf("ERR auth tag-mismatch\n");
            ERR_clear_error();
            buf_free(out);
            buf_free(out_tag);
            EVP_CIPHER_CTX_free(ctx);
            EVP_CIPHER_free(cipher);
            return -1;
        }
        out->n = (size_t)outl + (size_t)outl2;
    }
    ok = 1;
done:
    if (!ok) {
        print_ossl_error("crypto");
        buf_free(out);
        buf_free(out_tag);
    }
    EVP_CIPHER_CTX_free(ctx);
    EVP_CIPHER_free(cipher);
    return ok ? 1 : -1;
}

static int aead_any(const algo_t *a, int enc, const buf_t *key, const buf_t *iv,
                    const buf_t *aad, int naad, const buf_t *in,
                    const buf_t *tag, int taglen, buf_t *out, buf_t *out_tag)
{
    static const buf_t empty = { NULL, 0 };

    if (a->kind == K_SIV) {
        if (iv->n != 0) {
            printf("ERR badreq siv-takes-no-iv\n");
            return -1;
        }
        if (taglen != 16) {
            printf("ERR badreq siv-tag-length-is-16\n");
            return -1;
        }
        return aead_siv(a, enc, key, aad, naad, in, tag, out, out_tag);
    }
    return aead_evp(a, enc, key, iv, naad > 0 ? &aad[0] : &empty, in, tag,
                    taglen, out, out_tag);
}

/* ------------------------------------------------------------------ */
/* ChaCha20                                                           */
/* ------------------------------------------------------------------ */

static int do_chacha20(const req_t *r, buf_t *out)
{
    const algo_t *a = find_algo("chacha20");
    unsigned char iv16[16];
    buf_t ivbuf;

    if (r->key.n != 32) {
        printf("ERR badreq key-length-must-be-32\n");
        return -1;
    }
    if (r->iv.n == 16) {
        if (r->have_counter) {
            printf("ERR badreq counter-must-not-be-given-with-16-byte-iv\n");
            return -1;
        }
        memcpy(iv16, r->iv.p, 16);
    } else if (r->iv.n == 12) {
        uint32_t ctr = r->have_counter ? (uint32_t)r->counter : 0u;
        iv16[0] = (unsigned char)(ctr & 0xffu);
        iv16[1] = (unsigned char)((ctr >> 8) & 0xffu);
        iv16[2] = (unsigned char)((ctr >> 16) & 0xffu);
        iv16[3] = (unsigned char)((ctr >> 24) & 0xffu);
        memcpy(iv16 + 4, r->iv.p, 12);
    } else {
        printf("ERR badreq chacha20-iv-must-be-12-or-16\n");
        return -1;
    }
    ivbuf.p = iv16;
    ivbuf.n = sizeof(iv16);
    return cipher_simple(a, r->dir, &r->key, &ivbuf, &r->in, out);
}

/* ------------------------------------------------------------------ */
/* MAC-style primitives                                               */
/* ------------------------------------------------------------------ */

static int do_poly1305(const req_t *r, buf_t *out)
{
    EVP_MAC *mac = NULL;
    EVP_MAC_CTX *mctx = NULL;
    OSSL_PARAM params[2];
    size_t outl = 0;
    int ok = 0;

    if (r->key.n != 32) {
        printf("ERR badreq poly1305-key-must-be-32\n");
        return -1;
    }
    buf_alloc(out, 16);
    mac = EVP_MAC_fetch(NULL, "POLY1305", NULL);
    if (mac == NULL) {
        printf("ERR unsupported poly1305-not-provided-by-this-openssl\n");
        ERR_clear_error();
        buf_free(out);
        return -1;
    }
    mctx = EVP_MAC_CTX_new(mac);
    if (mctx == NULL)
        die_oom();
    params[0] = OSSL_PARAM_construct_octet_string(OSSL_MAC_PARAM_KEY, r->key.p,
                                                  r->key.n);
    params[1] = OSSL_PARAM_construct_end();
    if (EVP_MAC_init(mctx, NULL, 0, params) != 1)
        goto done;
    if (EVP_MAC_update(mctx, r->in.p, r->in.n) != 1)
        goto done;
    if (EVP_MAC_final(mctx, out->p, &outl, 16) != 1)
        goto done;
    out->n = outl;
    ok = 1;
done:
    if (!ok) {
        print_ossl_error("crypto");
        buf_free(out);
    }
    EVP_MAC_CTX_free(mctx);
    EVP_MAC_free(mac);
    return ok ? 1 : -1;
}

static int do_cmac(const algo_t *a, const req_t *r, buf_t *out)
{
    EVP_MAC *mac = NULL;
    EVP_MAC_CTX *mctx = NULL;
    OSSL_PARAM params[2];
    char ciphername[32];
    size_t outl = 0;
    int ok = 0;

    if (r->key.n != (size_t)a->keylen) {
        printf("ERR badreq key-length-must-be-%d\n", a->keylen);
        return -1;
    }
    buf_alloc(out, 16);
    snprintf(ciphername, sizeof(ciphername), "AES-%d-CBC", a->keylen * 8);
    mac = EVP_MAC_fetch(NULL, "CMAC", NULL);
    if (mac == NULL) {
        printf("ERR unsupported cmac-not-provided-by-this-openssl\n");
        ERR_clear_error();
        buf_free(out);
        return -1;
    }
    mctx = EVP_MAC_CTX_new(mac);
    if (mctx == NULL)
        die_oom();
    params[0] = OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_CIPHER,
                                                 ciphername, 0);
    params[1] = OSSL_PARAM_construct_end();
    if (EVP_MAC_init(mctx, r->key.p, r->key.n, params) != 1)
        goto done;
    if (EVP_MAC_update(mctx, r->in.p, r->in.n) != 1)
        goto done;
    if (EVP_MAC_final(mctx, out->p, &outl, 16) != 1)
        goto done;
    out->n = outl;
    ok = 1;
done:
    if (!ok) {
        print_ossl_error("crypto");
        buf_free(out);
    }
    EVP_MAC_CTX_free(mctx);
    EVP_MAC_free(mac);
    return ok ? 1 : -1;
}

/* GMAC = GCM tag over the associated data with an empty plaintext. */
static int do_gmac(const algo_t *a, const req_t *r, buf_t *out)
{
    EVP_MAC *mac = NULL;
    EVP_MAC_CTX *mctx = NULL;
    OSSL_PARAM params[4];
    char ciphername[32];
    buf_t aad;
    size_t outl = 0;
    int ok = 0;

    if (r->key.n != (size_t)a->keylen) {
        printf("ERR badreq key-length-must-be-%d\n", a->keylen);
        return -1;
    }
    if (r->iv.n != 12) {
        printf("ERR badreq gmac-iv-must-be-12\n");
        return -1;
    }
    aad = r->naad > 0 ? r->aad[0] : (buf_t){ NULL, 0 };
    buf_alloc(out, 16);
    snprintf(ciphername, sizeof(ciphername), "AES-%d-GCM", a->keylen * 8);
    mac = EVP_MAC_fetch(NULL, "GMAC", NULL);
    if (mac == NULL) {
        printf("ERR unsupported gmac-not-provided-by-this-openssl\n");
        ERR_clear_error();
        buf_free(out);
        return -1;
    }
    mctx = EVP_MAC_CTX_new(mac);
    if (mctx == NULL)
        die_oom();
    params[0] = OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_CIPHER,
                                                 ciphername, 0);
    params[1] = OSSL_PARAM_construct_octet_string(OSSL_MAC_PARAM_KEY, r->key.p,
                                                  r->key.n);
    params[2] = OSSL_PARAM_construct_octet_string(OSSL_MAC_PARAM_IV, r->iv.p, 12);
    params[3] = OSSL_PARAM_construct_end();
    if (EVP_MAC_init(mctx, NULL, 0, params) != 1)
        goto done;
    if (aad.n != 0 && EVP_MAC_update(mctx, aad.p, aad.n) != 1)
        goto done;
    if (EVP_MAC_final(mctx, out->p, &outl, 16) != 1)
        goto done;
    out->n = outl;
    ok = 1;
done:
    if (!ok) {
        print_ossl_error("crypto");
        buf_free(out);
    }
    EVP_MAC_CTX_free(mctx);
    EVP_MAC_free(mac);
    return ok ? 1 : -1;
}

/*
 * GHASH(H, A, C) with H = E_K(0^128).
 *
 * OpenSSL does not export standalone GHASH.  GCM defines
 *
 *     tag = GHASH(H, A, C) xor E_K(J0),  J0 = IV || 0^31 || 1
 *
 * so we recover P by decrypting C with GCM (tag not checked), re-encrypt it
 * to obtain the real tag, verify the ciphertext round-trips byte for byte,
 * and xor out E_K(J0) computed with AES-ECB.
 */
static int do_ghash(const req_t *r, buf_t *out)
{
    buf_t j0, ek, pt, ct2, tag, aad;
    EVP_CIPHER *ecb = NULL, *gcm = NULL;
    EVP_CIPHER_CTX *ctx = NULL;
    int outl = 0, outl2 = 0, ok = 0;
    size_t i;

    if (r->key.n != 16) {
        printf("ERR badreq ghash-key-must-be-16\n");
        return -1;
    }
    if (r->iv.n != 12) {
        printf("ERR badreq ghash-iv-must-be-12\n");
        return -1;
    }
    aad = r->naad > 0 ? r->aad[0] : (buf_t){ NULL, 0 };
    buf_alloc(&j0, 16);
    memcpy(j0.p, r->iv.p, 12);
    j0.p[15] = 1;
    buf_alloc(&ek, 16);
    buf_alloc(&pt, r->in.n + 32);
    buf_alloc(&ct2, r->in.n + 32);
    buf_alloc(&tag, 16);

    ecb = EVP_CIPHER_fetch(NULL, "AES-128-ECB", NULL);
    if (ecb == NULL) {
        printf("ERR unsupported aes-128-ecb-missing\n");
        ERR_clear_error();
        goto cleanup;
    }
    ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL)
        die_oom();
    if (EVP_EncryptInit_ex(ctx, ecb, NULL, r->key.p, NULL) != 1)
        goto fail;
    if (EVP_CIPHER_CTX_set_padding(ctx, 0) != 1)
        goto fail;
    if (EVP_EncryptUpdate(ctx, ek.p, &outl, j0.p, 16) != 1)
        goto fail;
    EVP_CIPHER_CTX_free(ctx);
    ctx = NULL;

    gcm = EVP_CIPHER_fetch(NULL, "AES-128-GCM", NULL);
    if (gcm == NULL)
        goto fail;

    /* pass 1: C -> P without checking the tag */
    {
        unsigned char dummy[16];
        memset(dummy, 0, sizeof(dummy));
        ctx = EVP_CIPHER_CTX_new();
        if (ctx == NULL)
            die_oom();
        if (EVP_DecryptInit_ex(ctx, gcm, NULL, NULL, NULL) != 1)
            goto fail;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_IVLEN, 12, NULL) != 1)
            goto fail;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_TAG, 16, dummy) != 1)
            goto fail;
        if (EVP_DecryptInit_ex(ctx, NULL, NULL, r->key.p, r->iv.p) != 1)
            goto fail;
        if (aad.n != 0 &&
            EVP_DecryptUpdate(ctx, NULL, &outl, aad.p, (int)aad.n) != 1)
            goto fail;
        if (EVP_DecryptUpdate(ctx, pt.p, &outl, r->in.p, (int)r->in.n) != 1)
            goto fail;
        pt.n = (size_t)outl;
        EVP_CIPHER_CTX_free(ctx);
        ctx = NULL;
    }

    /* pass 2: P -> C plus the real tag */
    ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL)
        die_oom();
    if (EVP_EncryptInit_ex(ctx, gcm, NULL, NULL, NULL) != 1)
        goto fail;
    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_IVLEN, 12, NULL) != 1)
        goto fail;
    if (EVP_EncryptInit_ex(ctx, NULL, NULL, r->key.p, r->iv.p) != 1)
        goto fail;
    if (aad.n != 0 &&
        EVP_EncryptUpdate(ctx, NULL, &outl, aad.p, (int)aad.n) != 1)
        goto fail;
    if (EVP_EncryptUpdate(ctx, ct2.p, &outl, pt.p, (int)pt.n) != 1)
        goto fail;
    if (EVP_EncryptFinal_ex(ctx, ct2.p + outl, &outl2) != 1)
        goto fail;
    ct2.n = (size_t)outl + (size_t)outl2;
    if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_GET_TAG, 16, tag.p) != 1)
        goto fail;
    EVP_CIPHER_CTX_free(ctx);
    ctx = NULL;

    if (!buf_eq(&ct2, &r->in)) {
        printf("ERR selfcheck ghash-reencryption-mismatch\n");
        goto cleanup;
    }
    buf_alloc(out, 16);
    for (i = 0; i < 16; i++)
        out->p[i] = tag.p[i] ^ ek.p[i];
    ok = 1;

cleanup:
    buf_free(&j0);
    buf_free(&ek);
    buf_free(&pt);
    buf_free(&ct2);
    buf_free(&tag);
    EVP_CIPHER_CTX_free(ctx);
    EVP_CIPHER_free(ecb);
    EVP_CIPHER_free(gcm);
    if (!ok && out->p != NULL)
        buf_free(out);
    return ok ? 1 : -1;
fail:
    print_ossl_error("crypto");
    goto cleanup;
}

static int do_sha256(const req_t *r, buf_t *out)
{
    EVP_MD *md = NULL;
    EVP_MD_CTX *ctx = NULL;
    unsigned int outl = 0;
    int ok = 0;

    buf_alloc(out, 32);
    md = EVP_MD_fetch(NULL, "SHA256", NULL);
    if (md == NULL) {
        printf("ERR unsupported sha256-missing\n");
        ERR_clear_error();
        buf_free(out);
        return -1;
    }
    ctx = EVP_MD_CTX_new();
    if (ctx == NULL)
        die_oom();
    if (EVP_DigestInit_ex(ctx, md, NULL) != 1)
        goto done;
    if (EVP_DigestUpdate(ctx, r->in.p, r->in.n) != 1)
        goto done;
    if (EVP_DigestFinal_ex(ctx, out->p, &outl) != 1)
        goto done;
    out->n = outl;
    ok = 1;
done:
    if (!ok) {
        print_ossl_error("crypto");
        buf_free(out);
    }
    EVP_MD_CTX_free(ctx);
    EVP_MD_free(md);
    return ok ? 1 : -1;
}

static int do_hkdf(const req_t *r, buf_t *out)
{
    EVP_KDF *kdf = NULL;
    EVP_KDF_CTX *kctx = NULL;
    OSSL_PARAM params[5];
    buf_t salt, info;
    int ok = 0;

    if (r->outlen <= 0 || r->outlen > 65536) {
        printf("ERR badreq hkdf-needs-1<=len<=65536\n");
        return -1;
    }
    salt = r->naad > 0 ? r->aad[0] : (buf_t){ NULL, 0 };
    info = r->naad > 1 ? r->aad[1] : (buf_t){ NULL, 0 };
    buf_alloc(out, (size_t)r->outlen);
    kdf = EVP_KDF_fetch(NULL, "HKDF", NULL);
    if (kdf == NULL) {
        printf("ERR unsupported hkdf-missing\n");
        ERR_clear_error();
        buf_free(out);
        return -1;
    }
    kctx = EVP_KDF_CTX_new(kdf);
    if (kctx == NULL)
        die_oom();
    params[0] = OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_DIGEST,
                                                 "SHA256", 0);
    params[1] = OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_KEY, r->key.p,
                                                  r->key.n);
    params[2] = OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, salt.p,
                                                  salt.n);
    params[3] = OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_INFO, info.p,
                                                  info.n);
    params[4] = OSSL_PARAM_construct_end();
    if (EVP_KDF_derive(kctx, out->p, (size_t)r->outlen, params) != 1)
        goto done;
    ok = 1;
done:
    if (!ok) {
        print_ossl_error("crypto");
        buf_free(out);
    }
    EVP_KDF_CTX_free(kctx);
    EVP_KDF_free(kdf);
    return ok ? 1 : -1;
}

/* ------------------------------------------------------------------ */
/* request execution                                                  */
/* ------------------------------------------------------------------ */

static int execute(const req_t *r)
{
    const algo_t *a = find_algo(r->op);
    buf_t out = { NULL, 0 }, tag = { NULL, 0 };
    buf_t check = { NULL, 0 }, check_tag = { NULL, 0 };
    int rc = 1;

    if (a == NULL) {
        printf("ERR badreq unknown-op-%s\n", r->op);
        return 0;
    }

    switch (a->kind) {
    case K_BLOCK:
    case K_STREAM:
    case K_XTS:
        rc = cipher_simple(a, r->dir, &r->key, &r->iv, &r->in, &out);
        if (rc == 1)
            rc = cipher_simple(a, !r->dir, &r->key, &r->iv, &out, &check);
        if (rc == 1 && !buf_eq(&check, &r->in)) {
            printf("ERR selfcheck roundtrip-mismatch\n");
            rc = -1;
        }
        if (rc == 1) {
            printf("OK ");
            print_buf(&out);
            putchar('\n');
        }
        break;

    case K_GCM:
    case K_CCM:
    case K_OCB:
    case K_CHACHA20_POLY:
    case K_SIV: {
        /*
         * SIV consumes the whole associated-data list while the other AEAD
         * modes use only the first component, so pass the array base and let
         * aead_any pick what it needs.
         */
        const buf_t *aad = r->aad;
        int tl = r->taglen != 0 ? r->taglen : a->taglen;

        rc = aead_any(a, r->dir, &r->key, &r->iv, aad, r->naad, &r->in,
                      &r->tag, tl, &out, &tag);
        if (rc == 1 && r->dir) {
            rc = aead_any(a, 0, &r->key, &r->iv, aad, r->naad, &out, &tag,
                          tl, &check, &check_tag);
            if (rc == 1 && !buf_eq(&check, &r->in)) {
                printf("ERR selfcheck roundtrip-mismatch\n");
                rc = -1;
            }
            if (rc == 1) {
                printf("OK ct=");
                print_buf(&out);
                printf(" tag=");
                print_buf(&tag);
                putchar('\n');
            }
        } else if (rc == 1) {
            rc = aead_any(a, 1, &r->key, &r->iv, aad, r->naad, &out, &tag,
                          tl, &check, &check_tag);
            if (rc == 1 && (!buf_eq(&check, &r->in) ||
                            !buf_eq(&check_tag, &tag))) {
                printf("ERR selfcheck reencryption-mismatch\n");
                rc = -1;
            }
            if (rc == 1) {
                printf("OK pt=");
                print_buf(&out);
                putchar('\n');
            }
        }
        break;
    }

    case K_CHACHA20: {
        req_t back = *r;
        rc = do_chacha20(r, &out);
        if (rc == 1) {
            back.in = out;
            back.dir = !r->dir;
            rc = do_chacha20(&back, &check);
        }
        if (rc == 1 && !buf_eq(&check, &r->in)) {
            printf("ERR selfcheck roundtrip-mismatch\n");
            rc = -1;
        }
        if (rc == 1) {
            printf("OK ");
            print_buf(&out);
            putchar('\n');
        }
        break;
    }

    case K_POLY1305:
        rc = do_poly1305(r, &out);
        if (rc == 1) {
            printf("OK ");
            print_buf(&out);
            putchar('\n');
        }
        break;

    case K_CMAC:
        rc = do_cmac(a, r, &out);
        if (rc == 1) {
            printf("OK ");
            print_buf(&out);
            putchar('\n');
        }
        break;

    case K_GMAC:
        rc = do_gmac(a, r, &out);
        if (rc == 1) {
            printf("OK ");
            print_buf(&out);
            putchar('\n');
        }
        break;

    case K_GHASH:
        rc = do_ghash(r, &out);
        if (rc == 1) {
            printf("OK ");
            print_buf(&out);
            putchar('\n');
        }
        break;

    case K_SHA256:
        rc = do_sha256(r, &out);
        if (rc == 1) {
            printf("OK ");
            print_buf(&out);
            putchar('\n');
        }
        break;

    case K_HKDF:
        rc = do_hkdf(r, &out);
        if (rc == 1) {
            printf("OK ");
            print_buf(&out);
            putchar('\n');
        }
        break;
    }

    (void)rc;
    buf_free(&out);
    buf_free(&tag);
    buf_free(&check);
    buf_free(&check_tag);
    return 0;
}

/* ------------------------------------------------------------------ */
/* request parsing                                                    */
/* ------------------------------------------------------------------ */

static void req_init(req_t *r)
{
    memset(r, 0, sizeof(*r));
    r->dir = 1;
}

static void req_free(req_t *r)
{
    int i;
    buf_free(&r->key);
    buf_free(&r->iv);
    for (i = 0; i < r->naad; i++)
        buf_free(&r->aad[i]);
    buf_free(&r->in);
    buf_free(&r->tag);
    r->naad = 0;
}

/* Returns NULL on success, otherwise a short error code. */
static const char *parse_request(char *line, req_t *r)
{
    char *tok, *save = NULL;
    int have_op = 0;

    req_init(r);
    for (tok = strtok_r(line, " \t\r\n", &save); tok != NULL;
         tok = strtok_r(NULL, " \t\r\n", &save)) {
        char *eq;

        if (!have_op) {
            if (strlen(tok) >= sizeof(r->op))
                return "op-name-too-long";
            strcpy(r->op, tok);
            have_op = 1;
            continue;
        }
        eq = strchr(tok, '=');
        if (eq == NULL)
            return "malformed-token";
        *eq = '\0';
        {
            const char *name = tok;
            const char *val = eq + 1;
            size_t vlen = strlen(val);

            if (strcmp(name, "key") == 0) {
                buf_free(&r->key);
                if (!hex_decode(val, vlen, &r->key))
                    return "bad-hex-key";
            } else if (strcmp(name, "iv") == 0) {
                buf_free(&r->iv);
                if (!hex_decode(val, vlen, &r->iv))
                    return "bad-hex-iv";
            } else if (strcmp(name, "aad") == 0) {
                if (r->naad >= MAX_AAD)
                    return "too-many-aad";
                if (!hex_decode(val, vlen, &r->aad[r->naad]))
                    return "bad-hex-aad";
                r->naad++;
            } else if (strcmp(name, "in") == 0) {
                buf_free(&r->in);
                if (!hex_decode(val, vlen, &r->in))
                    return "bad-hex-in";
            } else if (strcmp(name, "tag") == 0) {
                buf_free(&r->tag);
                if (!hex_decode(val, vlen, &r->tag))
                    return "bad-hex-tag";
            } else if (strcmp(name, "taglen") == 0) {
                r->taglen = (int)strtol(val, NULL, 10);
            } else if (strcmp(name, "len") == 0) {
                r->outlen = (int)strtol(val, NULL, 10);
            } else if (strcmp(name, "counter") == 0) {
                r->counter = strtol(val, NULL, 10);
                r->have_counter = 1;
            } else if (strcmp(name, "dir") == 0) {
                if (strcmp(val, "dec") == 0)
                    r->dir = 0;
                else if (strcmp(val, "enc") == 0)
                    r->dir = 1;
                else
                    return "bad-dir";
            } else {
                return "unknown-field";
            }
        }
    }
    if (!have_op)
        return "empty-request";
    return NULL;
}

/* ------------------------------------------------------------------ */
/* deterministic random generation                                    */
/* ------------------------------------------------------------------ */

typedef struct {
    uint64_t s;
} rng_t;

static uint64_t rng_next(rng_t *g)
{
    uint64_t x = g->s;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    g->s = x;
    return x * 2685821657736338717ull;
}

static unsigned rng_below(rng_t *g, unsigned n)
{
    return (unsigned)(rng_next(g) % (uint64_t)n);
}

static void rng_bytes(rng_t *g, unsigned char *p, size_t n)
{
    size_t i;
    for (i = 0; i < n; i++)
        p[i] = (unsigned char)(rng_next(g) & 0xffu);
}

static const size_t LENS[] = {
    0, 1, 2, 15, 16, 17, 31, 32, 33, 63, 64, 65, 127, 128, 129,
    255, 256, 257, 511, 512, 513, 1023, 1024, 1025, 4096, 16384
};
#define NLENS (sizeof(LENS) / sizeof(LENS[0]))

static size_t pick_len(rng_t *g)
{
    return LENS[rng_below(g, (unsigned)NLENS)];
}

static size_t pick_len_multiple(rng_t *g, size_t bs)
{
    size_t n = pick_len(g);
    return n - (n % bs);
}

/* growable string used to render requests back into protocol form */
typedef struct {
    char *p;
    size_t cap;
    size_t len;
} text_t;

static void text_init(text_t *t, size_t cap)
{
    t->p = malloc(cap);
    if (t->p == NULL)
        die_oom();
    t->cap = cap;
    t->len = 0;
    t->p[0] = '\0';
}

static void text_free(text_t *t)
{
    free(t->p);
    t->p = NULL;
    t->cap = t->len = 0;
}

static void text_reserve(text_t *t, size_t extra)
{
    if (t->len + extra + 1 > t->cap) {
        size_t cap = t->cap ? t->cap : 256;
        char *q;
        while (cap < t->len + extra + 1)
            cap *= 2;
        q = realloc(t->p, cap);
        if (q == NULL)
            die_oom();
        t->p = q;
        t->cap = cap;
    }
}

static void text_add(text_t *t, const char *s)
{
    size_t n = strlen(s);
    text_reserve(t, n);
    memcpy(t->p + t->len, s, n);
    t->len += n;
    t->p[t->len] = '\0';
}

static void text_add_hex(text_t *t, const unsigned char *p, size_t n)
{
    static const char hexd[] = "0123456789abcdef";
    size_t i;
    text_reserve(t, n * 2);
    for (i = 0; i < n; i++) {
        t->p[t->len++] = hexd[p[i] >> 4];
        t->p[t->len++] = hexd[p[i] & 0x0f];
    }
    t->p[t->len] = '\0';
}

static void add_field(text_t *t, const char *name, const buf_t *b)
{
    text_add(t, " ");
    text_add(t, name);
    text_add(t, "=");
    if (b->n == 0)
        text_add(t, "-");
    else
        text_add_hex(t, b->p, b->n);
}

static void add_int(text_t *t, const char *name, long v)
{
    char tmp[64];
    snprintf(tmp, sizeof(tmp), " %s=%ld", name, v);
    text_add(t, tmp);
}

static void gen_case(const algo_t *a, rng_t *g, req_t *r)
{
    size_t n;

    req_init(r);
    strcpy(r->op, a->op);
    r->dir = 1;

    {
        size_t klen = (size_t)a->keylen;
        if (a->kind == K_SIV)
            klen *= 2;
        if (a->kind == K_HKDF || a->kind == K_SHA256)
            klen = 32;
        buf_alloc(&r->key, klen);
        rng_bytes(g, r->key.p, klen);
    }

    switch (a->kind) {
    case K_BLOCK:
    case K_STREAM:
    case K_XTS:
        buf_alloc(&r->iv, (size_t)a->ivlen);
        rng_bytes(g, r->iv.p, r->iv.n);
        break;
    case K_GCM:
        n = 1 + rng_below(g, 64);
        buf_alloc(&r->iv, n);
        rng_bytes(g, r->iv.p, n);
        break;
    case K_CCM:
        n = 7 + rng_below(g, 7); /* L = 8 .. 2 */
        buf_alloc(&r->iv, n);
        rng_bytes(g, r->iv.p, n);
        break;
    case K_OCB:
        n = 1 + rng_below(g, 15);
        buf_alloc(&r->iv, n);
        rng_bytes(g, r->iv.p, n);
        break;
    case K_CHACHA20:
        if (rng_below(g, 2) == 0) {
            buf_alloc(&r->iv, 16);
            rng_bytes(g, r->iv.p, 16);
        } else {
            buf_alloc(&r->iv, 12);
            rng_bytes(g, r->iv.p, 12);
            r->counter = (long)(rng_next(g) & 0xffffffffu);
            r->have_counter = 1;
        }
        break;
    case K_CHACHA20_POLY:
    case K_GMAC:
    case K_GHASH:
        buf_alloc(&r->iv, 12);
        rng_bytes(g, r->iv.p, 12);
        break;
    default:
        break;
    }

    /* associated data */
    switch (a->kind) {
    case K_GCM:
    case K_CCM:
    case K_OCB:
    case K_CHACHA20_POLY:
    case K_GMAC:
    case K_GHASH:
        if (rng_below(g, 4) != 0) {
            buf_alloc(&r->aad[0], pick_len(g));
            rng_bytes(g, r->aad[0].p, r->aad[0].n);
            r->naad = 1;
        }
        break;
    case K_SIV: {
        int count = 1 + (int)rng_below(g, 3);
        int i;
        for (i = 0; i < count; i++) {
            buf_alloc(&r->aad[r->naad], pick_len(g) % 129);
            rng_bytes(g, r->aad[r->naad].p, r->aad[r->naad].n);
            r->naad++;
        }
        break;
    }
    case K_HKDF:
        buf_alloc(&r->aad[0], pick_len(g) % 129);
        rng_bytes(g, r->aad[0].p, r->aad[0].n);
        r->naad = 1;
        buf_alloc(&r->aad[1], pick_len(g) % 129);
        rng_bytes(g, r->aad[1].p, r->aad[1].n);
        r->naad = 2;
        r->outlen = 1 + (int)rng_below(g, 128);
        break;
    default:
        break;
    }

    /* payload */
    switch (a->kind) {
    case K_BLOCK:
        buf_alloc(&r->in, pick_len_multiple(g, (size_t)a->blocksize));
        break;
    case K_XTS: {
        size_t l;
        do {
            l = pick_len(g);
        } while (l < 16);
        buf_alloc(&r->in, l);
        break;
    }
    case K_CCM:
    case K_GCM:
    case K_OCB:
        buf_alloc(&r->in, pick_len(g) % 2049);
        break;
    case K_SIV:
        buf_alloc(&r->in, 1 + pick_len(g) % 2048);
        break;
    case K_CHACHA20_POLY:
        buf_alloc(&r->in, pick_len(g) % 2049);
        break;
    case K_HKDF:
        buf_alloc(&r->in, 0);
        break;
    default:
        buf_alloc(&r->in, pick_len(g));
        break;
    }
    rng_bytes(g, r->in.p, r->in.n);

    /* tag length */
    switch (a->kind) {
    case K_GCM: {
        static const int gcm_tags[] = { 4, 8, 12, 13, 14, 15, 16 };
        r->taglen = gcm_tags[rng_below(g, 7)];
        break;
    }
    case K_CCM: {
        static const int ccm_tags[] = { 4, 6, 8, 10, 12, 14, 16 };
        r->taglen = ccm_tags[rng_below(g, 7)];
        break;
    }
    case K_OCB:
    case K_SIV:
    case K_CHACHA20_POLY:
        r->taglen = 16;
        break;
    default:
        r->taglen = 0;
        break;
    }
}

static void render_request(const req_t *r, text_t *t)
{
    int i;

    t->len = 0;
    t->p[0] = '\0';
    text_add(t, r->op);
    if (r->key.p != NULL)
        add_field(t, "key", &r->key);
    if (r->iv.p != NULL && r->iv.n != 0)
        add_field(t, "iv", &r->iv);
    if (r->iv.p != NULL && r->iv.n == 0 && r->have_counter)
        add_field(t, "iv", &r->iv);
    for (i = 0; i < r->naad; i++)
        add_field(t, "aad", &r->aad[i]);
    if (r->in.p != NULL)
        add_field(t, "in", &r->in);
    if (r->tag.p != NULL && r->tag.n != 0)
        add_field(t, "tag", &r->tag);
    if (r->taglen != 0)
        add_int(t, "taglen", r->taglen);
    if (r->outlen != 0)
        add_int(t, "len", r->outlen);
    if (r->have_counter)
        add_int(t, "counter", r->counter);
    if (!r->dir)
        text_add(t, " dir=dec");
}

/* ------------------------------------------------------------------ */
/* main                                                               */
/* ------------------------------------------------------------------ */

static void usage(void)
{
    fprintf(stderr,
            "usage: ossl_oracle [--repeat N --seed S [--algo NAME] [--emit-requests]]\n"
            "       ossl_oracle < requests.txt > responses.txt\n"
            "       ossl_oracle --list\n");
}

int main(int argc, char **argv)
{
    long repeat = -1;
    uint64_t seed = 1;
    const char *only_algo = NULL;
    int emit_requests = 0;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--repeat") == 0 && i + 1 < argc) {
            repeat = strtol(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = (uint64_t)strtoull(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--algo") == 0 && i + 1 < argc) {
            only_algo = argv[++i];
        } else if (strcmp(argv[i], "--emit-requests") == 0) {
            emit_requests = 1;
        } else if (strcmp(argv[i], "--list") == 0) {
            int k;
            for (k = 0; algos[k].op != NULL; k++)
                printf("%s\n", algos[k].op);
            return 0;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            usage();
            return 0;
        } else {
            usage();
            return 2;
        }
    }

    if (repeat >= 0) {
        rng_t g;
        text_t line;
        long k;

        g.s = seed ? seed : 0x9e3779b97f4a7c15ull;
        text_init(&line, 4096);
        if (only_algo != NULL && find_algo(only_algo) == NULL) {
            fprintf(stderr, "unknown algorithm: %s\n", only_algo);
            text_free(&line);
            return 2;
        }
        for (k = 0; k < repeat; k++) {
            const algo_t *a;
            req_t r;

            if (only_algo != NULL) {
                a = find_algo(only_algo);
            } else {
                /* round-robin over every algorithm, deterministic in k */
                int count = 0;
                while (algos[count].op != NULL)
                    count++;
                a = &algos[(size_t)k % (size_t)count];
            }
            gen_case(a, &g, &r);
            if (emit_requests) {
                render_request(&r, &line);
                printf("REQ %s\n", line.p);
                fflush(stdout);
            }
            execute(&r);
            fflush(stdout);
            req_free(&r);
        }
        text_free(&line);
        return 0;
    }

    {
        char *line = NULL;
        size_t cap = 0;
        ssize_t got;

        while ((got = getline(&line, &cap, stdin)) != -1) {
            req_t r;
            const char *err;

            if (got > 0 && line[got - 1] == '\n')
                line[got - 1] = '\0';
            if (line[0] == '\0' || line[0] == '#')
                continue;
            if (strncmp(line, "REQ ", 4) == 0)
                memmove(line, line + 4, strlen(line + 4) + 1);
            err = parse_request(line, &r);
            if (err != NULL) {
                printf("ERR badreq %s\n", err);
                req_free(&r);
                fflush(stdout);
                continue;
            }
            execute(&r);
            req_free(&r);
            fflush(stdout);
        }
        free(line);
    }
    return 0;
}
