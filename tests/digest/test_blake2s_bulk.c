/* BLAKE2s bulk-path equivalence and boundary coverage.
 *
 * The T91 rewrite added aead_blake2s_compress_bulk() and routed the update()
 * loop through it, mirroring BLAKE2b.  A bulk path is a second implementation of
 * the counter bookkeeping, so it can disagree with the per-block path exactly at
 * the boundaries where the caller hands over control:
 *
 *   - lengths just under, at, and just over one block (63/64/65)
 *   - the "leave one byte for finalisation" split (the bulk loop uses
 *     nblocks = (len - 1) / block, so the last byte must stay buffered)
 *   - fragmentation invariance: any split of the same input must give the same
 *     digest, because update() is allowed to be called with arbitrary chunks
 *
 * Absolute correctness of BLAKE2s is established by the RFC 7693 KAT and by the
 * OpenSSL differential test; this file is about the streaming bookkeeping that
 * the new bulk path introduced.
 */
#include "runner.h"

#include <string.h>

#include "aead/aead.h"
#include "aead/aead_digest.h"

#define B2S_MAX (200000u)

static uint8_t g_msg[B2S_MAX];
static uint8_t g_one[32];
static uint8_t g_frag[32];

static void fill(void)
{
    unsigned i;

    for (i = 0u; i < B2S_MAX; i++) {
        g_msg[i] = (uint8_t)(i * 37u + 11u);
    }
}

static void oneshot(size_t n, uint8_t out[32])
{
    AEAD_CHECK_EQ_U64((uint64_t)aead_blake2s(g_msg, n, out), (uint64_t)AEAD_OK);
}

/* Stream the same buffer in chunks of `step` bytes. */
static void streamed(size_t n, size_t step, uint8_t out[32])
{
    aead_digest_ctx ctx;
    size_t off = 0u;

    AEAD_CHECK_EQ_U64((uint64_t)aead_digest_init(&ctx, AEAD_DIGEST_BLAKE2S),
                      (uint64_t)AEAD_OK);
    while (off < n) {
        size_t take = (n - off < step) ? (n - off) : step;

        AEAD_CHECK_EQ_U64((uint64_t)aead_digest_update(&ctx, g_msg + off, take),
                          (uint64_t)AEAD_OK);
        off += take;
    }
    AEAD_CHECK_EQ_U64((uint64_t)aead_digest_final(&ctx, out, 32u, NULL),
                      (uint64_t)AEAD_OK);
    aead_digest_clear(&ctx);
}

AEAD_TEST(blake2s_bulk_block_boundaries)
{
    static const size_t lens[] = {
        0u, 1u, 2u, 63u, 64u, 65u, 66u, 127u, 128u, 129u,
        191u, 192u, 193u, 255u, 256u, 257u, 511u, 512u, 513u, 1024u
    };
    size_t i;

    fill();
    for (i = 0u; i < sizeof(lens) / sizeof(lens[0]); i++) {
        size_t n = lens[i];
        size_t step;

        oneshot(n, g_one);
        /* Every chunk size that matters for the block split, plus larger ones
         * that drive the bulk loop many times. */
        for (step = 1u; step <= n + 1u; step = (step < 64u) ? step + 1u
                                                            : step * 2u) {
            streamed(n, step, g_frag);
            AEAD_CHECK_EQ_MEM(g_frag, g_one, 32u);
        }
        /* One single big chunk exercises the bulk path proper. */
        streamed(n, n ? n : 1u, g_frag);
        AEAD_CHECK_EQ_MEM(g_frag, g_one, 32u);
    }
}

AEAD_TEST(blake2s_bulk_long_input)
{
    size_t n;

    fill();
    for (n = 4096u; n <= B2S_MAX; n *= 2u) {
        oneshot(n, g_one);
        streamed(n, 64u, g_frag);
        AEAD_CHECK_EQ_MEM(g_frag, g_one, 32u);
        streamed(n, 1u, g_frag);
        AEAD_CHECK_EQ_MEM(g_frag, g_one, 32u);
    }
}

AEAD_TEST(blake2s_bulk_uneven_fragmentation)
{
    /* Deliberately awkward splits that keep crossing the 64-byte boundary, so
     * the buffered-byte bookkeeping is exercised instead of always landing on a
     * block edge. */
    static const size_t pattern[] = { 1u, 63u, 65u, 2u, 64u, 127u, 3u };
    size_t n;

    fill();
    for (n = 100u; n <= 5000u; n += 37u) {
        aead_digest_ctx ctx;
        size_t off = 0u;
        size_t pi = 0u;

        oneshot(n, g_one);
        AEAD_CHECK_EQ_U64((uint64_t)aead_digest_init(&ctx, AEAD_DIGEST_BLAKE2S),
                          (uint64_t)AEAD_OK);
        while (off < n) {
            size_t take = pattern[pi % (sizeof(pattern) / sizeof(pattern[0]))];

            if (take > n - off) {
                take = n - off;
            }
            AEAD_CHECK_EQ_U64((uint64_t)aead_digest_update(&ctx, g_msg + off,
                                                           take),
                              (uint64_t)AEAD_OK);
            off += take;
            pi++;
        }
        AEAD_CHECK_EQ_U64((uint64_t)aead_digest_final(&ctx, g_frag, 32u, NULL),
                          (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_MEM(g_frag, g_one, 32u);
        aead_digest_clear(&ctx);
    }
}
