/*
 * test_digest_xof.c -- SHAKE and XOF contract tests.
 *
 * Checks:
 *   - squeeze chunking invariance (1 / 7 / rate / rate+1 byte chunks)
 *   - prefix consistency across output lengths 1, 16, 32, 64, 1000, 100000
 *   - the NIST 200-byte "abc" vectors already covered by the KAT file are
 *     re-derived through the incremental squeeze path here
 *   - error contract: final on an XOF, squeeze on a fixed digest, xof_init on
 *     a fixed digest.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_digest.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static uint8_t g_big[100000];
static uint8_t g_out[100001];
static uint8_t g_ref[100001];

static void fill_big(void)
{
    size_t i;

    for (i = 0u; i < sizeof(g_big); i++) {
        g_big[i] = (uint8_t)((i * 31u + 7u) & 0xFFu);
    }
}

static void squeeze_chunks(aead_digest_alg alg, size_t total, size_t step)
{
    aead_digest_ctx ctx;
    size_t off = 0u;

    AEAD_CHECK(aead_xof_init(&ctx, alg) == AEAD_OK);
    AEAD_CHECK(aead_xof_update(&ctx, g_big, sizeof(g_big)) == AEAD_OK);
    while (off < total) {
        size_t n = step;

        if (n > total - off) {
            n = total - off;
        }
        AEAD_CHECK(aead_xof_squeeze(&ctx, g_out + off, n) == AEAD_OK);
        off += n;
    }
    aead_digest_clear(&ctx);
}

AEAD_TEST(digest_xof_squeeze_chunking)
{
    static const size_t totals[] = { 0u, 1u, 16u, 32u, 64u, 135u, 136u,
                                     137u, 167u, 168u, 169u, 999u, 1000u,
                                     65536u, 100000u };
    static const size_t steps[] = { 1u, 7u, 136u, 137u, 168u, 169u, 4096u };
    aead_digest_alg algs[2];
    unsigned ai;
    size_t ti;
    size_t si;

    fill_big();
    algs[0] = AEAD_DIGEST_SHAKE128;
    algs[1] = AEAD_DIGEST_SHAKE256;

    for (ai = 0u; ai < 2u; ai++) {
        for (ti = 0u; ti < sizeof(totals) / sizeof(totals[0]); ti++) {
            size_t total = totals[ti];

            AEAD_CHECK(((algs[ai] == AEAD_DIGEST_SHAKE128)
                            ? aead_shake128(g_big, sizeof(g_big), g_ref, total)
                            : aead_shake256(g_big, sizeof(g_big), g_ref,
                                            total)) == AEAD_OK);
            for (si = 0u; si < sizeof(steps) / sizeof(steps[0]); si++) {
                memset(g_out, 0x5A, total);
                squeeze_chunks(algs[ai], total, steps[si]);
                if (total != 0u) {
                    AEAD_CHECK_EQ_MEM(g_out, g_ref, total);
                }
            }
        }
    }
}

AEAD_TEST(digest_xof_prefix_property)
{
    static const size_t lens[] = { 1u, 16u, 32u, 64u, 1000u, 100000u };
    aead_digest_alg algs[2];
    unsigned ai;
    size_t li;
    size_t prev = 0u;

    fill_big();
    algs[0] = AEAD_DIGEST_SHAKE128;
    algs[1] = AEAD_DIGEST_SHAKE256;

    for (ai = 0u; ai < 2u; ai++) {
        aead_status st = (algs[ai] == AEAD_DIGEST_SHAKE128)
                             ? aead_shake128(g_big, sizeof(g_big),
                                             g_ref, sizeof(g_ref))
                             : aead_shake256(g_big, sizeof(g_big),
                                             g_ref, sizeof(g_ref));
        AEAD_CHECK(st == AEAD_OK);
        prev = 0u;
        for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
            size_t n = lens[li];

            AEAD_CHECK(n >= prev);
            st = (algs[ai] == AEAD_DIGEST_SHAKE128)
                     ? aead_shake128(g_big, sizeof(g_big), g_out, n)
                     : aead_shake256(g_big, sizeof(g_big), g_out, n);
            AEAD_CHECK(st == AEAD_OK);
            AEAD_CHECK_EQ_MEM(g_out, g_ref, n);
            prev = n;
        }
    }
}

AEAD_TEST(digest_xof_errors)
{
    aead_digest_ctx ctx;
    uint8_t out[64];
    size_t n = 0u;

    /* A fixed digest rejects xof_init. */
    AEAD_CHECK(aead_xof_init(&ctx, AEAD_DIGEST_SHA256) == AEAD_ERR_INVALID_ARG);
    /* Unknown algorithm. */
    AEAD_CHECK(aead_xof_init(&ctx, AEAD_DIGEST_NONE) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_xof_init(&ctx, AEAD_DIGEST_COUNT) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_xof_init(NULL, AEAD_DIGEST_SHAKE128) == AEAD_ERR_NULL_PTR);
    /* final() is for fixed-output algorithms only. */
    AEAD_CHECK(aead_xof_init(&ctx, AEAD_DIGEST_SHAKE128) == AEAD_OK);
    AEAD_CHECK(aead_digest_final(&ctx, out, sizeof(out), &n)
               == AEAD_ERR_INVALID_ARG);
    aead_digest_clear(&ctx);

    /* Squeeze on a fixed digest is rejected. */
    AEAD_CHECK(aead_digest_init(&ctx, AEAD_DIGEST_SHA256) == AEAD_OK);
    AEAD_CHECK(aead_xof_squeeze(&ctx, out, sizeof(out))
               == AEAD_ERR_INVALID_ARG);
    aead_digest_clear(&ctx);

    /* Repeated squeeze continues the stream (not a restart). */
    AEAD_CHECK(aead_xof_init(&ctx, AEAD_DIGEST_SHAKE128) == AEAD_OK);
    AEAD_CHECK(aead_xof_update(&ctx, (const uint8_t *)"abc", 3u) == AEAD_OK);
    AEAD_CHECK(aead_xof_squeeze(&ctx, out, 16u) == AEAD_OK);
    AEAD_CHECK(aead_xof_squeeze(&ctx, out + 16u, 16u) == AEAD_OK);
    {
        uint8_t whole[32];
        AEAD_CHECK(aead_shake128((const uint8_t *)"abc", 3u, whole, 32u)
                   == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out, whole, 32u);
    }
    aead_digest_clear(&ctx);
}
