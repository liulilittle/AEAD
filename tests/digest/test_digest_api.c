/*
 * test_digest_api.c -- public contract of the generic digest context.
 *
 * Everything here is API behaviour, not algorithm correctness: NULL handling,
 * phase ordering, buffer capacity, clear(), and the guarantee that a context
 * may be memcpy'd and continued at the new address (I2 in aead_common.h).
 */
#include "runner.h"

#include <aead/aead_digest.h>
#include <aead/aead_kdf.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

AEAD_TEST(digest_api_contract)
{
    aead_digest_ctx ctx;
    uint8_t out[64];
    size_t n = 0u;
    size_t i;
    aead_status st;

    AEAD_CHECK_EQ_U64(sizeof(aead_digest_ctx), AEAD_DIGEST_CTX_BYTES);
    AEAD_CHECK_EQ_U64(AEAD_DIGEST_CTX_BYTES % 64u, 0u);

    AEAD_CHECK(aead_digest_init(NULL, AEAD_DIGEST_SHA256)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_digest_init(&ctx, AEAD_DIGEST_NONE) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_digest_init(&ctx, AEAD_DIGEST_COUNT)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_digest_init(&ctx, (aead_digest_alg)999)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_digest_update(NULL, NULL, 0u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_digest_final(NULL, out, sizeof(out), &n)
               == AEAD_ERR_NULL_PTR);

    /* A cleared context is not a valid context. */
    aead_digest_clear(&ctx);
    for (i = 0u; i < AEAD_DIGEST_CTX_BYTES; i++) {
        if (ctx.opaque[i] != 0u) {
            break;
        }
    }
    AEAD_CHECK_EQ_U64(i, AEAD_DIGEST_CTX_BYTES);
    AEAD_CHECK(aead_digest_update(&ctx, (const uint8_t *)"x", 1u)
               == AEAD_ERR_CTX_CORRUPT);
    AEAD_CHECK(aead_digest_final(&ctx, out, sizeof(out), &n)
               == AEAD_ERR_CTX_CORRUPT);

    /* Normal lifecycle. */
    AEAD_CHECK(aead_digest_init(&ctx, AEAD_DIGEST_SHA256) == AEAD_OK);
    AEAD_CHECK(aead_digest_update(&ctx, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_digest_update(&ctx, NULL, 1u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_digest_update(&ctx, (const uint8_t *)"abc", 3u) == AEAD_OK);
    AEAD_CHECK(aead_digest_final(&ctx, out, 16u, &n)
               == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_digest_final(&ctx, out, 32u, &n) == AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 32u);
    AEAD_CHECK(aead_digest_final(&ctx, out, sizeof(out), &n) == AEAD_ERR_STATE);
    AEAD_CHECK(aead_digest_update(&ctx, (const uint8_t *)"d", 1u)
               == AEAD_ERR_STATE);
    aead_digest_clear(&ctx);

    /* out_len is optional. */
    AEAD_CHECK(aead_digest_init(&ctx, AEAD_DIGEST_SHA256) == AEAD_OK);
    AEAD_CHECK(aead_digest_update(&ctx, (const uint8_t *)"abc", 3u) == AEAD_OK);
    AEAD_CHECK(aead_digest_final(&ctx, out, sizeof(out), NULL) == AEAD_OK);
    aead_digest_clear(&ctx);

    /* One-shot contract. */
    AEAD_CHECK(aead_digest(AEAD_DIGEST_NONE, NULL, 0u, out, sizeof(out), &n)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_digest(AEAD_DIGEST_SHA256, NULL, 0u, NULL, sizeof(out), &n)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_digest(AEAD_DIGEST_SHA256, NULL, 1u, out, sizeof(out), &n)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_digest(AEAD_DIGEST_SHA256, NULL, 0u, out, 31u, &n)
               == AEAD_ERR_BUFFER_TOO_SMALL);
    st = aead_digest(AEAD_DIGEST_SHA256, NULL, 0u, out, 32u, &n);
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 32u);

    /* One-shot XOF: out_cap bytes are squeezed. */
    AEAD_CHECK(aead_digest(AEAD_DIGEST_SHAKE128, (const uint8_t *)"abc", 3u,
                           out, 17u, &n) == AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 17u);
}

AEAD_TEST(digest_api_memcpy_continuation)
{
    aead_digest_ctx a;
    aead_digest_ctx b;
    uint8_t out_a[32];
    uint8_t out_b[32];
    uint8_t whole[32];
    size_t na = 0u;
    size_t nb = 0u;

    AEAD_CHECK(aead_digest_init(&a, AEAD_DIGEST_SHA256) == AEAD_OK);
    AEAD_CHECK(aead_digest_update(&a, (const uint8_t *)"abcde", 5u) == AEAD_OK);
    memcpy(&b, &a, sizeof(b));
    AEAD_CHECK(aead_digest_update(&a, (const uint8_t *)"fgh", 3u) == AEAD_OK);
    AEAD_CHECK(aead_digest_update(&b, (const uint8_t *)"fgh", 3u) == AEAD_OK);
    AEAD_CHECK(aead_digest_final(&a, out_a, sizeof(out_a), &na) == AEAD_OK);
    AEAD_CHECK(aead_digest_final(&b, out_b, sizeof(out_b), &nb) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out_a, out_b, 32u);
    AEAD_CHECK(aead_digest(AEAD_DIGEST_SHA256, (const uint8_t *)"abcdefgh", 8u,
                           whole, sizeof(whole), &na) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out_a, whole, 32u);
    aead_digest_clear(&a);
    aead_digest_clear(&b);
}

AEAD_TEST(digest_api_wrappers_agree)
{
    static const aead_digest_alg algs[] = {
        AEAD_DIGEST_MD5, AEAD_DIGEST_SHA1, AEAD_DIGEST_SHA224,
        AEAD_DIGEST_SHA256, AEAD_DIGEST_SHA384, AEAD_DIGEST_SHA512,
        AEAD_DIGEST_SHA512_224, AEAD_DIGEST_SHA512_256,
        AEAD_DIGEST_SHA3_224, AEAD_DIGEST_SHA3_256, AEAD_DIGEST_SHA3_384,
        AEAD_DIGEST_SHA3_512, AEAD_DIGEST_BLAKE2B, AEAD_DIGEST_BLAKE2S
    };
    static const uint8_t msg[] = "the quick brown fox jumps over the lazy dog";
    size_t i;

    for (i = 0u; i < sizeof(algs) / sizeof(algs[0]); i++) {
        aead_digest_alg alg = algs[i];
        uint8_t a[64];
        uint8_t b[64];
        size_t n = 0u;

        AEAD_CHECK(aead_digest(alg, msg, sizeof(msg) - 1u, a, sizeof(a), &n)
                   == AEAD_OK);
        AEAD_CHECK_EQ_U64(n, aead_digest_out_bytes(alg));
        switch (alg) {
        case AEAD_DIGEST_MD5:     AEAD_CHECK(aead_md5(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_SHA1:    AEAD_CHECK(aead_sha1(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_SHA224:  AEAD_CHECK(aead_sha224(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_SHA256:
            /* Cross-check against the pre-existing aead_sha256() API so the
             * two SHA-256 paths cannot silently diverge. */
            AEAD_CHECK(aead_sha256(msg, sizeof(msg) - 1u, b) == AEAD_OK);
            break;
        case AEAD_DIGEST_SHA384:  AEAD_CHECK(aead_sha384(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_SHA512:  AEAD_CHECK(aead_sha512(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_SHA512_224: AEAD_CHECK(aead_sha512_224(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_SHA512_256: AEAD_CHECK(aead_sha512_256(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_SHA3_224: AEAD_CHECK(aead_sha3_224(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_SHA3_256: AEAD_CHECK(aead_sha3_256(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_SHA3_384: AEAD_CHECK(aead_sha3_384(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_SHA3_512: AEAD_CHECK(aead_sha3_512(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_BLAKE2B: AEAD_CHECK(aead_blake2b(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        case AEAD_DIGEST_BLAKE2S: AEAD_CHECK(aead_blake2s(msg, sizeof(msg) - 1u, b) == AEAD_OK); break;
        default: memset(b, 0, sizeof(b)); break;
        }
        AEAD_CHECK_EQ_MEM(a, b, aead_digest_out_bytes(alg));
    }
}
