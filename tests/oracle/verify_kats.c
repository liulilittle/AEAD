/*
 * verify_kats.c -- recompute every entry in tests/vectors/kat_*.h and assert
 * that the result matches the recorded value.
 *
 * This program is a *consumer* of the KAT headers, exactly like the library
 * test-suite will be.  It is compiled against OpenSSL so that the vectors are
 * checked by an implementation that is independent of the library under test.
 *
 * Build:
 *   gcc -std=c99 -O2 -Wall -Wextra -Werror -I../vectors \
 *       -o verify_kats verify_kats.c -lcrypto
 * Run:
 *   ./verify_kats
 *
 * Exit status 0 and a single "OK <n>" line means every vector passed.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <openssl/evp.h>
#include <openssl/err.h>
#include <openssl/kdf.h>
#include <openssl/core_names.h>
#include <openssl/params.h>

#include "kat_aes.h"
#include "kat_aes_xts.h"
#include "kat_gcm.h"
#include "kat_ccm.h"
#include "kat_eax.h"
#include "kat_ocb.h"
#include "kat_siv.h"
#include "kat_gcmsiv.h"
#include "kat_sm4.h"
#include "kat_camellia.h"
#include "kat_chacha.h"
#include "kat_poly1305.h"
#include "kat_sha256.h"
#include "kat_hkdf.h"

static int g_checked;
static int g_failed;
static int g_skipped;
static int g_rows;          /* KAT rows examined */
static int g_rows_skipped;  /* KAT rows that need an unavailable primitive */
static int g_row_mark;      /* assertions+skips+failures at the current row's start */

/*
 * Per-row guard.  Counting rows alone is not enough: a loop body that is
 * visited but whose verification call has been removed still increments
 * g_rows.  row_begin()/row_end() bracket each row, so a row that produced no
 * assertion, no skip and no failure is reported.  This is exactly the hole
 * that let kat_eax.h / kat_gcmsiv.h look green while being entirely unchecked.
 */
static void row_begin(void)
{
    g_rows++;
    g_row_mark = g_checked + g_skipped + g_failed;
}

static void row_end(const char *id)
{
    if (g_checked + g_skipped + g_failed == g_row_mark) {
        printf("FAIL row verified nothing (no assertion, skip or failure): %s\n",
               id);
        g_failed++;
    }
}

static void hexdump(const unsigned char *p, size_t n, char *out)
{
    static const char d[] = "0123456789abcdef";
    size_t i;
    for (i = 0; i < n; i++) {
        out[i * 2] = d[p[i] >> 4];
        out[i * 2 + 1] = d[p[i] & 0x0f];
    }
    out[n * 2] = '\0';
}

static size_t fromhex(const char *s, unsigned char *out)
{
    size_t n = strlen(s) / 2, i;
    for (i = 0; i < n; i++) {
        unsigned v;
        sscanf(s + i * 2, "%2x", &v);
        out[i] = (unsigned char)v;
    }
    return n;
}

static void report(const char *what, const char *id, const char *got,
                   const char *want)
{
    g_checked++;
    if (strcmp(got, want) != 0) {
        g_failed++;
        printf("FAIL %s [%s]\n  got  %s\n  want %s\n", what, id, got, want);
    }
}

/* ---------------- raw block / stream cipher ---------------------------- */

static void check_raw(const char *algname, const char *keyhex,
                      const char *ivhex, const char *pthex,
                      const char *wanthex, const char *id)
{
    unsigned char key[64], iv[64], pt[1 << 16], out[1 << 16];
    char got[2 * sizeof(out) + 1];
    size_t ivlen = fromhex(ivhex, iv);
    size_t ptlen = fromhex(pthex, pt);
    EVP_CIPHER *c = EVP_CIPHER_fetch(NULL, algname, NULL);
    EVP_CIPHER_CTX *x = EVP_CIPHER_CTX_new();
    int n = 0, n2 = 0;

    fromhex(keyhex, key);

    if (c == NULL) {
        report(algname, id, "<cipher unavailable>", wanthex);
        EVP_CIPHER_CTX_free(x);
        return;
    }
    if (EVP_EncryptInit_ex(x, c, NULL, key, ivlen ? iv : NULL) != 1 ||
        EVP_CIPHER_CTX_set_padding(x, 0) != 1 ||
        EVP_EncryptUpdate(x, out, &n, pt, (int)ptlen) != 1 ||
        EVP_EncryptFinal_ex(x, out + n, &n2) != 1) {
        report(algname, id, "<openssl failure>", wanthex);
        ERR_clear_error();
    } else {
        hexdump(out, (size_t)n + (size_t)n2, got);
        report(algname, id, got, wanthex);
    }
    EVP_CIPHER_CTX_free(x);
    EVP_CIPHER_free(c);
}

/* ---------------- AEAD ------------------------------------------------- */

static void check_aead(const char *algname, const char *keyhex,
                       const char *ivhex, const char *aadhex,
                       const char *pthex, const char *want_ct,
                       const char *want_tag, int taglen, const char *id)
{
    unsigned char key[64], iv[64], aad[1 << 16], pt[1 << 16], out[1 << 16];
    unsigned char tag[16];
    char got[2 * sizeof(out) + 1];
    size_t keylen = fromhex(keyhex, key), ivlen = fromhex(ivhex, iv);
    size_t aadlen = fromhex(aadhex, aad), ptlen = fromhex(pthex, pt);
    EVP_CIPHER *c = EVP_CIPHER_fetch(NULL, algname, NULL);
    EVP_CIPHER_CTX *x = EVP_CIPHER_CTX_new();
    int n = 0, n2 = 0;

    (void)keylen;
    if (c == NULL) {
        report(algname, id, "<cipher unavailable>", want_ct);
        EVP_CIPHER_CTX_free(x);
        return;
    }
    if (taglen <= 0)
        taglen = 16;
    if (EVP_EncryptInit_ex(x, c, NULL, NULL, NULL) != 1 ||
        EVP_CIPHER_CTX_ctrl(x, EVP_CTRL_AEAD_SET_IVLEN, (int)ivlen, NULL) != 1) {
        report(algname, id, "<init failure>", want_ct);
        ERR_clear_error();
        goto out;
    }
    if (strstr(algname, "CCM") != NULL &&
        EVP_CIPHER_CTX_ctrl(x, EVP_CTRL_CCM_SET_TAG, taglen, NULL) != 1) {
        report(algname, id, "<ccm tag failure>", want_ct);
        ERR_clear_error();
        goto out;
    }
    if (EVP_EncryptInit_ex(x, NULL, NULL, key, iv) != 1) {
        report(algname, id, "<key failure>", want_ct);
        ERR_clear_error();
        goto out;
    }
    if (strstr(algname, "CCM") != NULL) {
        int total = 0;
        if (EVP_EncryptUpdate(x, NULL, &total, NULL, (int)ptlen) != 1) {
            report(algname, id, "<ccm length failure>", want_ct);
            ERR_clear_error();
            goto out;
        }
    }
    if (aadlen && EVP_EncryptUpdate(x, NULL, &n, aad, (int)aadlen) != 1) {
        report(algname, id, "<aad failure>", want_ct);
        ERR_clear_error();
        goto out;
    }
    if (EVP_EncryptUpdate(x, out, &n, pt, (int)ptlen) != 1 ||
        EVP_EncryptFinal_ex(x, out + n, &n2) != 1) {
        report(algname, id, "<encrypt failure>", want_ct);
        ERR_clear_error();
        goto out;
    }
    hexdump(out, (size_t)n + (size_t)n2, got);
    report(algname, id, got, want_ct);

    if (EVP_CIPHER_CTX_ctrl(x, EVP_CTRL_AEAD_GET_TAG, taglen, tag) == 1) {
        hexdump(tag, (size_t)taglen, got);
        report(algname, id, got, want_tag);
    } else {
        report(algname, id, "<get tag failure>", want_tag);
        ERR_clear_error();
    }
out:
    EVP_CIPHER_CTX_free(x);
    EVP_CIPHER_free(c);
}

/* ---------------- AES-SIV --------------------------------------------- */

static void check_siv(const char *keyhex, const char *noncehex,
                      const char *ad1hex, const char *ad2hex,
                      const char *pthex, const char *want_ct,
                      const char *want_tag, const char *id)
{
    unsigned char key[64], nonce[64], ad1[1 << 16], ad2[1 << 16], pt[1 << 16];
    unsigned char out[1 << 16], tag[16];
    char got[2 * sizeof(out) + 1];
    size_t keylen = fromhex(keyhex, key), noncelen = fromhex(noncehex, nonce);
    size_t ad1len = fromhex(ad1hex, ad1), ad2len = fromhex(ad2hex, ad2);
    size_t ptlen = fromhex(pthex, pt);
    EVP_CIPHER *c = EVP_CIPHER_fetch(NULL, keylen == 64 ? "AES-256-SIV"
                                     : "AES-128-SIV", NULL);
    EVP_CIPHER_CTX *x = EVP_CIPHER_CTX_new();
    int n = 0, n2 = 0;

    if (c == NULL) {
        report("AES-SIV", id, "<cipher unavailable>", want_ct);
        EVP_CIPHER_CTX_free(x);
        return;
    }
    if (EVP_EncryptInit_ex(x, c, NULL, key, NULL) != 1) {
        report("AES-SIV", id, "<init failure>", want_ct);
        ERR_clear_error();
        goto out;
    }
    /* RFC 5297 A.1 has a single AD; A.2 has AD1, AD2 and the nonce, in that
     * order.  The header records the nonce separately. */
    if (ad1len && EVP_EncryptUpdate(x, NULL, &n, ad1, (int)ad1len) != 1)
        goto fail;
    if (ad2len && EVP_EncryptUpdate(x, NULL, &n, ad2, (int)ad2len) != 1)
        goto fail;
    if (noncelen && EVP_EncryptUpdate(x, NULL, &n, nonce, (int)noncelen) != 1)
        goto fail;
    if (EVP_EncryptUpdate(x, out, &n, pt, (int)ptlen) != 1 ||
        EVP_EncryptFinal_ex(x, out + n, &n2) != 1)
        goto fail;
    hexdump(out, (size_t)n + (size_t)n2, got);
    report("AES-SIV", id, got, want_ct);
    if (EVP_CIPHER_CTX_ctrl(x, EVP_CTRL_AEAD_GET_TAG, 16, tag) == 1) {
        hexdump(tag, 16, got);
        report("AES-SIV", id, got, want_tag);
    } else {
        report("AES-SIV", id, "<get tag failure>", want_tag);
    }
    goto out;
fail:
    report("AES-SIV", id, "<openssl failure>", want_ct);
    ERR_clear_error();
out:
    EVP_CIPHER_CTX_free(x);
    EVP_CIPHER_free(c);
}

/* ---------------- ChaCha20 / Poly1305 -------------------------------- */

static void check_chacha(const char *keyhex, const char *noncehex,
                         const char *pthex, const char *wanthex,
                         long counter, const char *id)
{
    unsigned char key[32], iv[16], pt[1 << 16], out[1 << 16];
    char got[2 * sizeof(out) + 1];
    size_t noncelen = fromhex(noncehex, iv);
    size_t ptlen = fromhex(pthex, pt);
    EVP_CIPHER_CTX *x = EVP_CIPHER_CTX_new();
    int n = 0, n2 = 0;

    fromhex(keyhex, key);
    if (noncelen == 12) {
        unsigned char iv16[16];
        iv16[0] = (unsigned char)(counter & 0xff);
        iv16[1] = (unsigned char)((counter >> 8) & 0xff);
        iv16[2] = (unsigned char)((counter >> 16) & 0xff);
        iv16[3] = (unsigned char)((counter >> 24) & 0xff);
        memcpy(iv16 + 4, iv, 12);
        memcpy(iv, iv16, 16);
    }
    if (EVP_EncryptInit_ex(x, EVP_chacha20(), NULL, key, iv) != 1 ||
        EVP_EncryptUpdate(x, out, &n, pt, (int)ptlen) != 1 ||
        EVP_EncryptFinal_ex(x, out + n, &n2) != 1) {
        report("chacha20", id, "<openssl failure>", wanthex);
        ERR_clear_error();
    } else {
        hexdump(out, (size_t)n + (size_t)n2, got);
        report("chacha20", id, got, wanthex);
    }
    EVP_CIPHER_CTX_free(x);
}

static void check_chacha_poly(const char *keyhex, const char *noncehex,
                              const char *aadhex, const char *pthex,
                              const char *want_ct, const char *want_tag,
                              const char *id)
{
    unsigned char key[32], nonce[12], aad[1 << 16], pt[1 << 16], out[1 << 16];
    unsigned char tag[16];
    char got[2 * sizeof(out) + 1];
    size_t aadlen = fromhex(aadhex, aad), ptlen = fromhex(pthex, pt);
    EVP_CIPHER_CTX *x = EVP_CIPHER_CTX_new();
    int n = 0, n2 = 0;

    fromhex(keyhex, key);
    fromhex(noncehex, nonce);
    if (EVP_EncryptInit_ex(x, EVP_chacha20_poly1305(), NULL, key, nonce) != 1) {
        report("chacha20-poly1305", id, "<init failure>", want_ct);
        ERR_clear_error();
        EVP_CIPHER_CTX_free(x);
        return;
    }
    if (aadlen && EVP_EncryptUpdate(x, NULL, &n, aad, (int)aadlen) != 1) {
        report("chacha20-poly1305", id, "<aad failure>", want_ct);
        ERR_clear_error();
        EVP_CIPHER_CTX_free(x);
        return;
    }
    if (EVP_EncryptUpdate(x, out, &n, pt, (int)ptlen) != 1 ||
        EVP_EncryptFinal_ex(x, out + n, &n2) != 1) {
        report("chacha20-poly1305", id, "<encrypt failure>", want_ct);
        ERR_clear_error();
        EVP_CIPHER_CTX_free(x);
        return;
    }
    hexdump(out, (size_t)n + (size_t)n2, got);
    report("chacha20-poly1305", id, got, want_ct);
    if (EVP_CIPHER_CTX_ctrl(x, EVP_CTRL_AEAD_GET_TAG, 16, tag) == 1) {
        hexdump(tag, 16, got);
        report("chacha20-poly1305", id, got, want_tag);
    } else {
        report("chacha20-poly1305", id, "<get tag failure>", want_tag);
    }
    EVP_CIPHER_CTX_free(x);
}

static void check_poly1305(const char *keyhex, const char *msghex,
                           const char *wanthex, const char *id)
{
    unsigned char key[32], msg[1 << 16], tag[16];
    char got[64];
    size_t msglen = fromhex(msghex, msg);
    EVP_MAC *mac = EVP_MAC_fetch(NULL, "POLY1305", NULL);
    EVP_MAC_CTX *x = EVP_MAC_CTX_new(mac);
    OSSL_PARAM params[2];
    size_t outl = 0;

    fromhex(keyhex, key);
    params[0] = OSSL_PARAM_construct_octet_string(OSSL_MAC_PARAM_KEY, key, 32);
    params[1] = OSSL_PARAM_construct_end();
    if (EVP_MAC_init(x, NULL, 0, params) != 1 ||
        EVP_MAC_update(x, msg, msglen) != 1 ||
        EVP_MAC_final(x, tag, &outl, sizeof(tag)) != 1) {
        report("poly1305", id, "<openssl failure>", wanthex);
        ERR_clear_error();
    } else {
        hexdump(tag, outl, got);
        report("poly1305", id, got, wanthex);
    }
    EVP_MAC_CTX_free(x);
    EVP_MAC_free(mac);
}

/* ---------------- SHA-256 / HKDF ------------------------------------- */

static void check_sha256(const char *msghex, const char *wanthex,
                         const char *id)
{
    static unsigned char msg[1 << 20];
    unsigned char md[32];
    char got[65];
    size_t msglen = fromhex(msghex, msg);
    unsigned int mdlen = 0;

    if (EVP_Digest(msg, msglen, md, &mdlen, EVP_sha256(), NULL) != 1) {
        report("sha256", id, "<openssl failure>", wanthex);
        ERR_clear_error();
        return;
    }
    hexdump(md, mdlen, got);
    report("sha256", id, got, wanthex);
}

static void check_hkdf(const char *ikmhex, const char *salthex,
                       const char *infohex, int L, const char *wanthex,
                       const char *id)
{
    unsigned char ikm[256], salt[256], info[256], out[256];
    char got[512];
    size_t ikmlen = fromhex(ikmhex, ikm), saltlen = fromhex(salthex, salt);
    size_t infolen = fromhex(infohex, info);
    EVP_KDF *kdf = EVP_KDF_fetch(NULL, "HKDF", NULL);
    EVP_KDF_CTX *x = EVP_KDF_CTX_new(kdf);
    OSSL_PARAM params[5];

    params[0] = OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_DIGEST,
                                                 "SHA256", 0);
    params[1] = OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_KEY, ikm,
                                                  ikmlen);
    params[2] = OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, salt,
                                                  saltlen);
    params[3] = OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_INFO, info,
                                                  infolen);
    params[4] = OSSL_PARAM_construct_end();
    if (EVP_KDF_derive(x, out, (size_t)L, params) != 1) {
        report("hkdf-sha256", id, "<openssl failure>", wanthex);
        ERR_clear_error();
    } else {
        hexdump(out, (size_t)L, got);
        report("hkdf-sha256", id, got, wanthex);
    }
    EVP_KDF_CTX_free(x);
    EVP_KDF_free(kdf);
}

/* GB/T 32907-2016 A.2: one million successive single-block encryptions. */
static void check_sm4_iterated(const kat_sm4_t *v)
{
    unsigned char key[16], in[16], out[16];
    char got[33];
    int i, n;
    EVP_CIPHER_CTX *x = EVP_CIPHER_CTX_new();

    fromhex(v->key, key);
    memcpy(in, key, 16);
    if (EVP_EncryptInit_ex(x, EVP_sm4_ecb(), NULL, key, NULL) != 1 ||
        EVP_CIPHER_CTX_set_padding(x, 0) != 1) {
        report("SM4-ECB", v->id, "<openssl failure>", v->ct);
        ERR_clear_error();
        EVP_CIPHER_CTX_free(x);
        return;
    }
    for (i = 0; i < 1000000; i++) {
        if (EVP_EncryptUpdate(x, out, &n, in, 16) != 1) {
            report("SM4-ECB", v->id, "<openssl failure>", v->ct);
            ERR_clear_error();
            EVP_CIPHER_CTX_free(x);
            return;
        }
        memcpy(in, out, 16);
    }
    EVP_CIPHER_CTX_free(x);
    hexdump(out, 16, got);
    report("SM4-ECB", v->id, got, v->ct);
}

/* Camellia-ECB single block, key length derived from the key string. */
static void check_camellia(const kat_camellia_t *v)
{
    unsigned char key[32], in[16], out[16];
    char got[33];
    size_t keylen = fromhex(v->key, key);
    size_t ptlen = fromhex(v->pt, in);
    EVP_CIPHER_CTX *x = EVP_CIPHER_CTX_new();
    const EVP_CIPHER *c = NULL;
    int n = 0;

    if (keylen == 16) {
        c = EVP_camellia_128_ecb();
    } else if (keylen == 24) {
        c = EVP_camellia_192_ecb();
    } else if (keylen == 32) {
        c = EVP_camellia_256_ecb();
    } else {
        report("Camellia", v->id, "<bad key length>", v->ct);
        EVP_CIPHER_CTX_free(x);
        return;
    }
    if (EVP_EncryptInit_ex(x, c, NULL, key, NULL) != 1
        || EVP_CIPHER_CTX_set_padding(x, 0) != 1) {
        report("Camellia", v->id, "<openssl failure>", v->ct);
        ERR_clear_error();
        EVP_CIPHER_CTX_free(x);
        return;
    }
    if (EVP_EncryptUpdate(x, out, &n, in, (int)ptlen) != 1) {
        report("Camellia", v->id, "<openssl failure>", v->ct);
        ERR_clear_error();
        EVP_CIPHER_CTX_free(x);
        return;
    }
    EVP_CIPHER_CTX_free(x);
    hexdump(out, ptlen, got);
    report("Camellia", v->id, got, v->ct);
}

/* CCM with the AAD given as one 16-byte block repeated `rep` times. */
static void check_ccm_repeated_aad(const kat_ccm_t *v, int rep)
{
    unsigned char key[32], iv[16], aad[1 << 16], pt[1 << 12], out[1 << 12];
    unsigned char tag[16];
    char got[2 * sizeof(out) + 1];
    size_t ivlen = fromhex(v->iv, iv);
    size_t blen = fromhex(v->aad, aad), ptlen = fromhex(v->pt, pt);
    EVP_CIPHER *c;

    /* the key must be decoded here: this path does not go through
     * check_aead(), which is where the other CCM rows get their key */
    fromhex(v->key, key);
    c = EVP_CIPHER_fetch(NULL, "AES-128-CCM", NULL);
    EVP_CIPHER_CTX *x = EVP_CIPHER_CTX_new();
    int n = 0, n2 = 0, k;

    if (c == NULL || blen * (size_t)rep > sizeof(aad)) {
        report("AES-128-CCM", v->id, "<cipher unavailable or AAD too large>",
               v->ct);
        EVP_CIPHER_CTX_free(x);
        EVP_CIPHER_free(c);
        return;
    }
    for (k = 1; k < rep; k++)
        memcpy(aad + blen * (size_t)k, aad, blen);
    if (EVP_EncryptInit_ex(x, c, NULL, NULL, NULL) != 1 ||
        EVP_CIPHER_CTX_ctrl(x, EVP_CTRL_AEAD_SET_IVLEN, (int)ivlen, NULL) != 1 ||
        EVP_CIPHER_CTX_ctrl(x, EVP_CTRL_CCM_SET_TAG, v->taglen, NULL) != 1 ||
        EVP_EncryptInit_ex(x, NULL, NULL, key, iv) != 1 ||
        EVP_EncryptUpdate(x, NULL, &n, NULL, (int)ptlen) != 1 ||
        EVP_EncryptUpdate(x, NULL, &n, aad, (int)(blen * (size_t)rep)) != 1 ||
        EVP_EncryptUpdate(x, out, &n, pt, (int)ptlen) != 1 ||
        EVP_EncryptFinal_ex(x, out + n, &n2) != 1) {
        report("AES-128-CCM", v->id, "<openssl failure>", v->ct);
        ERR_clear_error();
        goto out;
    }
    hexdump(out, (size_t)n + (size_t)n2, got);
    report("AES-128-CCM", v->id, got, v->ct);
    if (EVP_CIPHER_CTX_ctrl(x, EVP_CTRL_AEAD_GET_TAG, v->taglen, tag) == 1) {
        hexdump(tag, (size_t)v->taglen, got);
        report("AES-128-CCM", v->id, got, v->tag);
    } else {
        report("AES-128-CCM", v->id, "<get tag failure>", v->tag);
    }
out:
    EVP_CIPHER_CTX_free(x);
    EVP_CIPHER_free(c);
}

/* ---------------- EAX reference implementation -------------------------
 *
 * OpenSSL 3.0.13 does not provide EAX, so it is rebuilt here from primitives
 * OpenSSL does provide (AES-CMAC through EVP_MAC and AES-CTR through EVP) plus
 * the EAX composition from the Bellare-Rogaway-Wagner paper:
 *
 *   N = OMAC_K^0(nonce)
 *   H = OMAC_K^1(AAD)
 *   C = CTR_K^N(M)
 *   T = N xor OMAC_K^2(C) xor H
 *
 * with OMAC_K^t(X) = CMAC(K, [t]_128 || X), where [t]_128 is a 16-byte block
 * whose last byte is t.  The composition is written from the paper, not from
 * the KAT file, so the check is independent.
 */

static int cmac16(const unsigned char *key, int keylen,
                  const unsigned char *msg, size_t msglen,
                  unsigned char out[16])
{
    EVP_MAC *mac = EVP_MAC_fetch(NULL, "CMAC", NULL);
    EVP_MAC_CTX *x;
    OSSL_PARAM params[2];
    char cipher[32];
    size_t outl = 0;
    int ok = 0;

    if (mac == NULL)
        return 0;
    x = EVP_MAC_CTX_new(mac);
    if (x == NULL) {
        EVP_MAC_free(mac);
        return 0;
    }
    snprintf(cipher, sizeof(cipher), "AES-%d-CBC", keylen * 8);
    params[0] = OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_CIPHER, cipher, 0);
    params[1] = OSSL_PARAM_construct_end();
    if (EVP_MAC_init(x, key, (size_t)keylen, params) == 1 &&
        EVP_MAC_update(x, msg, msglen) == 1 &&
        EVP_MAC_final(x, out, &outl, 16) == 1 && outl == 16)
        ok = 1;
    else
        ERR_clear_error();
    EVP_MAC_CTX_free(x);
    EVP_MAC_free(mac);
    return ok;
}

static int omac(const unsigned char *key, int keylen, int t,
                const unsigned char *msg, size_t msglen, unsigned char out[16])
{
    unsigned char *buf = malloc(msglen + 16);
    int ok;

    if (buf == NULL)
        return 0;
    memset(buf, 0, 16);
    buf[15] = (unsigned char)t;
    if (msglen)
        memcpy(buf + 16, msg, msglen);
    ok = cmac16(key, keylen, buf, msglen + 16, out);
    free(buf);
    return ok;
}

static int aes_ctr(const unsigned char *key, int keylen,
                   const unsigned char *iv, const unsigned char *in,
                   size_t n, unsigned char *out)
{
    EVP_CIPHER *c;
    EVP_CIPHER_CTX *x = EVP_CIPHER_CTX_new();
    char name[32];
    int l = 0, l2 = 0, ok = 0;

    snprintf(name, sizeof(name), "AES-%d-CTR", keylen * 8);
    c = EVP_CIPHER_fetch(NULL, name, NULL);
    if (c == NULL || x == NULL) {
        EVP_CIPHER_free(c);
        EVP_CIPHER_CTX_free(x);
        return 0;
    }
    if (EVP_EncryptInit_ex(x, c, NULL, key, iv) == 1 &&
        EVP_EncryptUpdate(x, out, &l, in, (int)n) == 1 &&
        EVP_EncryptFinal_ex(x, out + l, &l2) == 1 &&
        (size_t)(l + l2) == n)
        ok = 1;
    else
        ERR_clear_error();
    EVP_CIPHER_CTX_free(x);
    EVP_CIPHER_free(c);
    return ok;
}

/* Returns 1 on success, 0 on failure, and fills ct (ptlen bytes) and tag. */
static int eax_encrypt(const unsigned char *key, int keylen,
                       const unsigned char *nonce, size_t nlen,
                       const unsigned char *aad, size_t alen,
                       const unsigned char *pt, size_t ptlen,
                       unsigned char *ct, unsigned char tag[16])
{
    unsigned char nblock[16], hblock[16], cblock[16], tmp[16];
    size_t i;

    if (!omac(key, keylen, 0, nonce, nlen, nblock))
        return 0;
    if (!omac(key, keylen, 1, aad, alen, hblock))
        return 0;
    if (ptlen && !aes_ctr(key, keylen, nblock, pt, ptlen, ct))
        return 0;
    if (!omac(key, keylen, 2, ct, ptlen, cblock))
        return 0;
    for (i = 0; i < 16; i++)
        tag[i] = (unsigned char)(nblock[i] ^ cblock[i] ^ hblock[i]);
    (void)tmp;
    return 1;
}

/* ---------------- POLYVAL / AES-GCM-SIV reference ----------------------
 *
 * OpenSSL 3.0.13 has no AES-GCM-SIV and no POLYVAL, so both are implemented
 * here from RFC 8452: POLYVAL is a field multiplication in GF(2^128) modulo
 * x^128 + x^127 + x^126 + x^121 + 1 with *little-endian* bit order (the
 * opposite of GHASH), and the AEAD is the RFC's key schedule, counter-mode
 * encryption and tag construction.  AES itself still comes from OpenSSL.
 *
 * Self-test: the RFC publishes intermediate POLYVAL values, which main()
 * checks before the KAT sweep, so a wrong field implementation cannot pass
 * silently.
 */

typedef struct {
    uint64_t w[2];
} u128_t;

static void bytes_to_u128(const unsigned char b[16], u128_t *v)
{
    int i;
    v->w[0] = v->w[1] = 0;
    for (i = 7; i >= 0; i--) {
        v->w[0] = (v->w[0] << 8) | b[i];
        v->w[1] = (v->w[1] << 8) | b[i + 8];
    }
}

static void u128_to_bytes(const u128_t *v, unsigned char b[16])
{
    int i;
    for (i = 0; i < 8; i++) {
        b[i] = (unsigned char)(v->w[0] >> (8 * i));
        b[i + 8] = (unsigned char)(v->w[1] >> (8 * i));
    }
}

static int u128_bit(const u128_t *v, int i)
{
    if (i < 64)
        return (int)((v->w[0] >> i) & 1u);
    return (int)((v->w[1] >> (i - 64)) & 1u);
}

static void u128_xor(u128_t *a, const u128_t *b)
{
    a->w[0] ^= b->w[0];
    a->w[1] ^= b->w[1];
}

/* Carry-less product of two 128-bit values, returned as 256 bits. */
static void clmul(const u128_t *a, const u128_t *b, uint64_t out[4])
{
    int i, j;
    memset(out, 0, 4 * sizeof(uint64_t));
    for (i = 0; i < 128; i++) {
        if (!u128_bit(b, i))
            continue;
        for (j = 0; j < 128; j++) {
            if (!u128_bit(a, j))
                continue;
            {
                int k = i + j;
                out[k / 64] ^= (uint64_t)1 << (k % 64);
            }
        }
    }
}

/* Reduce a 256-bit polynomial modulo x^128 + x^127 + x^126 + x^121 + 1.
 *
 * x^128 = x^127 + x^126 + x^121 + 1, so for i >= 128 the term x^i becomes
 * x^(i-1) + x^(i-2) + x^(i-7) + x^(i-128).  Every target is below i, so a
 * descending pass over the 256-bit accumulator is enough.
 */
static void gf_reduce(uint64_t v[4], u128_t *out)
{
    int i;

    for (i = 255; i >= 128; i--) {
        if (!((v[i / 64] >> (i % 64)) & 1u))
            continue;
        v[i / 64] ^= (uint64_t)1 << (i % 64);
        v[(i - 1) / 64] ^= (uint64_t)1 << ((i - 1) % 64);
        v[(i - 2) / 64] ^= (uint64_t)1 << ((i - 2) % 64);
        v[(i - 7) / 64] ^= (uint64_t)1 << ((i - 7) % 64);
        v[(i - 128) / 64] ^= (uint64_t)1 << ((i - 128) % 64);
    }
    out->w[0] = v[0];
    out->w[1] = v[1];
}

static void gf_mul(const u128_t *a, const u128_t *b, u128_t *out)
{
    uint64_t prod[4];
    clmul(a, b, prod);
    gf_reduce(prod, out);
}

/* dot(a, b) = a * b * x^-128, with x^-128 = x^127+x^124+x^121+x^114+1. */
static void polyval_dot(const u128_t *a, const u128_t *b, u128_t *out)
{
    static const int inv_bits[] = { 127, 124, 121, 114, 0 };
    u128_t prod, xinv;
    int i;

    gf_mul(a, b, &prod);
    xinv.w[0] = xinv.w[1] = 0;
    for (i = 0; i < (int)(sizeof(inv_bits) / sizeof(inv_bits[0])); i++)
        xinv.w[inv_bits[i] / 64] ^= (uint64_t)1 << (inv_bits[i] % 64);
    gf_mul(&prod, &xinv, out);
}

/* POLYVAL(H, data) where data is a whole number of 16-byte blocks. */
static void polyval(const unsigned char h[16], const unsigned char *data,
                    size_t blocks, unsigned char out[16])
{
    u128_t s, hv, x;
    size_t i;

    bytes_to_u128(h, &hv);
    s.w[0] = s.w[1] = 0;
    for (i = 0; i < blocks; i++) {
        bytes_to_u128(data + i * 16, &x);
        u128_xor(&s, &x);
        polyval_dot(&s, &hv, &s);
    }
    u128_to_bytes(&s, out);
}

static int aes_ecb_block(const unsigned char *key, int keylen,
                         const unsigned char in[16], unsigned char out[16])
{
    EVP_CIPHER *c;
    EVP_CIPHER_CTX *x = EVP_CIPHER_CTX_new();
    char name[32];
    int l = 0, l2 = 0, ok = 0;

    snprintf(name, sizeof(name), "AES-%d-ECB", keylen * 8);
    c = EVP_CIPHER_fetch(NULL, name, NULL);
    if (c == NULL || x == NULL) {
        EVP_CIPHER_free(c);
        EVP_CIPHER_CTX_free(x);
        return 0;
    }
    if (EVP_EncryptInit_ex(x, c, NULL, key, NULL) == 1 &&
        EVP_CIPHER_CTX_set_padding(x, 0) == 1 &&
        EVP_EncryptUpdate(x, out, &l, in, 16) == 1 &&
        EVP_EncryptFinal_ex(x, out + l, &l2) == 1 && l == 16)
        ok = 1;
    else
        ERR_clear_error();
    EVP_CIPHER_CTX_free(x);
    EVP_CIPHER_free(c);
    return ok;
}

/*
 * RFC 8452 counter mode: the counter is the first 32 bits of the block
 * interpreted as a little-endian integer, incremented and wrapped modulo
 * 2^32.  OpenSSL's AES-CTR increments the whole 128-bit block as a big-endian
 * integer, so it cannot be used here; the keystream blocks are produced with
 * AES-ECB instead.
 */
static int gcmsiv_ctr(const unsigned char *key, int keylen,
                      const unsigned char initial[16],
                      const unsigned char *in, size_t n, unsigned char *out)
{
    unsigned char block[16], ks[16];
    size_t done = 0;
    uint32_t ctr;

    memcpy(block, initial, 16);
    ctr = (uint32_t)block[0] | ((uint32_t)block[1] << 8) |
          ((uint32_t)block[2] << 16) | ((uint32_t)block[3] << 24);
    while (done < n) {
        size_t todo = n - done < 16 ? n - done : 16;
        size_t j;

        if (!aes_ecb_block(key, keylen, block, ks))
            return 0;
        for (j = 0; j < todo; j++)
            out[done + j] = (unsigned char)(in[done + j] ^ ks[j]);
        done += todo;
        ctr++;
        block[0] = (unsigned char)(ctr & 0xff);
        block[1] = (unsigned char)((ctr >> 8) & 0xff);
        block[2] = (unsigned char)((ctr >> 16) & 0xff);
        block[3] = (unsigned char)((ctr >> 24) & 0xff);
    }
    return 1;
}

static int gcmsiv_derive(const unsigned char *kgk, int kgklen,
                         const unsigned char nonce[12],
                         unsigned char auth_key[16], unsigned char enc_key[32])
{
    int i, blocks = (kgklen == 32) ? 6 : 4;
    unsigned char block[16], out[16];

    for (i = 0; i < blocks; i++) {
        block[0] = (unsigned char)(i & 0xff);
        block[1] = (unsigned char)((i >> 8) & 0xff);
        block[2] = (unsigned char)((i >> 16) & 0xff);
        block[3] = (unsigned char)((i >> 24) & 0xff);
        memcpy(block + 4, nonce, 12);
        if (!aes_ecb_block(kgk, kgklen, block, out))
            return 0;
        if (i < 2)
            memcpy(auth_key + i * 8, out, 8);
        else
            memcpy(enc_key + (i - 2) * 8, out, 8);
    }
    return 1;
}

static int gcmsiv_encrypt(const unsigned char *kgk, int kgklen,
                          const unsigned char nonce[12],
                          const unsigned char *aad, size_t alen,
                          const unsigned char *pt, size_t ptlen,
                          unsigned char *ct, unsigned char tag[16])
{
    unsigned char auth_key[16], enc_key[32];
    unsigned char *mac_in;
    unsigned char length_block[16], s[16], ctr[16];
    size_t aad_pad = (alen + 15) / 16 * 16;
    size_t pt_pad = (ptlen + 15) / 16 * 16;
    size_t total = aad_pad + pt_pad + 16;
    size_t i;
    uint64_t abits = (uint64_t)alen * 8, pbits = (uint64_t)ptlen * 8;

    if (kgklen != 16 && kgklen != 32)
        return 0;
    if (!gcmsiv_derive(kgk, kgklen, nonce, auth_key, enc_key))
        return 0;

    mac_in = calloc(total ? total : 1, 1);
    if (mac_in == NULL)
        return 0;
    if (alen)
        memcpy(mac_in, aad, alen);
    if (ptlen)
        memcpy(mac_in + aad_pad, pt, ptlen);
    for (i = 0; i < 8; i++) {
        length_block[i] = (unsigned char)(abits >> (8 * i));
        length_block[8 + i] = (unsigned char)(pbits >> (8 * i));
    }
    memcpy(mac_in + aad_pad + pt_pad, length_block, 16);
    polyval(auth_key, mac_in, total / 16, s);
    free(mac_in);

    for (i = 0; i < 12; i++)
        s[i] ^= nonce[i];
    s[15] &= 0x7f;
    if (!aes_ecb_block(enc_key, kgklen, s, tag))
        return 0;

    memcpy(ctr, tag, 16);
    ctr[15] |= 0x80;
    if (ptlen && !gcmsiv_ctr(enc_key, kgklen, ctr, pt, ptlen, ct))
        return 0;
    return 1;
}

/* ---------------- SHA-256 / HKDF ------------------------------------- */
/* SHA-256 over a repeated single byte, for the 1,000,000 x 'a' vector.
 * The spec is "<hex byte>:<count>". */
static void check_sha256_repeat(const char *spec, const char *wanthex,
                                const char *id)
{
    static unsigned char msg[1000000];
    unsigned char md[32];
    char got[65];
    unsigned int mdlen = 0;
    unsigned long count;
    unsigned value = 0;
    size_t i;

    if (sscanf(spec, "%2x:%lu", &value, &count) != 2 ||
        count > sizeof(msg)) {
        report("sha256", id, "<bad repeat spec>", wanthex);
        return;
    }
    for (i = 0; i < (size_t)count; i++)
        msg[i] = (unsigned char)value;
    if (EVP_Digest(msg, (size_t)count, md, &mdlen, EVP_sha256(), NULL) != 1) {
        report("sha256", id, "<openssl failure>", wanthex);
        ERR_clear_error();
        return;
    }
    hexdump(md, mdlen, got);
    report("sha256", id, got, wanthex);
}

/* ---------------- EAX / GCM-SIV drivers ------------------------------- */

static void check_eax(const char *keyhex, const char *noncehex,
                      const char *aadhex, const char *pthex,
                      const char *want_ct, const char *want_tag,
                      const char *id)
{
    unsigned char key[32], nonce[1 << 12], aad[1 << 16], pt[1 << 16];
    unsigned char ct[1 << 16], tag[16];
    char got[2 * sizeof(ct) + 1];
    size_t keylen = fromhex(keyhex, key);
    size_t nlen = fromhex(noncehex, nonce);
    size_t alen = fromhex(aadhex, aad);
    size_t ptlen = fromhex(pthex, pt);

    if (!eax_encrypt(key, (int)keylen, nonce, nlen, aad, alen, pt, ptlen,
                     ct, tag)) {
        report("eax", id, "<reference implementation failure>", want_ct);
        return;
    }
    hexdump(ct, ptlen, got);
    report("eax", id, got, want_ct);
    hexdump(tag, 16, got);
    report("eax", id, got, want_tag);
}

static void check_gcmsiv(const char *keyhex, const char *noncehex,
                         const char *aadhex, const char *pthex,
                         const char *want_ct, const char *want_tag,
                         const char *id)
{
    unsigned char key[32], nonce[12], aad[1 << 16], pt[1 << 16];
    unsigned char ct[1 << 16], tag[16];
    char got[2 * sizeof(ct) + 1];
    size_t keylen = fromhex(keyhex, key);
    size_t alen = fromhex(aadhex, aad);
    size_t ptlen = fromhex(pthex, pt);

    fromhex(noncehex, nonce);
    if (!gcmsiv_encrypt(key, (int)keylen, nonce, aad, alen, pt, ptlen, ct,
                        tag)) {
        report("aes-gcm-siv", id, "<reference implementation failure>",
               want_ct);
        return;
    }
    hexdump(ct, ptlen, got);
    report("aes-gcm-siv", id, got, want_ct);
    hexdump(tag, 16, got);
    report("aes-gcm-siv", id, got, want_tag);
}

/* RFC 8452 publishes intermediate POLYVAL values; check them before the KAT
 * sweep so that a broken field implementation cannot pass silently. */
static void selfcheck_polyval(void)
{
    /* RFC 8452 C.1, plaintext 8 bytes: H = record authentication key,
     * input = padded plaintext || length block. */
    unsigned char h[16], data[32], out[16];
    char got[33];

    fromhex("d9b360279694941ac5dbc6987ada7377", h);
    fromhex("0100000000000000000000000000000000000000000000004000000000000000",
            data);
    polyval(h, data, 2, out);
    hexdump(out, 16, got);
    report("polyval", "RFC 8452 C.1 POLYVAL result",
           got, "eb93b7740962c5e49d2a90a7dc5cec74");

    fromhex("0100000000000000000000000000000002000000000000000000000000000000"
            "00000000000000000001000000000000", data);
    polyval(h, data, 3, out);
    hexdump(out, 16, got);
    report("polyval", "RFC 8452 C.1 32-byte POLYVAL result",
           got, "ce6edc9a50b36d9a98986bbf6a261c3b");
}

/* Records a KAT row that this build cannot verify, so the transcript lists
 * every skip instead of hiding it behind a count. */
static void skip_row(const char *reason, const char *id)
{
    printf("SKIPROW %s [%s]\n", reason, id);
}

/* ---------------- drivers -------------------------------------------- */

int main(void)
{
    int expected_rows;
    int i;

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        char alg[32];
        int bits = (int)strlen(v->key) * 4;
        const char *mode = v->extra;
        if (strcmp(mode, "ECB single block") == 0)
            snprintf(alg, sizeof(alg), "AES-%d-ECB", bits);
        else if (strcmp(mode, "CFB128") == 0)
            snprintf(alg, sizeof(alg), "AES-%d-CFB", bits);
        else
            snprintf(alg, sizeof(alg), "AES-%d-%s", bits, mode);
        row_begin();
        check_raw(alg, v->key, v->iv, v->pt, v->ct, v->id);
        row_end(v->id);
    }

    for (i = 0; i < KAT_XTS_COUNT; i++) {
        row_begin();
        const kat_xts_t *v = &kat_xts[i];
        char alg[32];
        snprintf(alg, sizeof(alg), "AES-%d-XTS", (int)strlen(v->key) * 2);
        check_raw(alg, v->key, v->iv, v->pt, v->ct, v->id);
        row_end(v->id);
    }

    for (i = 0; i < KAT_CAMELLIA_COUNT; i++) {
        row_begin();
        check_camellia(&kat_camellia[i]);
        row_end(kat_camellia[i].id);
    }

    for (i = 0; i < KAT_GCM_COUNT; i++) {
        row_begin();
        const kat_gcm_t *v = &kat_gcm[i];
        char alg[32];
        snprintf(alg, sizeof(alg), "AES-%d-GCM", (int)strlen(v->key) * 4);
        check_aead(alg, v->key, v->iv, v->aad, v->pt, v->ct, v->tag,
                   v->taglen, v->id);
        row_end(v->id);
    }

    for (i = 0; i < KAT_CCM_COUNT; i++) {
        row_begin();
        const kat_ccm_t *v = &kat_ccm[i];
        int rep = 1;
        /* Example 4 stores its 64 KiB AAD as a repeated 16-byte pattern; see
         * vectors_index.md. */
        if (sscanf(v->extra, "CCM aad-repeat=%d", &rep) == 1 && rep > 1)
            check_ccm_repeated_aad(v, rep);
        else
            check_aead("AES-128-CCM", v->key, v->iv, v->aad, v->pt, v->ct,
                       v->tag, v->taglen, v->id);
        row_end(v->id);
    }

    for (i = 0; i < KAT_OCB_COUNT; i++) {
        row_begin();
        const kat_ocb_t *v = &kat_ocb[i];
        char alg[32];
        if (v->taglen != 16) {
            /*
             * OpenSSL 3.0 fixes the OCB tag at 16 bytes (probe-openssl.c
             * records that every shorter length is rejected), so the RFC 7253
             * 96-bit vector cannot be checked here.  gen-kats.py verifies it
             * with pycryptodome.
             */
            g_skipped++;
            g_rows_skipped++;
            skip_row("OCB tag length != 16 (OpenSSL 3.0 fixes it at 16)", v->id);
            row_end(v->id);
            continue;
        }
        snprintf(alg, sizeof(alg), "AES-%d-OCB", (int)strlen(v->key) * 4);
        check_aead(alg, v->key, v->iv, v->aad, v->pt, v->ct, v->tag,
                   v->taglen, v->id);
        row_end(v->id);
    }

    for (i = 0; i < KAT_SIV_COUNT; i++) {
        row_begin();
        const kat_siv_t *v = &kat_siv[i];
        check_siv(v->key, v->iv, v->aad, v->aad2, v->pt, v->ct, v->tag,
                  v->id);
        row_end(v->id);
    }

    for (i = 0; i < KAT_SM4_COUNT; i++) {
        row_begin();
        const kat_sm4_t *v = &kat_sm4[i];
        if (strcmp(v->extra, "SM4-ECB") == 0) {
            if (strstr(v->id, "1,000,000") != NULL) {
                check_sm4_iterated(v);
            } else {
                check_raw("SM4-ECB", v->key, v->iv, v->pt, v->ct, v->id);
            }
        } else if (strcmp(v->extra, "SM4-GCM") == 0 ||
                   strcmp(v->extra, "SM4-CCM") == 0) {
            /*
             * OpenSSL 3.0.13 has no SM4-GCM / SM4-CCM provider, so these two
             * RFC 8998 vectors are verified by gen-kats.py instead: GCM with
             * the `cryptography` package, CCM by reconstructing CCM on top of
             * the OpenSSL SM4 block cipher.
             */
            g_skipped++;
            g_rows_skipped++;
            skip_row("SM4-GCM / SM4-CCM not provided by OpenSSL 3.0.13",
                     v->id);
        }
        row_end(v->id);
    }

    for (i = 0; i < KAT_CHACHA_COUNT; i++) {
        row_begin();
        const kat_chacha_t *v = &kat_chacha[i];
        long counter = v->extra && strncmp(v->extra, "counter=", 8) == 0
                           ? strtol(v->extra + 8, NULL, 10) : 0;
        if (strcmp(v->extra, "Poly1305") == 0) {
            check_poly1305(v->key, v->pt, v->ct, v->id);
        } else if (strcmp(v->extra, "ChaCha20-Poly1305") == 0) {
            check_chacha_poly(v->key, v->iv, v->aad, v->pt, v->ct, v->tag,
                              v->id);
        } else if (strncmp(v->extra, "XChaCha20", 9) == 0) {
            /* OpenSSL has no XChaCha20; gen-kats.py verifies these with
             * pycryptodome. */
            g_skipped++;
            g_rows_skipped++;
            skip_row("XChaCha20 not provided by OpenSSL 3.0.13", v->id);
        } else {
            check_chacha(v->key, v->iv, v->pt, v->ct, counter, v->id);
        }
        row_end(v->id);
    }

    for (i = 0; i < KAT_EAX_COUNT; i++) {
        row_begin();
        const kat_eax_t *v = &kat_eax[i];
        check_eax(v->key, v->iv, v->aad, v->pt, v->ct, v->tag, v->id);
        row_end(v->id);
    }

    selfcheck_polyval();
    for (i = 0; i < KAT_GCMSIV_COUNT; i++) {
        row_begin();
        const kat_gcmsiv_t *v = &kat_gcmsiv[i];
        check_gcmsiv(v->key, v->iv, v->aad, v->pt, v->ct, v->tag, v->id);
        row_end(v->id);
    }

    for (i = 0; i < KAT_POLY1305_COUNT; i++) {
        row_begin();
        const kat_poly1305_t *v = &kat_poly1305[i];
        check_poly1305(v->key, v->pt, v->ct, v->id);
        row_end(v->id);
    }

    for (i = 0; i < KAT_SHA256_COUNT; i++) {
        row_begin();
        const kat_sha256_t *v = &kat_sha256[i];
        if (strncmp(v->extra, "SHA-256 repeat=", 15) == 0) {
            check_sha256_repeat(v->extra + 15, v->ct, v->id);
        } else {
            check_sha256(v->pt, v->ct, v->id);
        }
        row_end(v->id);
    }

    for (i = 0; i < KAT_HKDF_COUNT; i++) {
        row_begin();
        const kat_hkdf_t *v = &kat_hkdf[i];
        int L = atoi(v->extra + 2);
        check_hkdf(v->key, v->aad, v->aad2, L, v->ct, v->id);
        row_end(v->id);
    }

    /*
     * Self-guard: the loop bodies above must visit exactly the number of rows
     * the headers declare.  Without this, a truncated or deleted loop still
     * prints OK -- which is precisely the bug class that let kat_eax.h and
     * kat_gcmsiv.h go unchecked while the run looked green.
     */
    expected_rows = KAT_AES_COUNT + KAT_XTS_COUNT + KAT_GCM_COUNT +
                    KAT_CCM_COUNT + KAT_EAX_COUNT + KAT_OCB_COUNT +
                    KAT_SIV_COUNT + KAT_GCMSIV_COUNT + KAT_SM4_COUNT +
                    KAT_CAMELLIA_COUNT +
                    KAT_CHACHA_COUNT + KAT_POLY1305_COUNT +
                    KAT_SHA256_COUNT + KAT_HKDF_COUNT;
    if (g_rows != expected_rows) {
        printf("FAIL row accounting: visited %d rows but headers declare %d "
               "(a loop is missing or truncated)\n", g_rows, expected_rows);
        g_failed++;
    }
    /*
     * g_checked counts *assertions* (a row usually yields a ct assertion and a
     * tag assertion), so it is deliberately not equated to the row count.
     * The invariant that does matter: every row that was not explicitly
     * skipped must have produced at least one assertion.  Together with the
     * g_rows check above this closes the "row visited but nothing verified"
     * hole, which is the same bug class as a deleted loop body.
     */
    if (g_checked < g_rows - g_rows_skipped) {
        printf("FAIL assertion accounting: %d checked < %d non-skipped rows "
               "(%d skipped of %d visited)\n",
               g_checked, g_rows - g_rows_skipped, g_rows_skipped, g_rows);
        g_failed++;
    }
    if (g_failed != 0) {
        printf("FAILED %d of %d checks (%d skipped)\n", g_failed, g_checked,
               g_skipped);
        return 1;
    }
    printf("OK %d\n", g_checked);
    printf("ROWS %d checked, %d skipped, %d total\n",
           g_rows - g_rows_skipped, g_rows_skipped, g_rows);
    if (g_skipped)
        printf("SKIP %d assertions (primitives this OpenSSL build does not "
               "provide: OCB 96-bit tag, SM4-GCM, SM4-CCM, XChaCha20)\n",
               g_skipped);
    return 0;
}
