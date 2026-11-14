/*
 * test_api_xts.c -- XTS (IEEE 1619) one-shot, streaming and ciphertext
 * stealing.
 *
 * Vectors:
 *   - CAVP XTSGenAES128/XTSGenAES256 rows from tests/vectors/kat_aes_xts.h,
 *   - OpenSSL EVP_aes_128_xts for EVERY length 16..80 (tests/api/
 *     xts_openssl_vectors.h), which covers the whole CTS boundary and every
 *     partial-block remainder,
 *   - round-trip and streaming-vs-one-shot equality for the same lengths,
 *   - in-place, error paths, and the independent-key requirement.
 */
#include "runner.h"
#include "hexio.h"

#include <aead/aead.h>

#include "vectors/kat_aes_xts.h"
#include "xts_openssl_vectors.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define BUF 256u

static size_t dec(const char *hex, uint8_t *buf, size_t cap)
{
    size_t n = 0u;

    if (hex == NULL || hex[0] == '\0') {
        return 0u;
    }
    if (aead_hex_decode(hex, buf, cap, &n) != 0) {
        return (size_t)-1;
    }
    return n;
}

/* Little-endian 64-bit load, so the test does not depend on private headers. */
static uint64_t le64(const uint8_t *p)
{
    return (uint64_t)p[0] | ((uint64_t)p[1] << 8) | ((uint64_t)p[2] << 16) |
           ((uint64_t)p[3] << 24) | ((uint64_t)p[4] << 32) |
           ((uint64_t)p[5] << 40) | ((uint64_t)p[6] << 48) |
           ((uint64_t)p[7] << 56);
}

/* OpenSSL generator key/IV: key = 0x10..0x2f, iv = 0x40..0x4f, pt = 0..n-1. */
static void openssl_inputs(uint8_t key[32], uint8_t iv[16], uint8_t *pt,
                           size_t len)
{
    size_t i;

    for (i = 0u; i < 32u; i++) {
        key[i] = (uint8_t)(0x10u + i);
    }
    for (i = 0u; i < 16u; i++) {
        iv[i] = (uint8_t)(0x40u + i);
    }
    for (i = 0u; i < len; i++) {
        pt[i] = (uint8_t)i;
    }
}

/* Build key1/key2 for AES-128-XTS from a 32-byte CAVP key. */
static int xts_keys(aead_key *k1, aead_key *k2, const uint8_t *key,
                    size_t klen)
{
    size_t half;

    if (klen == 32u) {
        half = 16u;
        if (aead_key_init(k1, AEAD_CIPHER_AES_128, key, 16u) != AEAD_OK) {
            return 0;
        }
        if (aead_key_init(k2, AEAD_CIPHER_AES_128, key + 16u, 16u) != AEAD_OK) {
            return 0;
        }
        return 1;
    }
    if (klen == 64u) {
        half = 32u;
        (void)half;
        if (aead_key_init(k1, AEAD_CIPHER_AES_256, key, 32u) != AEAD_OK) {
            return 0;
        }
        if (aead_key_init(k2, AEAD_CIPHER_AES_256, key + 32u, 32u) != AEAD_OK) {
            return 0;
        }
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* CAVP vectors                                                        */
/* ------------------------------------------------------------------ */

AEAD_TEST(api_xts_cavp)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_XTS_COUNT; i++) {
        const kat_xts_t *v = &kat_xts[i];
        uint8_t key[64];
        uint8_t tweak[16];
        uint8_t pt[BUF];
        uint8_t want[BUF];
        uint8_t out[BUF];
        uint8_t back[BUF];
        size_t klen;
        size_t tlen;
        size_t plen;
        size_t clen;
        uint64_t idx;
        uint64_t idx_hi;
        aead_key k1;
        aead_key k2;

        if (v->extra == NULL || strcmp(v->extra, "XTS") != 0) {
            continue;
        }
        klen = dec(v->key, key, sizeof(key));
        tlen = dec(v->iv, tweak, sizeof(tweak));
        plen = dec(v->pt, pt, sizeof(pt));
        clen = dec(v->ct, want, sizeof(want));
        if (klen == (size_t)-1 || tlen != 16u || plen == (size_t)-1 ||
            clen != plen) {
            AEAD_CHECK_MSG(0, v->id);
            continue;
        }
        if (!xts_keys(&k1, &k2, key, klen)) {
            AEAD_CHECK_MSG(0, v->id);
            continue;
        }
        /* The CAVP tweak is the 16-byte little-endian data unit number: low
         * 64 bits in the first half, high 64 bits in the second. */
        idx = le64(tweak);
        idx_hi = le64(tweak + 8);

        memset(out, 0, sizeof(out));
        AEAD_CHECK_MSG(aead_xts_encrypt_unit(&k1, &k2, idx, idx_hi, pt, plen, out,
                                            sizeof(out)) == AEAD_OK, v->id);
        AEAD_CHECK_MSG(memcmp(out, want, clen) == 0, v->id);

        memset(back, 0, sizeof(back));
        AEAD_CHECK_MSG(aead_xts_decrypt_unit(&k1, &k2, idx, idx_hi, want, clen,
                                             back, sizeof(back)) == AEAD_OK,
                       v->id);
        AEAD_CHECK_MSG(memcmp(back, pt, plen) == 0, v->id);

        /* In place. */
        memcpy(out, pt, plen);
        AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k2, idx, idx_hi, out, plen, out,
                                         sizeof(out)) == AEAD_OK);
        AEAD_CHECK_MSG(memcmp(out, want, clen) == 0, v->id);

        /* Streaming in two halves (the first half may hold bytes back). */
        {
            aead_xts_ctx ctx;
            size_t half = plen / 2u;
            size_t o1 = 0u;
            size_t o2 = 0u;

            AEAD_CHECK(aead_xts_init_encrypt(&ctx, &k1, &k2, idx, idx_hi, plen)
                       == AEAD_OK);
            memset(out, 0, sizeof(out));
            AEAD_CHECK(aead_xts_update(&ctx, pt, half, out, sizeof(out), &o1)
                       == AEAD_OK);
            AEAD_CHECK(aead_xts_update(&ctx, pt + half, plen - half, out + o1,
                                       sizeof(out) - o1, &o2) == AEAD_OK);
            AEAD_CHECK(o1 + o2 <= plen);
            {
                size_t o3 = 0u;

                AEAD_CHECK(aead_xts_final(&ctx, out + o1 + o2,
                                          sizeof(out) - o1 - o2, &o3)
                           == AEAD_OK);
                AEAD_CHECK_EQ_U64(o1 + o2 + o3, plen);
            }
            AEAD_CHECK_MSG(memcmp(out, want, clen) == 0, v->id);
            aead_xts_clear(&ctx);
        }

        /* Streaming decrypt. */
        {
            aead_xts_ctx ctx;
            size_t o = 0u;
            size_t o2 = 0u;
            size_t step = 16u;

            AEAD_CHECK(aead_xts_init_decrypt(&ctx, &k1, &k2, idx, idx_hi, clen)
                       == AEAD_OK);
            memset(back, 0, sizeof(back));
            {
                size_t off = 0u;
                size_t written = 0u;

                while (off < clen) {
                    size_t n = clen - off;

                    if (n > step) {
                        n = step;
                    }
                    AEAD_CHECK(aead_xts_update(&ctx, want + off, n,
                                               back + written,
                                               sizeof(back) - written, &o)
                               == AEAD_OK);
                    written += o;
                    off += n;
                }
                AEAD_CHECK(aead_xts_final(&ctx, back + written,
                                          sizeof(back) - written, &o2)
                           == AEAD_OK);
                AEAD_CHECK_EQ_U64(written + o2, clen);
            }
            AEAD_CHECK_MSG(memcmp(back, pt, plen) == 0, v->id);
            aead_xts_clear(&ctx);
        }

        aead_key_clear(&k1);
        aead_key_clear(&k2);
        checked++;
    }
    /* The CAVP file has 20 XTS rows (12 AES-128, 8 AES-256). */
    AEAD_CHECK_EQ_U64(checked, 20);
}

/* ------------------------------------------------------------------ */
/* OpenSSL differential, every length 16..80                           */
/* ------------------------------------------------------------------ */

AEAD_TEST(api_xts_openssl_lengths_16_80)
{
    size_t v;
    int checked = 0;

    for (v = 0u; v < sizeof(xts_openssl) / sizeof(xts_openssl[0]); v++) {
        size_t len = (size_t)xts_openssl[v].len;
        uint8_t key[32];
        uint8_t iv[16];
        uint8_t pt[BUF];
        uint8_t want[BUF];
        uint8_t out[BUF];
        uint8_t back[BUF];
        aead_key k1;
        aead_key k2;
        uint64_t idx;
        uint64_t idx_hi;

        if (len > 80u) {
            continue;
        }
        openssl_inputs(key, iv, pt, len);
        AEAD_CHECK(dec(xts_openssl[v].ct, want, sizeof(want)) == len);
        if (!xts_keys(&k1, &k2, key, 32u)) {
            AEAD_CHECK(0);
            continue;
        }
        idx = le64(iv);
        idx_hi = le64(iv + 8);

        memset(out, 0, sizeof(out));
        AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k2, idx, idx_hi, pt, len, out,
                                         sizeof(out)) == AEAD_OK);
        AEAD_CHECK_MSG(memcmp(out, want, len) == 0, "openssl encrypt");

        memset(back, 0, sizeof(back));
        AEAD_CHECK(aead_xts_decrypt_unit(&k1, &k2, idx, idx_hi, want, len, back,
                                         sizeof(back)) == AEAD_OK);
        AEAD_CHECK_MSG(memcmp(back, pt, len) == 0, "openssl decrypt");

        /* Streaming with 1-byte fragments: the hardest case for the
         * hold-back logic. */
        {
            aead_xts_ctx ctx;
            size_t off = 0u;
            size_t written = 0u;
            size_t o = 0u;

            AEAD_CHECK(aead_xts_init_encrypt(&ctx, &k1, &k2, idx, idx_hi, len)
                       == AEAD_OK);
            memset(back, 0, sizeof(back));
            while (off < len) {
                AEAD_CHECK(aead_xts_update(&ctx, pt + off, 1u, back + written,
                                           sizeof(back) - written, &o)
                           == AEAD_OK);
                written += o;
                off++;
            }
            AEAD_CHECK(aead_xts_final(&ctx, back + written,
                                      sizeof(back) - written, &o) == AEAD_OK);
            written += o;
            AEAD_CHECK_EQ_U64(written, len);
            AEAD_CHECK_MSG(memcmp(back, want, len) == 0, "openssl stream");
            aead_xts_clear(&ctx);
        }

        /* Streaming with 16-byte fragments. */
        {
            aead_xts_ctx ctx;
            size_t off = 0u;
            size_t written = 0u;
            size_t o = 0u;

            AEAD_CHECK(aead_xts_init_encrypt(&ctx, &k1, &k2, idx, idx_hi, len)
                       == AEAD_OK);
            memset(back, 0, sizeof(back));
            while (off < len) {
                size_t n = len - off;

                if (n > 16u) {
                    n = 16u;
                }
                AEAD_CHECK(aead_xts_update(&ctx, pt + off, n, back + written,
                                           sizeof(back) - written, &o)
                           == AEAD_OK);
                written += o;
                off += n;
            }
            AEAD_CHECK(aead_xts_final(&ctx, back + written,
                                      sizeof(back) - written, &o) == AEAD_OK);
            written += o;
            AEAD_CHECK_EQ_U64(written, len);
            AEAD_CHECK_MSG(memcmp(back, want, len) == 0, "openssl stream16");
            aead_xts_clear(&ctx);
        }

        aead_key_clear(&k1);
        aead_key_clear(&k2);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 65);   /* 16..80 inclusive */
}

/* ------------------------------------------------------------------ */
/* SM4-XTS round trip (no published SM4-XTS KAT)                       */
/* ------------------------------------------------------------------ */

AEAD_TEST(api_xts_sm4_roundtrip)
{
    uint8_t key1[16];
    uint8_t key2[16];
    uint8_t pt[BUF];
    uint8_t ct[BUF];
    uint8_t back[BUF];
    aead_key k1;
    aead_key k2;
    size_t len;
    size_t i;

    for (i = 0u; i < 16u; i++) {
        key1[i] = (uint8_t)(0x10u + i);
        key2[i] = (uint8_t)(0x80u + i);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 7u);
    }
    AEAD_CHECK(aead_key_init(&k1, AEAD_CIPHER_SM4, key1, 16u) == AEAD_OK);
    AEAD_CHECK(aead_key_init(&k2, AEAD_CIPHER_SM4, key2, 16u) == AEAD_OK);

    for (len = 16u; len <= 64u; len++) {
        memset(ct, 0, sizeof(ct));
        AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k2, 7u, 0u, pt, len, ct,
                                         sizeof(ct)) == AEAD_OK);
        memset(back, 0, sizeof(back));
        AEAD_CHECK(aead_xts_decrypt_unit(&k1, &k2, 7u, 0u, ct, len, back,
                                         sizeof(back)) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, len);
        /* The ciphertext must actually differ from the plaintext. */
        AEAD_CHECK(memcmp(ct, pt, len) != 0);
    }

    /* A different data unit number must give a different ciphertext. */
    {
        uint8_t other[BUF];

        AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k2, 8u, 0u, pt, 32u, other,
                                         sizeof(other)) == AEAD_OK);
        AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k2, 7u, 0u, pt, 32u, ct,
                                         sizeof(ct)) == AEAD_OK);
        AEAD_CHECK(memcmp(other, ct, 32u) != 0);
    }
    aead_key_clear(&k1);
    aead_key_clear(&k2);
}

/* ------------------------------------------------------------------ */
/* Errors                                                             */
/* ------------------------------------------------------------------ */

AEAD_TEST(api_xts_errors)
{
    uint8_t key1[16];
    uint8_t key2[16];
    uint8_t pt[64];
    uint8_t ct[64];
    uint8_t out[64];
    aead_key k1;
    aead_key k2;
    aead_xts_ctx ctx;

    memset(key1, 0x11, sizeof(key1));
    memset(key2, 0x22, sizeof(key2));
    memset(pt, 0x33, sizeof(pt));
    memset(ct, 0, sizeof(ct));

    AEAD_CHECK(aead_key_init(&k1, AEAD_CIPHER_AES_128, key1, 16u) == AEAD_OK);
    AEAD_CHECK(aead_key_init(&k2, AEAD_CIPHER_AES_128, key2, 16u) == AEAD_OK);

    /* Length domain. */
    AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k2, 0u, 0u, pt, 15u, out,
                                     sizeof(out)) == AEAD_ERR_DATA_UNIT_LEN);
    AEAD_CHECK(aead_xts_init_encrypt(&ctx, &k1, &k2, 0u, 0u, 15u)
               == AEAD_ERR_DATA_UNIT_LEN);
    AEAD_CHECK(aead_xts_init_encrypt(&ctx, &k1, &k2, 0u, 0u,
                                     (size_t)AEAD_XTS_MAX_BYTES + 1u)
               == AEAD_ERR_DATA_UNIT_LEN);

    /* NULL and buffer. */
    AEAD_CHECK(aead_xts_encrypt_unit(NULL, &k2, 0u, 0u, pt, 16u, out,
                                     sizeof(out)) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_xts_encrypt_unit(&k1, NULL, 0u, 0u, pt, 16u, out,
                                     sizeof(out)) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k2, 0u, 0u, NULL, 16u, out,
                                     sizeof(out)) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k2, 0u, 0u, pt, 16u, NULL,
                                     sizeof(out)) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k2, 0u, 0u, pt, 32u, out, 16u)
               == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k2, 0u, 0u, pt, 32u, pt + 1,
                                     sizeof(pt) - 1u) == AEAD_ERR_OVERLAP);

    /* The same key for both halves collapses XTS (IEEE 1619 5.3.5). */
    AEAD_CHECK(aead_xts_encrypt_unit(&k1, &k1, 0u, 0u, pt, 32u, out,
                                     sizeof(out)) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_xts_init(&ctx, &k1, &k1, AEAD_ENCRYPT, 0u, 0u, 32u,
                             AEAD_FLAG_NONE) == AEAD_ERR_INVALID_ARG);

    /* Mixed ciphers and non-AES/SM4 keys. */
    {
        uint8_t k256[32];
        aead_key other;

        memset(k256, 0x44, sizeof(k256));
        AEAD_CHECK(aead_key_init(&other, AEAD_CIPHER_AES_256, k256, 32u)
                   == AEAD_OK);
        AEAD_CHECK(aead_xts_init(&ctx, &k1, &other, AEAD_ENCRYPT, 0u, 0u, 32u,
                                 AEAD_FLAG_NONE) == AEAD_ERR_INVALID_ARG);
        aead_key_clear(&other);
    }

    /* Flags must be AEAD_FLAG_NONE. */
    AEAD_CHECK(aead_xts_init(&ctx, &k1, &k2, AEAD_ENCRYPT, 0u, 0u, 32u,
                             AEAD_FLAG_NO_PADDING) == AEAD_ERR_INVALID_ARG);

    /* Streaming state rules. */
    AEAD_CHECK(aead_xts_init_encrypt(&ctx, &k1, &k2, 0u, 0u, 32u) == AEAD_OK);
    AEAD_CHECK(aead_xts_update(&ctx, NULL, 0u, NULL, 0u, NULL)
               == AEAD_ERR_NULL_PTR);
    {
        size_t o = 1u;

        AEAD_CHECK(aead_xts_update(&ctx, pt, 16u, ct, sizeof(ct), &o)
                   == AEAD_OK);
        AEAD_CHECK_EQ_U64(o, 0u);      /* 16 bytes are held back */
        AEAD_CHECK(aead_xts_final(&ctx, out, sizeof(out), &o)
                   == AEAD_ERR_STATE); /* not all of unit_len was fed */
        AEAD_CHECK(aead_xts_update(&ctx, pt + 16u, 16u, ct, sizeof(ct), &o)
                   == AEAD_OK);
        AEAD_CHECK(aead_xts_update(&ctx, pt, 1u, ct, sizeof(ct), &o)
                   == AEAD_ERR_DATA_UNIT_LEN);
        AEAD_CHECK(aead_xts_final(&ctx, out, sizeof(out), &o) == AEAD_OK);
        AEAD_CHECK_EQ_U64(o, 32u);
        AEAD_CHECK(aead_xts_final(&ctx, out, sizeof(out), &o)
                   == AEAD_ERR_STATE);
        AEAD_CHECK(aead_xts_update(&ctx, pt, 1u, ct, sizeof(ct), &o)
                   == AEAD_ERR_STATE);
    }
    aead_xts_clear(&ctx);
    aead_xts_clear(NULL);
    AEAD_CHECK(aead_xts_update(&ctx, pt, 1u, ct, sizeof(ct), NULL)
               == AEAD_ERR_NULL_PTR);
    {
        size_t o = 0u;

        AEAD_CHECK(aead_xts_update(&ctx, pt, 1u, ct, sizeof(ct), &o)
                   == AEAD_ERR_CTX_CORRUPT);
    }
    aead_key_clear(&k1);
    aead_key_clear(&k2);
}
