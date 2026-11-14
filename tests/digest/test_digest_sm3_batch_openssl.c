/*
 * test_digest_sm3_batch_openssl.c -- differential test for the multi-message
 * SM3 batch API against OpenSSL 3.
 *
 * TEST-ONLY: links libcrypto.  Every lane of every batch is compared against
 * EVP SM3, over lane counts 1..32 and lengths biased to the padding edges.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_sm3_batch.h>

#include <openssl/evp.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SM3B_MAX_LEN (512u * 1024u)

static uint8_t g_msgs[AEAD_SM3_BATCH_MAX][SM3B_MAX_LEN];
static uint8_t g_outs[AEAD_SM3_BATCH_MAX][32];

static int ossl_sm3(const uint8_t *msg, size_t len, uint8_t out[32])
{
    EVP_MD *md = EVP_MD_fetch(NULL, "SM3", NULL);
    EVP_MD_CTX *ctx;
    unsigned int got = 0u;
    int ok;

    if (md == NULL) {
        return -1;
    }
    ctx = EVP_MD_CTX_new();
    if (ctx == NULL) {
        EVP_MD_free(md);
        return -1;
    }
    ok = EVP_DigestInit_ex(ctx, md, NULL);
    if (ok == 1 && len != 0u) {
        ok = EVP_DigestUpdate(ctx, msg, len);
    }
    if (ok == 1) {
        ok = EVP_DigestFinal_ex(ctx, out, &got);
    }
    EVP_MD_CTX_free(ctx);
    EVP_MD_free(md);
    return (ok == 1 && got == 32u) ? 0 : -1;
}

AEAD_TEST(sm3_batch_diff_openssl_random)
{
    aead_prng prng;
    const uint8_t *msgs[AEAD_SM3_BATCH_MAX];
    size_t lens[AEAD_SM3_BATCH_MAX];
    uint8_t theirs[32];
    size_t iter;
    size_t l;
    size_t cases = 0u;
    size_t mismatches = 0u;

    aead_prng_seed(&prng, 0x534D3333u ^ 0x51515151u);
    for (iter = 0u; iter < 60u; iter++) {
        size_t n = aead_prng_below(&prng, AEAD_SM3_BATCH_MAX) + 1u;

        for (l = 0u; l < n; l++) {
            size_t len;
            size_t k;

            switch (l % 5u) {
            case 0u:
                len = aead_prng_below(&prng, 400u);
                break;
            case 1u:
                len = 55u + aead_prng_below(&prng, 10u);
                break;
            case 2u:
                len = 63u + aead_prng_below(&prng, 4u);
                break;
            case 3u:
                len = 64u * (aead_prng_below(&prng, 8u) + 1u);
                break;
            default:
                len = aead_prng_below(&prng, SM3B_MAX_LEN + 1u);
                break;
            }
            aead_prng_bytes(&prng, g_msgs[l], len);
            msgs[l] = g_msgs[l];
            lens[l] = len;
            for (k = 0u; k < len; k++) {
                if ((k % 4093u) == 0u) {
                    g_msgs[l][k] = 0u;
                }
            }
        }

        AEAD_CHECK(aead_sm3_batch(msgs, lens, n, g_outs[0]) == AEAD_OK);
        for (l = 0u; l < n; l++) {
            AEAD_CHECK(ossl_sm3(msgs[l], lens[l], theirs) == 0);
            cases++;
            if (memcmp(g_outs[l], theirs, 32u) != 0) {
                mismatches++;
                printf("batch sm3 mismatch n=%lu lane=%lu len=%lu\n",
                       (unsigned long)n, (unsigned long)l,
                       (unsigned long)lens[l]);
            }
        }
    }

    AEAD_CHECK_EQ_U64(mismatches, 0u);
    printf("sm3 batch diff: n in [1,32] x 60 batches, %lu lanes, %lu mismatches\n",
           (unsigned long)cases, (unsigned long)mismatches);
}
