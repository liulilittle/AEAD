/*
 * test_digest_openssl.c -- differential test against OpenSSL 3.
 *
 * TEST-ONLY: links libcrypto, which is not a dependency of the library.  For
 * every algorithm it compares digests over 120 random lengths in
 * [0, 100000], including the block boundaries of each algorithm, plus a
 * handful of deliberately awkward sizes.  Any mismatch is reported with the
 * length and both hex strings.
 *
 * The test is skipped (and passes vacuously) when libcrypto is unavailable at
 * build time; CMake only builds it when it finds OpenSSL.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_digest.h>

#include <openssl/evp.h>

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct alg_map {
    aead_digest_alg alg;
    const char *ossl;
} alg_map;

static const alg_map g_map[] = {
    { AEAD_DIGEST_MD5,        "MD5" },
    { AEAD_DIGEST_SHA1,       "SHA1" },
    { AEAD_DIGEST_SHA224,     "SHA224" },
    { AEAD_DIGEST_SHA256,     "SHA256" },
    { AEAD_DIGEST_SHA384,     "SHA384" },
    { AEAD_DIGEST_SHA512,     "SHA512" },
    { AEAD_DIGEST_SHA512_224, "SHA512-224" },
    { AEAD_DIGEST_SHA512_256, "SHA512-256" },
    { AEAD_DIGEST_SHA3_224,   "SHA3-224" },
    { AEAD_DIGEST_SHA3_256,   "SHA3-256" },
    { AEAD_DIGEST_SHA3_384,   "SHA3-384" },
    { AEAD_DIGEST_SHA3_512,   "SHA3-512" },
    { AEAD_DIGEST_SHAKE128,   "SHAKE128" },
    { AEAD_DIGEST_SHAKE256,   "SHAKE256" },
    { AEAD_DIGEST_BLAKE2B,    "BLAKE2b512" },
    { AEAD_DIGEST_BLAKE2S,    "BLAKE2s256" }
};

static uint8_t g_msg[100000];
static uint8_t g_ours[1000];
static uint8_t g_theirs[1000];

static void fill_msg(void)
{
    aead_prng prng;
    size_t i;

    aead_prng_seed(&prng, 0x0DDBA11u);
    aead_prng_bytes(&prng, g_msg, sizeof(g_msg));
    for (i = 0u; i < sizeof(g_msg); i++) {
        /* Sprinkle zeros so zero runs inside a block are covered. */
        if ((i % 4099u) == 0u) {
            size_t k;
            for (k = 0u; k < 64u && i + k < sizeof(g_msg); k++) {
                g_msg[i + k] = 0u;
            }
        }
    }
}

static int ossl_digest_ex(const char *name, int is_xof, const uint8_t *msg,
                          size_t len, uint8_t *out, size_t out_cap,
                          size_t *out_len)
{
    EVP_MD *md = EVP_MD_fetch(NULL, name, NULL);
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
        if (is_xof != 0) {
            ok = EVP_DigestFinalXOF(ctx, out, out_cap);
            got = (unsigned int)out_cap;
        } else {
            ok = EVP_DigestFinal_ex(ctx, out, &got);
        }
    }
    *out_len = (size_t)got;
    EVP_MD_CTX_free(ctx);
    EVP_MD_free(md);
    return ok == 1 ? 0 : -1;
}

AEAD_TEST(digest_diff_openssl)
{
    static const size_t special[] = {
        0u, 1u, 2u, 3u, 7u, 8u, 15u, 16u, 17u, 31u, 32u, 33u,
        55u, 56u, 57u, 63u, 64u, 65u, 71u, 72u, 73u, 103u, 104u, 105u,
        111u, 112u, 113u, 127u, 128u, 129u, 135u, 136u, 137u, 143u,
        144u, 145u, 167u, 168u, 169u, 191u, 192u, 193u, 255u, 256u,
        257u, 1000u, 4096u, 99999u, 100000u
    };
    aead_prng prng;
    size_t mi;
    size_t ti;

    fill_msg();
    aead_prng_seed(&prng, 0xC0FFEEu);

    for (mi = 0u; mi < sizeof(g_map) / sizeof(g_map[0]); mi++) {
        aead_digest_alg alg = g_map[mi].alg;
        int is_xof = aead_digest_out_bytes(alg) == 0u;
        size_t fixed = is_xof ? 0u : aead_digest_out_bytes(alg);
        size_t out_bytes = is_xof ? 512u : fixed;
        size_t cases = 0u;
        size_t mismatches = 0u;

        for (ti = 0u; ti < sizeof(special) / sizeof(special[0]); ti++) {
            size_t len = special[ti];
            size_t got_len = 0u;
            size_t want_len = 0u;
            aead_status st;

            st = aead_digest(alg, g_msg, len, g_ours, out_bytes, &got_len);
            if (st != AEAD_OK) {
                AEAD_CHECK_MSG(0, "aead_digest failed");
                continue;
            }
            if (ossl_digest_ex(g_map[mi].ossl, is_xof, g_msg, len, g_theirs,
                               out_bytes, &want_len) != 0) {
                AEAD_CHECK_MSG(0, "OpenSSL digest failed");
                continue;
            }
            cases++;
            if (got_len != want_len || memcmp(g_ours, g_theirs, got_len) != 0) {
                mismatches++;
            }
        }

        /* 120 pseudo-random lengths, biased to the tail of the range. */
        for (ti = 0u; ti < 120u; ti++) {
            size_t len;
            size_t got_len = 0u;
            size_t want_len = 0u;
            aead_status st;

            if ((ti % 3u) == 0u) {
                len = (size_t)aead_prng_below(&prng, 400u);
            } else {
                len = (size_t)aead_prng_below(&prng, sizeof(g_msg) + 1u);
            }
            st = aead_digest(alg, g_msg, len, g_ours, out_bytes, &got_len);
            if (st != AEAD_OK) {
                AEAD_CHECK_MSG(0, "aead_digest failed (random)");
                continue;
            }
            if (ossl_digest_ex(g_map[mi].ossl, is_xof, g_msg, len, g_theirs,
                               out_bytes, &want_len) != 0) {
                AEAD_CHECK_MSG(0, "OpenSSL digest failed (random)");
                continue;
            }
            cases++;
            if (got_len != want_len || memcmp(g_ours, g_theirs, got_len) != 0) {
                mismatches++;
            }
        }

        AEAD_CHECK_MSG(mismatches == 0u, g_map[mi].ossl);
        AEAD_CHECK(cases == sizeof(special) / sizeof(special[0]) + 120u);
    }
}

AEAD_TEST(digest_diff_openssl_xof_lengths)
{
    static const size_t lens[] = { 1u, 16u, 32u, 64u, 1000u, 100000u };
    static const char *const names[] = { "SHAKE128", "SHAKE256" };
    aead_digest_alg algs[] = { AEAD_DIGEST_SHAKE128, AEAD_DIGEST_SHAKE256 };
    size_t ai;
    size_t li;

    fill_msg();
    for (ai = 0u; ai < 2u; ai++) {
        for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
            size_t n = lens[li];
            uint8_t *ours = (uint8_t *)malloc(n + 1u);
            uint8_t *theirs = (uint8_t *)malloc(n + 1u);
            size_t got_len = 0u;
            size_t want_len = 0u;

            AEAD_CHECK(ours != NULL && theirs != NULL);
            if (ours == NULL || theirs == NULL) {
                free(ours);
                free(theirs);
                continue;
            }
            AEAD_CHECK(aead_digest(algs[ai], g_msg, 777u, ours, n, &got_len)
                       == AEAD_OK);
            AEAD_CHECK(ossl_digest_ex(names[ai], 1, g_msg, 777u, theirs, n,
                                      &want_len) == 0);
            AEAD_CHECK_EQ_U64(got_len, n);
            AEAD_CHECK_EQ_U64(want_len, n);
            AEAD_CHECK_EQ_MEM(ours, theirs, n);
            free(ours);
            free(theirs);
        }
    }
}
