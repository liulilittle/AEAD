/*
 * test_api_block.c -- AES/SM4 single-block, multi-block and ECB entry points.
 *
 * Vectors: tests/vectors/kat_aes.h (FIPS-197 C.1/C.2/C.3 and SP 800-38A
 * F.1.1/F.1.3/F.1.5) and tests/vectors/kat_sm4.h (GB/T 32907-2016 A.1).
 * Both ciphers are exercised through aead_key_init(), so the key setup path and
 * the backend dispatch are covered as well.
 */
#include "runner.h"
#include "hexio.h"

#include <aead/aead.h>

#include "vectors/kat_aes.h"
#include "vectors/kat_sm4.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define BUF 128u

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

static aead_cipher aes_cipher_for(size_t key_len)
{
    switch (key_len) {
    case 16u: return AEAD_CIPHER_AES_128;
    case 24u: return AEAD_CIPHER_AES_192;
    case 32u: return AEAD_CIPHER_AES_256;
    default:  return AEAD_CIPHER_NONE;
    }
}

/* ------------------------------------------------------------------ */
/* AES: FIPS-197 single block and SP 800-38A ECB                       */
/* ------------------------------------------------------------------ */

AEAD_TEST(api_aes_block_and_ecb_kats)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        uint8_t key[BUF];
        uint8_t pt[BUF];
        uint8_t want[BUF];
        uint8_t out[BUF];
        size_t klen;
        size_t plen;
        size_t clen;
        aead_key k;
        aead_cipher cipher;

        if (v->extra == NULL) {
            continue;
        }
        if (strcmp(v->extra, "ECB single block") != 0 &&
            strcmp(v->extra, "ECB") != 0) {
            continue;
        }
        klen = dec(v->key, key, sizeof(key));
        plen = dec(v->pt, pt, sizeof(pt));
        clen = dec(v->ct, want, sizeof(want));
        if (klen == (size_t)-1 || plen == (size_t)-1 || clen == (size_t)-1) {
            continue;
        }
        cipher = aes_cipher_for(klen);
        AEAD_CHECK_MSG(cipher != AEAD_CIPHER_NONE, v->id);
        if (cipher == AEAD_CIPHER_NONE) {
            continue;
        }
        AEAD_CHECK_MSG(aead_key_init(&k, cipher, key, klen) == AEAD_OK, v->id);
        AEAD_CHECK_EQ_U64(plen, clen);

        /* Single-block entry points only make sense for a one-block vector;
         * the 4-block SP 800-38A vectors are covered by the bulk and ECB
         * forms below. */
        if (plen == 16u) {
            memset(out, 0, sizeof(out));
            AEAD_CHECK_MSG(aead_aes_encrypt_block(&k, pt, out) == AEAD_OK,
                           v->id);
            AEAD_CHECK_MSG(memcmp(out, want, 16u) == 0, v->id);

            memset(out, 0, sizeof(out));
            AEAD_CHECK_MSG(aead_aes_decrypt_block(&k, want, out) == AEAD_OK,
                           v->id);
            AEAD_CHECK_MSG(memcmp(out, pt, 16u) == 0, v->id);
        }

        /* ECB one-shot, encrypt and decrypt. */
        memset(out, 0, sizeof(out));
        AEAD_CHECK_MSG(aead_aes_ecb_encrypt(&k, pt, plen, out, sizeof(out))
                       == AEAD_OK, v->id);
        AEAD_CHECK_MSG(memcmp(out, want, clen) == 0, v->id);

        memset(out, 0, sizeof(out));
        AEAD_CHECK_MSG(aead_aes_ecb_decrypt(&k, want, clen, out, sizeof(out))
                       == AEAD_OK, v->id);
        AEAD_CHECK_MSG(memcmp(out, pt, plen) == 0, v->id);

        /* Bulk form, out-of-place and in-place. */
        memset(out, 0, sizeof(out));
        AEAD_CHECK_MSG(aead_aes_encrypt_blocks(&k, pt, out, plen / 16u)
                       == AEAD_OK, v->id);
        AEAD_CHECK_MSG(memcmp(out, want, clen) == 0, v->id);

        memcpy(out, pt, plen);
        AEAD_CHECK_MSG(aead_aes_encrypt_blocks(&k, out, out, plen / 16u)
                       == AEAD_OK, v->id);
        AEAD_CHECK_MSG(memcmp(out, want, clen) == 0, v->id);

        memcpy(out, want, clen);
        AEAD_CHECK_MSG(aead_aes_decrypt_blocks(&k, out, out, plen / 16u)
                       == AEAD_OK, v->id);
        AEAD_CHECK_MSG(memcmp(out, pt, plen) == 0, v->id);

        aead_key_clear(&k);
        checked++;
    }
    /* FIPS-197 C.1/C.2/C.3 plus the three SP 800-38A ECB vectors. */
    AEAD_CHECK_EQ_U64(checked, 6);
}

/* ------------------------------------------------------------------ */
/* SM4: GB/T 32907-2016 A.1                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(api_sm4_block_and_ecb_kats)
{
    uint8_t key[16];
    uint8_t pt[16];
    uint8_t want[16];
    uint8_t out[64];
    aead_key k;
    size_t i;

    AEAD_CHECK(dec(kat_sm4[0].key, key, sizeof(key)) == 16u);
    AEAD_CHECK(dec(kat_sm4[0].pt, pt, sizeof(pt)) == 16u);
    AEAD_CHECK(dec(kat_sm4[0].ct, want, sizeof(want)) == 16u);
    AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_SM4, key, 16u) == AEAD_OK);

    AEAD_CHECK(aead_sm4_encrypt_block(&k, pt, out) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, want, 16u);

    /* The decrypt path uses the reversed round keys; this is the KAT that
     * catches a wrong reversal. */
    memset(out, 0, sizeof(out));
    AEAD_CHECK(aead_sm4_decrypt_block(&k, want, out) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, pt, 16u);

    /* Bulk: four copies of the same block. */
    {
        uint8_t many[64];
        uint8_t back[64];

        for (i = 0u; i < 4u; i++) {
            memcpy(many + i * 16u, pt, 16u);
        }
        memset(out, 0, sizeof(out));
        AEAD_CHECK(aead_sm4_encrypt_blocks(&k, many, out, 4u) == AEAD_OK);
        for (i = 0u; i < 4u; i++) {
            AEAD_CHECK_EQ_MEM(out + i * 16u, want, 16u);
        }
        AEAD_CHECK(aead_sm4_decrypt_blocks(&k, out, back, 4u) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, many, 64u);

        /* In place. */
        memcpy(out, many, 64u);
        AEAD_CHECK(aead_sm4_encrypt_blocks(&k, out, out, 4u) == AEAD_OK);
        for (i = 0u; i < 4u; i++) {
            AEAD_CHECK_EQ_MEM(out + i * 16u, want, 16u);
        }
        AEAD_CHECK(aead_sm4_decrypt_blocks(&k, out, out, 4u) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out, many, 64u);

        /* ECB one-shot. */
        memset(out, 0, sizeof(out));
        AEAD_CHECK(aead_sm4_ecb_encrypt(&k, many, 64u, out, sizeof(out))
                   == AEAD_OK);
        for (i = 0u; i < 4u; i++) {
            AEAD_CHECK_EQ_MEM(out + i * 16u, want, 16u);
        }
        memset(out, 0, sizeof(out));
        AEAD_CHECK(aead_sm4_ecb_decrypt(&k, many, 64u, out, sizeof(out))
                   == AEAD_OK);
        /* Decrypting plaintext is a round-trip check: re-encrypting must give
         * back the original input. */
        AEAD_CHECK(aead_sm4_ecb_encrypt(&k, out, 64u, out, sizeof(out))
                   == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out, many, 64u);
    }
    aead_key_clear(&k);
}

/* ------------------------------------------------------------------ */
/* Error paths and aliasing                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(api_block_error_paths)
{
    uint8_t key[16];
    uint8_t in[32];
    uint8_t out[32];
    aead_key k;
    aead_key wrong;

    memset(key, 0x11, sizeof(key));
    memset(in, 0x22, sizeof(in));
    memset(out, 0x5a, sizeof(out));

    AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    /* NULL pointers. */
    AEAD_CHECK(aead_aes_encrypt_block(NULL, in, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_aes_encrypt_block(&k, NULL, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_aes_encrypt_block(&k, in, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_aes_ecb_encrypt(&k, NULL, 16u, out, sizeof(out))
               == AEAD_ERR_NULL_PTR);

    /* Wrong cipher for the entry point. */
    AEAD_CHECK(aead_sm4_encrypt_block(&k, in, out) == AEAD_ERR_STATE);
    AEAD_CHECK(aead_sm4_decrypt_block(&k, in, out) == AEAD_ERR_STATE);
    AEAD_CHECK(aead_sm4_ecb_encrypt(&k, in, 16u, out, sizeof(out))
               == AEAD_ERR_STATE);

    /* Corrupt / uninitialised context. */
    memset(&wrong, 0, sizeof(wrong));
    AEAD_CHECK(aead_aes_encrypt_block(&wrong, in, out)
               == AEAD_ERR_CTX_CORRUPT);

    /* ECB length rules. */
    AEAD_CHECK(aead_aes_ecb_encrypt(&k, in, 0u, out, sizeof(out))
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_aes_ecb_encrypt(&k, in, 17u, out, sizeof(out))
               == AEAD_ERR_INCOMPLETE_BLOCK);
    AEAD_CHECK(aead_aes_ecb_encrypt(&k, in, 32u, out, 16u)
               == AEAD_ERR_BUFFER_TOO_SMALL);

    /* nblocks == 0 is a successful no-op, even with NULL buffers. */
    AEAD_CHECK(aead_aes_encrypt_blocks(&k, NULL, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_sm4_encrypt_blocks(&k, NULL, NULL, 0u) == AEAD_ERR_STATE);

    /* Partial overlap is rejected; exact in-place is allowed. */
    AEAD_CHECK(aead_aes_encrypt_blocks(&k, in, in + 1, 2u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_aes_encrypt_blocks(&k, in, in, 2u) == AEAD_OK);

    /* The error path must leave `out` untouched. */
    memset(out, 0x5a, sizeof(out));
    AEAD_CHECK(aead_aes_ecb_encrypt(&k, in, 17u, out, sizeof(out))
               == AEAD_ERR_INCOMPLETE_BLOCK);
    {
        size_t i;

        for (i = 0u; i < sizeof(out); i++) {
            AEAD_CHECK(out[i] == 0x5a);
        }
    }
    aead_key_clear(&k);
}

AEAD_TEST(api_block_backend_dispatch)
{
    /* The latched backend must be concrete and the block path must not change
     * its answer when it is forced explicitly. */
    uint8_t key[16];
    uint8_t in[16];
    uint8_t a[16];
    uint8_t b[16];
    aead_key k;

    memset(key, 0x2b, sizeof(key));
    memset(in, 0x00, sizeof(in));
    in[0] = 0x01u;

    AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);
    AEAD_CHECK(aead_key_backend(&k) != AEAD_BACKEND_AUTO);
    AEAD_CHECK(aead_aes_encrypt_block(&k, in, a) == AEAD_OK);
    aead_key_clear(&k);

    AEAD_CHECK(aead_key_init_ex(&k, AEAD_CIPHER_AES_128, key, 16u,
                                AEAD_BACKEND_SOFT) == AEAD_OK);
    AEAD_CHECK(aead_key_backend(&k) == AEAD_BACKEND_SOFT);
    AEAD_CHECK(aead_aes_encrypt_block(&k, in, b) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(a, b, 16u);
    aead_key_clear(&k);
}
