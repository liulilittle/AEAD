/*
 * test_digest_sm3_openssl.c -- SM3 differential test against OpenSSL 3.
 *
 * TEST-ONLY: links libcrypto, which is not a dependency of the library.  Every
 * length in [0, 300] is compared (that covers both padding cases at every
 * possible tail offset), then 200 pseudo-random lengths drawn from [0, 1 MiB],
 * biased so that small and block-adjacent sizes appear often.
 *
 * A mismatch prints the length and both digests so a failure is reproducible
 * without a debugger.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_digest.h>

#include <openssl/evp.h>

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define SM3_MAX_LEN (1024u * 1024u)

static uint8_t g_msg[SM3_MAX_LEN];

static void fill_msg(void)
{
    aead_prng prng;
    size_t i;

    aead_prng_seed(&prng, 0x534D33u ^ 0x5A5A5A5Au);
    aead_prng_bytes(&prng, g_msg, sizeof(g_msg));
    for (i = 0u; i < sizeof(g_msg); i++) {
        /* Sprinkle zero runs so a block full of zeros is exercised. */
        if ((i % 8191u) == 0u) {
            size_t k;

            for (k = 0u; k < 64u && i + k < sizeof(g_msg); k++) {
                g_msg[i + k] = 0u;
            }
        }
    }
}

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

static void check_len(size_t len, size_t *cases, size_t *mismatches)
{
    uint8_t ours[32];
    uint8_t theirs[32];
    size_t out_len = 0u;

    if (aead_digest(AEAD_DIGEST_SM3, g_msg, len, ours, sizeof(ours),
                    &out_len) != AEAD_OK) {
        AEAD_CHECK_MSG(0, "aead_digest(SM3) failed");
        return;
    }
    if (out_len != 32u) {
        AEAD_CHECK_MSG(0, "aead_digest(SM3) returned the wrong length");
        return;
    }
    if (ossl_sm3(g_msg, len, theirs) != 0) {
        AEAD_CHECK_MSG(0, "OpenSSL SM3 failed");
        return;
    }
    (*cases)++;
    if (memcmp(ours, theirs, 32u) != 0) {
        (*mismatches)++;
        printf("SM3 mismatch at len=%lu ours=%s ossl=%s\n",
               (unsigned long)len, aead_hex_trunc(ours, 32u),
               aead_hex_trunc(theirs, 32u));
    }
}

AEAD_TEST(digest_sm3_diff_openssl_exhaustive)
{
    size_t cases = 0u;
    size_t mismatches = 0u;
    size_t len;

    fill_msg();
    for (len = 0u; len <= 300u; len++) {
        check_len(len, &cases, &mismatches);
    }

    AEAD_CHECK_EQ_U64(cases, 301u);
    AEAD_CHECK_EQ_U64(mismatches, 0u);
    printf("sm3 diff: %lu lengths in [0,300], %lu mismatches\n",
           (unsigned long)cases, (unsigned long)mismatches);
}

AEAD_TEST(digest_sm3_diff_openssl_random)
{
    aead_prng prng;
    size_t cases = 0u;
    size_t mismatches = 0u;
    size_t i;

    fill_msg();
    aead_prng_seed(&prng, 0x534D33u ^ 0xC0FFEEu);

    for (i = 0u; i < 200u; i++) {
        size_t len;

        switch (i % 4u) {
        case 0u:
            /* Block-adjacent sizes: the padding edge cases. */
            len = (size_t)aead_prng_below(&prng, 400u);
            break;
        case 1u:
            len = (size_t)aead_prng_below(&prng, 65536u);
            break;
        default:
            len = (size_t)aead_prng_below(&prng, SM3_MAX_LEN + 1u);
            break;
        }
        check_len(len, &cases, &mismatches);
    }

    AEAD_CHECK_EQ_U64(cases, 200u);
    AEAD_CHECK_EQ_U64(mismatches, 0u);
    printf("sm3 diff: %lu random lengths in [0,1MiB], %lu mismatches\n",
           (unsigned long)cases, (unsigned long)mismatches);
}

AEAD_TEST(digest_sm3_diff_openssl_streaming)
{
    /* The differential above only exercises the one-shot path.  Feed a 1 MiB
     * message through update() in awkward chunks and compare to OpenSSL. */
    static const size_t steps[] = { 1u, 7u, 63u, 64u, 65u, 4096u, 65537u };
    uint8_t theirs[32];
    size_t si;

    fill_msg();
    AEAD_CHECK(ossl_sm3(g_msg, SM3_MAX_LEN, theirs) == 0);

    for (si = 0u; si < sizeof(steps) / sizeof(steps[0]); si++) {
        aead_digest_ctx ctx;
        uint8_t ours[32];
        size_t out_len = 0u;
        size_t off = 0u;

        AEAD_CHECK(aead_digest_init(&ctx, AEAD_DIGEST_SM3) == AEAD_OK);
        while (off < SM3_MAX_LEN) {
            size_t n = steps[si];

            if (n > SM3_MAX_LEN - off) {
                n = SM3_MAX_LEN - off;
            }
            AEAD_CHECK(aead_digest_update(&ctx, g_msg + off, n) == AEAD_OK);
            off += n;
        }
        AEAD_CHECK(aead_digest_final(&ctx, ours, sizeof(ours), &out_len)
                   == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, 32u);
        AEAD_CHECK_EQ_MEM(ours, theirs, 32u);
        aead_digest_clear(&ctx);
    }
}
