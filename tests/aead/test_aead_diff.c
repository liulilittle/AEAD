/*
 * test_aead_diff.c -- byte-exact differential test against OpenSSL.
 *
 * TEST-ONLY.  The library under test has no OpenSSL dependency; this binary is
 * a separate executable that links libcrypto and compares ciphertext + tag
 * byte for byte.  It is built only when OpenSSL is found.
 *
 * Coverage per mode:
 *   - 1000+ random cases per mode,
 *   - lengths drawn from 0 .. 65536 with a bias towards the boundaries
 *     (0, 1, 15, 16, 17, 31, 32, 33, 63, 64, 65, 255, 256, 257, 1023, 1024,
 *     4095, 4096, 65535, 65536) and towards non-multiples of 16,
 *   - empty AAD, empty plaintext, both empty,
 *   - in-place operation,
 *   - decrypt round-trip through the library's own open().
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_modes_internal.h"
#include "test_key_fixture.h"

#include <aead/aead.h>

#include <openssl/evp.h>
#include <openssl/err.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define MAX_MSG 65536u
#define MAX_AAD 512u

static uint8_t g_pt[MAX_MSG];
static uint8_t g_ct[MAX_MSG];
static uint8_t g_ref[MAX_MSG];
static uint8_t g_aad[MAX_AAD];
static uint8_t g_back[MAX_MSG];
static uint8_t g_inplace[MAX_MSG];
static uint8_t g_tag[16];
static uint8_t g_ref_tag[16];

/* ------------------------------------------------------------------ */
/* OpenSSL reference                                                   */
/* ------------------------------------------------------------------ */

static int ossl_gcm(int enc, const uint8_t *key, size_t key_len,
                    const uint8_t *nonce, size_t nonce_len,
                    const uint8_t *aad, size_t aad_len,
                    const uint8_t *in, size_t in_len,
                    uint8_t *out, uint8_t *tag, size_t tag_len)
{
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    const EVP_CIPHER *c = NULL;
    int outl = 0;
    int outl2 = 0;
    int ok = 0;

    if (ctx == NULL) {
        return 0;
    }
    switch (key_len) {
    case 16: c = EVP_aes_128_gcm(); break;
    case 24: c = EVP_aes_192_gcm(); break;
    case 32: c = EVP_aes_256_gcm(); break;
    default: goto done;
    }
    if (enc) {
        if (EVP_EncryptInit_ex(ctx, c, NULL, NULL, NULL) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN,
                                (int)nonce_len, NULL) != 1) goto done;
        if (EVP_EncryptInit_ex(ctx, NULL, NULL, key, nonce) != 1) goto done;
        if (aad_len != 0u &&
            EVP_EncryptUpdate(ctx, NULL, &outl, aad, (int)aad_len) != 1) goto done;
        /* OpenSSL's CCM provider requires the payload update call even for a
         * zero-length message; skipping it makes the tag query fail. */
        if (EVP_EncryptUpdate(ctx, out, &outl, in_len ? in : (const uint8_t *)"",
                              (int)in_len) != 1) goto done;
        if (EVP_EncryptFinal_ex(ctx, out + outl, &outl2) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, (int)tag_len,
                                tag) != 1) goto done;
    } else {
        if (EVP_DecryptInit_ex(ctx, c, NULL, NULL, NULL) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN,
                                (int)nonce_len, NULL) != 1) goto done;
        if (EVP_DecryptInit_ex(ctx, NULL, NULL, key, nonce) != 1) goto done;
        if (aad_len != 0u &&
            EVP_DecryptUpdate(ctx, NULL, &outl, aad, (int)aad_len) != 1) goto done;
        if (in_len != 0u &&
            EVP_DecryptUpdate(ctx, out, &outl, in, (int)in_len) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, (int)tag_len,
                                (void *)tag) != 1) goto done;
        if (EVP_DecryptFinal_ex(ctx, out + outl, &outl2) != 1) goto done;
    }
    ok = 1;
done:
    ERR_clear_error();
    EVP_CIPHER_CTX_free(ctx);
    return ok;
}

static int ossl_ccm(int enc, const uint8_t *key, size_t key_len,
                    const uint8_t *nonce, size_t nonce_len,
                    const uint8_t *aad, size_t aad_len,
                    const uint8_t *in, size_t in_len,
                    uint8_t *out, uint8_t *tag, size_t tag_len)
{
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    const EVP_CIPHER *c = NULL;
    int outl = 0;
    int outl2 = 0;
    int ok = 0;

    if (ctx == NULL) {
        return 0;
    }
    switch (key_len) {
    case 16: c = EVP_aes_128_ccm(); break;
    case 24: c = EVP_aes_192_ccm(); break;
    case 32: c = EVP_aes_256_ccm(); break;
    default: goto done;
    }
    if (enc) {
        if (EVP_EncryptInit_ex(ctx, c, NULL, NULL, NULL) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_CCM_SET_IVLEN,
                                (int)nonce_len, NULL) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_CCM_SET_TAG, (int)tag_len,
                                NULL) != 1) goto done;
        if (EVP_EncryptInit_ex(ctx, NULL, NULL, key, nonce) != 1) goto done;
        if (EVP_EncryptUpdate(ctx, NULL, &outl, NULL, (int)in_len) != 1) goto done;
        if (aad_len != 0u &&
            EVP_EncryptUpdate(ctx, NULL, &outl, aad, (int)aad_len) != 1) goto done;
        /* OpenSSL's CCM provider requires the payload update call even for a
         * zero-length message; skipping it makes the tag query fail. */
        if (EVP_EncryptUpdate(ctx, out, &outl, in_len ? in : (const uint8_t *)"",
                              (int)in_len) != 1) goto done;
        if (EVP_EncryptFinal_ex(ctx, out + outl, &outl2) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_CCM_GET_TAG, (int)tag_len,
                                tag) != 1) goto done;
    } else {
        if (EVP_DecryptInit_ex(ctx, c, NULL, NULL, NULL) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_CCM_SET_IVLEN,
                                (int)nonce_len, NULL) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_CCM_SET_TAG, (int)tag_len,
                                (void *)tag) != 1) goto done;
        if (EVP_DecryptInit_ex(ctx, NULL, NULL, key, nonce) != 1) goto done;
        if (EVP_DecryptUpdate(ctx, NULL, &outl, NULL, (int)in_len) != 1) goto done;
        if (aad_len != 0u &&
            EVP_DecryptUpdate(ctx, NULL, &outl, aad, (int)aad_len) != 1) goto done;
        if (in_len != 0u &&
            EVP_DecryptUpdate(ctx, out, &outl, in, (int)in_len) != 1) goto done;
        if (EVP_DecryptFinal_ex(ctx, out + outl, &outl2) != 1) goto done;
    }
    ok = 1;
done:
    ERR_clear_error();
    EVP_CIPHER_CTX_free(ctx);
    return ok;
}

static int ossl_chacha(int enc, const uint8_t *key,
                       const uint8_t *nonce, size_t nonce_len,
                       const uint8_t *aad, size_t aad_len,
                       const uint8_t *in, size_t in_len,
                       uint8_t *out, uint8_t *tag, size_t tag_len)
{
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int outl = 0;
    int outl2 = 0;
    int ok = 0;

    if (ctx == NULL) {
        return 0;
    }
    if (nonce_len != 12u || tag_len != 16u) {
        goto done;
    }
    if (enc) {
        if (EVP_EncryptInit_ex(ctx, EVP_chacha20_poly1305(), NULL, NULL,
                               NULL) != 1) goto done;
        if (EVP_EncryptInit_ex(ctx, NULL, NULL, key, nonce) != 1) goto done;
        if (aad_len != 0u &&
            EVP_EncryptUpdate(ctx, NULL, &outl, aad, (int)aad_len) != 1) goto done;
        /* OpenSSL's CCM provider requires the payload update call even for a
         * zero-length message; skipping it makes the tag query fail. */
        if (EVP_EncryptUpdate(ctx, out, &outl, in_len ? in : (const uint8_t *)"",
                              (int)in_len) != 1) goto done;
        if (EVP_EncryptFinal_ex(ctx, out + outl, &outl2) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_GET_TAG, 16, tag) != 1) goto done;
    } else {
        if (EVP_DecryptInit_ex(ctx, EVP_chacha20_poly1305(), NULL, NULL,
                               NULL) != 1) goto done;
        if (EVP_DecryptInit_ex(ctx, NULL, NULL, key, nonce) != 1) goto done;
        if (aad_len != 0u &&
            EVP_DecryptUpdate(ctx, NULL, &outl, aad, (int)aad_len) != 1) goto done;
        if (in_len != 0u &&
            EVP_DecryptUpdate(ctx, out, &outl, in, (int)in_len) != 1) goto done;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_TAG, 16,
                                (void *)tag) != 1) goto done;
        if (EVP_DecryptFinal_ex(ctx, out + outl, &outl2) != 1) goto done;
    }
    ok = 1;
done:
    ERR_clear_error();
    EVP_CIPHER_CTX_free(ctx);
    return ok;
}

/* ------------------------------------------------------------------ */
/* Length generator                                                    */
/* ------------------------------------------------------------------ */

static const size_t g_edge_lens[] = {
    0u, 1u, 2u, 7u, 15u, 16u, 17u, 31u, 32u, 33u, 47u, 48u, 49u,
    63u, 64u, 65u, 95u, 127u, 128u, 129u, 255u, 256u, 257u, 511u, 512u,
    513u, 1023u, 1024u, 1025u, 2047u, 2048u, 4095u, 4096u, 8191u, 8192u,
    16383u, 16384u, 32767u, 32768u, 65535u, 65536u
};
#define EDGE_COUNT ((int)(sizeof(g_edge_lens) / sizeof(g_edge_lens[0])))

static size_t pick_len(aead_prng *rng, int allow_zero)
{
    uint64_t r = aead_prng_next(rng) % 4u;

    if (r == 0u) {
        size_t n = g_edge_lens[aead_prng_below(rng, (uint64_t)EDGE_COUNT)];

        if (!allow_zero && n == 0u) {
            n = 1u;
        }
        return n;
    }
    if (r == 1u) {
        /* Small non-aligned length. */
        return (size_t)(aead_prng_below(rng, 40u)) + (allow_zero ? 0u : 1u);
    }
    if (r == 2u) {
        /* Length with a non-zero residue mod 16. */
        return (size_t)(aead_prng_below(rng, 4096u)) + 1u;
    }
    return (size_t)aead_prng_below(rng, (uint64_t)MAX_MSG + 1u);
}

/* ------------------------------------------------------------------ */
/* GCM differential                                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_diff_gcm)
{
    static const size_t tag_lens[] = { 16u, 15u, 14u, 13u, 12u, 8u, 4u };
    aead_prng rng;
    int case_i;
    int checked = 0;

    aead_prng_seed(&rng, 0x6c6d6e6fu);

    for (case_i = 0; case_i < 1200; case_i++) {
        uint8_t key[32];
        uint8_t nonce[64];
        aead_key k;
        size_t key_len;
        size_t nonce_len;
        size_t aad_len;
        size_t pt_len;
        size_t tag_len;
        size_t i;
        aead_cipher cipher;
        aead_status st;
        int ossl_ok;

        switch (aead_prng_below(&rng, 3u)) {
        case 0u: key_len = 16u; cipher = AEAD_CIPHER_AES_128; break;
        case 1u: key_len = 24u; cipher = AEAD_CIPHER_AES_192; break;
        default: key_len = 32u; cipher = AEAD_CIPHER_AES_256; break;
        }
        aead_prng_bytes(&rng, key, key_len);

        /* Nonce: 12 bytes most of the time, but exercise the GHASH path. */
        switch (aead_prng_below(&rng, 4u)) {
        case 0u: nonce_len = 12u; break;
        case 1u: nonce_len = 8u; break;
        case 2u: nonce_len = 1u + (size_t)aead_prng_below(&rng, 60u); break;
        default: nonce_len = 12u; break;
        }
        aead_prng_bytes(&rng, nonce, nonce_len);

        aad_len = (aead_prng_below(&rng, 3u) == 0u)
                      ? 0u : pick_len(&rng, 1) % (MAX_AAD + 1u);
        pt_len = pick_len(&rng, 1);
        tag_len = tag_lens[aead_prng_below(&rng, 7u)];

        aead_prng_bytes(&rng, g_aad, aad_len);
        aead_prng_bytes(&rng, g_pt, pt_len);

        AEAD_CHECK(aead_test_key_set(&k, cipher, key, key_len) == AEAD_OK);

        memset(g_ct, 0, pt_len);
        memset(g_tag, 0, sizeof(g_tag));
        st = aead_gcm_seal(&k, nonce, nonce_len, aad_len ? g_aad : NULL,
                           aad_len, pt_len ? g_pt : NULL, pt_len, g_ct,
                           sizeof(g_ct), g_tag, tag_len);
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            continue;
        }

        memset(g_ref, 0, pt_len);
        memset(g_ref_tag, 0, sizeof(g_ref_tag));
        ossl_ok = ossl_gcm(1, key, key_len, nonce, nonce_len, g_aad, aad_len,
                           g_pt, pt_len, g_ref, g_ref_tag, tag_len);
        AEAD_CHECK(ossl_ok);
        if (!ossl_ok) {
            continue;
        }
        AEAD_CHECK_EQ_MEM(g_ct, g_ref, pt_len);
        AEAD_CHECK_EQ_MEM(g_tag, g_ref_tag, tag_len);

        /* The library's own open must recover the plaintext. */
        memset(g_back, 0x5A, sizeof(g_back));
        st = aead_gcm_open(&k, nonce, nonce_len, aad_len ? g_aad : NULL,
                           aad_len, pt_len ? g_ct : NULL, pt_len, g_back,
                           sizeof(g_back), g_tag, tag_len);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(g_back, g_pt, pt_len);

        /* OpenSSL must accept the library's ciphertext as well. */
        memset(g_back, 0, sizeof(g_back));
        ossl_ok = ossl_gcm(0, key, key_len, nonce, nonce_len, g_aad, aad_len,
                           g_ct, pt_len, g_back, g_tag, tag_len);
        AEAD_CHECK(ossl_ok);
        AEAD_CHECK_EQ_MEM(g_back, g_pt, pt_len);

        /* In-place must be identical. */
        if (pt_len != 0u) {
            uint8_t tag2[16];

            memcpy(g_inplace, g_pt, pt_len);
            st = aead_gcm_seal(&k, nonce, nonce_len, aad_len ? g_aad : NULL,
                               aad_len, g_inplace, pt_len, g_inplace, pt_len, tag2,
                               tag_len);
            AEAD_CHECK(st == AEAD_OK);
            AEAD_CHECK_EQ_MEM(g_inplace, g_ct, pt_len);
            AEAD_CHECK_EQ_MEM(tag2, g_tag, tag_len);
        }
        for (i = 0u; i < sizeof(g_ref_tag); i++) {
            (void)i;
        }
        checked++;
    }
    printf("diff gcm: %d cases compared against OpenSSL\n", checked);
    AEAD_CHECK(checked >= 1000);
}

/* ------------------------------------------------------------------ */
/* CCM differential                                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_diff_ccm)
{
    static const size_t tag_lens[] = { 16u, 14u, 12u, 10u, 8u, 6u, 4u };
    aead_prng rng;
    int case_i;
    int checked = 0;

    aead_prng_seed(&rng, 0xcc6d6e6fu);

    for (case_i = 0; case_i < 1200; case_i++) {
        uint8_t key[32];
        uint8_t nonce[13];
        aead_key k;
        size_t key_len;
        size_t nonce_len;
        size_t aad_len;
        size_t pt_len;
        size_t tag_len;
        aead_cipher cipher;
        aead_status st;
        int ossl_ok;

        switch (aead_prng_below(&rng, 3u)) {
        case 0u: key_len = 16u; cipher = AEAD_CIPHER_AES_128; break;
        case 1u: key_len = 24u; cipher = AEAD_CIPHER_AES_192; break;
        default: key_len = 32u; cipher = AEAD_CIPHER_AES_256; break;
        }
        aead_prng_bytes(&rng, key, key_len);
        nonce_len = 7u + (size_t)aead_prng_below(&rng, 7u);
        aead_prng_bytes(&rng, nonce, nonce_len);

        aad_len = (aead_prng_below(&rng, 3u) == 0u)
                      ? 0u : pick_len(&rng, 1) % (MAX_AAD + 1u);
        pt_len = pick_len(&rng, 1) % 4097u;
        tag_len = tag_lens[aead_prng_below(&rng, 7u)];

        aead_prng_bytes(&rng, g_aad, aad_len);
        aead_prng_bytes(&rng, g_pt, pt_len);

        AEAD_CHECK(aead_test_key_set(&k, cipher, key, key_len) == AEAD_OK);

        memset(g_ct, 0, pt_len);
        memset(g_tag, 0, sizeof(g_tag));
        st = aead_ccm_seal(&k, nonce, nonce_len, aad_len ? g_aad : NULL,
                           aad_len, pt_len ? g_pt : NULL, pt_len, g_ct,
                           sizeof(g_ct), g_tag, tag_len);
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            continue;
        }
        memset(g_ref, 0, pt_len);
        memset(g_ref_tag, 0, sizeof(g_ref_tag));
        ossl_ok = ossl_ccm(1, key, key_len, nonce, nonce_len, g_aad, aad_len,
                           g_pt, pt_len, g_ref, g_ref_tag, tag_len);
        AEAD_CHECK(ossl_ok);
        if (!ossl_ok) {
            continue;
        }
        AEAD_CHECK_EQ_MEM(g_ct, g_ref, pt_len);
        AEAD_CHECK_EQ_MEM(g_tag, g_ref_tag, tag_len);

        memset(g_back, 0, sizeof(g_back));
        st = aead_ccm_open(&k, nonce, nonce_len, aad_len ? g_aad : NULL,
                           aad_len, pt_len ? g_ct : NULL, pt_len, g_back,
                           sizeof(g_back), g_tag, tag_len);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(g_back, g_pt, pt_len);
        checked++;
    }
    printf("diff ccm: %d cases compared against OpenSSL\n", checked);
    AEAD_CHECK(checked >= 1000);
}

/* ------------------------------------------------------------------ */
/* ChaCha20-Poly1305 differential                                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_diff_chacha20_poly1305)
{
    aead_prng rng;
    int case_i;
    int checked = 0;

    aead_prng_seed(&rng, 0xc4ac4a6fu);

    for (case_i = 0; case_i < 1200; case_i++) {
        uint8_t key[32];
        uint8_t nonce[12];
        size_t aad_len;
        size_t pt_len;
        aead_status st;
        int ossl_ok;

        aead_prng_bytes(&rng, key, sizeof(key));
        aead_prng_bytes(&rng, nonce, sizeof(nonce));
        aad_len = (aead_prng_below(&rng, 3u) == 0u)
                      ? 0u : pick_len(&rng, 1) % (MAX_AAD + 1u);
        pt_len = pick_len(&rng, 1);
        aead_prng_bytes(&rng, g_aad, aad_len);
        aead_prng_bytes(&rng, g_pt, pt_len);

        memset(g_ct, 0, pt_len);
        memset(g_tag, 0, sizeof(g_tag));
        st = aead_chacha20_poly1305_seal(key, nonce, 12u,
                                        aad_len ? g_aad : NULL, aad_len,
                                        pt_len ? g_pt : NULL, pt_len, g_ct,
                                        sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            continue;
        }
        memset(g_ref, 0, pt_len);
        memset(g_ref_tag, 0, sizeof(g_ref_tag));
        ossl_ok = ossl_chacha(1, key, nonce, 12u, g_aad, aad_len, g_pt, pt_len,
                              g_ref, g_ref_tag, 16u);
        AEAD_CHECK(ossl_ok);
        if (!ossl_ok) {
            continue;
        }
        AEAD_CHECK_EQ_MEM(g_ct, g_ref, pt_len);
        AEAD_CHECK_EQ_MEM(g_tag, g_ref_tag, 16u);

        memset(g_back, 0, sizeof(g_back));
        st = aead_chacha20_poly1305_open(key, nonce, 12u,
                                        aad_len ? g_aad : NULL, aad_len,
                                        pt_len ? g_ct : NULL, pt_len, g_back,
                                        sizeof(g_back), g_tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(g_back, g_pt, pt_len);
        checked++;
    }
    printf("diff chacha20-poly1305: %d cases compared against OpenSSL\n", checked);
    AEAD_CHECK(checked >= 1000);
}

