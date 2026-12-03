/*
 * test_digest_sm3_batch.c -- multi-message SM3 batch API.
 *
 * Absolute correctness comes from three independent sources:
 *   - the GB/T 32905-2016 Appendix A KATs (re-used from test_digest_sm3.c);
 *   - the frozen single-message aead_sm3(), which is itself KAT-tested;
 *   - OpenSSL SM3 (test_digest_sm3_batch_openssl.c, linked when available).
 *
 * This file is about the batch-specific surface: lane interleaving, mixed
 * lengths, the common-prefix / tail split, empty messages, the streaming
 * context, and the error contract.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_cpu.h>
#include <aead/aead_digest.h>
#include <aead/aead_sm3_batch.h>

#include "aead_digest_internal.h"
#if defined(AEAD_ARCH_X86_64)
#include "../../src/x86/aead_x86_digest_internal.h"
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define BATCH_MAX_MSG 8192u
#define BATCH_BIG_MSG 65536u

static uint8_t g_msgs[AEAD_SM3_BATCH_MAX][BATCH_MAX_MSG];
static const uint8_t *g_ptrs[AEAD_SM3_BATCH_MAX];
static uint8_t g_ref[AEAD_SM3_BATCH_MAX][32];
static uint8_t g_out[AEAD_SM3_BATCH_MAX][32];

/* D1 regression buffers: a full 64 KiB message per lane, so the common
 * prefix spans 1024 blocks and any dummy-lane over-read is far past a 64-byte
 * buffer (and past the end of a mapped page in a Release build). */
static uint8_t g_big_msgs[AEAD_SM3_BATCH_MAX][BATCH_BIG_MSG];
static const uint8_t *g_big_ptrs[AEAD_SM3_BATCH_MAX];
static uint8_t g_big_ref[AEAD_SM3_BATCH_MAX][32];
static uint8_t g_big_out[AEAD_SM3_BATCH_MAX][32];

/* Deterministic PRNG so a failure is reproducible. */
static uint32_t g_rng = 0x12345678u;

static uint32_t rng_next(void)
{
    g_rng ^= g_rng << 13u;
    g_rng ^= g_rng >> 17u;
    g_rng ^= g_rng << 5u;
    return g_rng;
}

static void fill_msgs(size_t n, size_t max_len)
{
    size_t l;
    size_t i;

    for (l = 0u; l < n; l++) {
        g_ptrs[l] = g_msgs[l];
        for (i = 0u; i < max_len; i++) {
            g_msgs[l][i] = (uint8_t)rng_next();
        }
    }
}

/* Hash every lane with the frozen single-message API. */
static void fill_ref(size_t n, const size_t *lens)
{
    size_t l;

    for (l = 0u; l < n; l++) {
        AEAD_CHECK(aead_sm3(g_msgs[l], lens[l], g_ref[l]) == AEAD_OK);
    }
}

AEAD_TEST(sm3_batch_kat_gbt32905)
{
    static const char m0[1] = { '\0' };
    static const char mabc[3] = { 'a', 'b', 'c' };
    static const char m64[65] =
        "abcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcd";
    const uint8_t *msgs[3];
    size_t lens[3];
    static const char *want[3];
    uint8_t outs[3 * 32];
    uint8_t single[32];
    size_t want_len = 0u;
    uint8_t expect[32];
    size_t i;

    msgs[0] = (const uint8_t *)m0;
    msgs[1] = (const uint8_t *)mabc;
    msgs[2] = (const uint8_t *)m64;
    lens[0] = 0u;
    lens[1] = 3u;
    lens[2] = 64u;
    want[0] = "1ab21d8355cfa17f8e61194831e81a8f22bec8c728fefb747ed035eb5082aa2b";
    want[1] = "66c7f0f462eeedd9d1f2d46bdc10e4e24167c4875cf2f7a2297da02b8f4ba8e0";
    want[2] = "debe9ff92275b8a138604889c18e5a4d6fdb70e5387e5765293dcba39c0c5732";

    AEAD_CHECK(aead_sm3_batch(msgs, lens, 3u, outs) == AEAD_OK);
    for (i = 0u; i < 3u; i++) {
        AEAD_CHECK(aead_hex_decode(want[i], expect, sizeof(expect), &want_len)
                   == 0);
        AEAD_CHECK_EQ_U64(want_len, 32u);
        AEAD_CHECK_EQ_MEM(outs + 32u * i, expect, 32u);
    }

    /* n == 1 must be bit-identical to aead_sm3(). */
    AEAD_CHECK(aead_sm3_batch(&msgs[1], &lens[1], 1u, outs) == AEAD_OK);
    AEAD_CHECK(aead_sm3(msgs[1], lens[1], single) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(outs, single, 32u);
}

AEAD_TEST(sm3_batch_vs_single_lengths)
{
    /* Boundary lengths: 0, 55/56/57 padding edge, 63/64/65 block edge. */
    static const size_t lens0[] = {
        0u, 1u, 3u, 55u, 56u, 57u, 63u, 64u, 65u, 119u, 120u, 121u,
        127u, 128u, 129u, 255u, 256u, 257u, 1024u
    };
    size_t li;

    fill_msgs(8u, BATCH_MAX_MSG);
    for (li = 0u; li < sizeof(lens0) / sizeof(lens0[0]); li++) {
        size_t lens[8];
        size_t l;

        for (l = 0u; l < 8u; l++) {
            lens[l] = lens0[li] + l * 7u;
        }
        fill_ref(8u, lens);
        AEAD_CHECK(aead_sm3_batch(g_ptrs, lens, 8u, g_out[0]) == AEAD_OK);
        for (l = 0u; l < 8u; l++) {
            AEAD_CHECK_EQ_MEM(g_out[l], g_ref[l], 32u);
        }
    }
}

AEAD_TEST(sm3_batch_vs_single_lane_counts)
{
    size_t n;

    for (n = 2u; n <= AEAD_SM3_BATCH_MAX; n++) {
        size_t lens[AEAD_SM3_BATCH_MAX];
        size_t l;

        fill_msgs(n, 2048u);
        for (l = 0u; l < n; l++) {
            lens[l] = (size_t)((rng_next() % 5000u) & ~0u);
        }
        fill_ref(n, lens);
        AEAD_CHECK(aead_sm3_batch(g_ptrs, lens, n, g_out[0]) == AEAD_OK);
        for (l = 0u; l < n; l++) {
            AEAD_CHECK_EQ_MEM(g_out[l], g_ref[l], 32u);
        }
    }
}

AEAD_TEST(sm3_batch_vs_single_mixed_lengths)
{
    /* Deliberately non-uniform lengths in one batch: some lanes take the
     * common-prefix SIMD path, the rest finish scalar. */
    size_t lens[AEAD_SM3_BATCH_MAX];
    size_t l;
    size_t iter;

    fill_msgs(AEAD_SM3_BATCH_MAX, BATCH_MAX_MSG);
    for (iter = 0u; iter < 40u; iter++) {
        for (l = 0u; l < AEAD_SM3_BATCH_MAX; l++) {
            size_t r = rng_next() % 8u;

            switch (r) {
            case 0u:  lens[l] = 0u; break;
            case 1u:  lens[l] = 55u + (rng_next() % 2u); break;
            case 2u:  lens[l] = 63u + (rng_next() % 3u); break;
            case 3u:  lens[l] = 64u * (rng_next() % 4u); break;
            case 4u:  lens[l] = 1000u + (rng_next() % 2000u); break;
            case 5u:  lens[l] = 4096u + (rng_next() % 4000u); break;
            default:  lens[l] = rng_next() % BATCH_MAX_MSG; break;
            }
        }
        fill_ref(AEAD_SM3_BATCH_MAX, lens);
        AEAD_CHECK(aead_sm3_batch(g_ptrs, lens, AEAD_SM3_BATCH_MAX,
                                  g_out[0]) == AEAD_OK);
        for (l = 0u; l < AEAD_SM3_BATCH_MAX; l++) {
            AEAD_CHECK_EQ_MEM(g_out[l], g_ref[l], 32u);
        }
    }
}

AEAD_TEST(sm3_batch_null_and_empty)
{
    static const uint8_t zero = 0u;
    const uint8_t *msgs[3];
    size_t lens[3];
    uint8_t outs[3 * 32];
    uint8_t empty[32];

    /* A NULL message with len 0 is legal and must match the empty digest. */
    AEAD_CHECK(aead_sm3(&zero, 0u, empty) == AEAD_OK);
    msgs[0] = NULL;
    msgs[1] = &zero;
    msgs[2] = &zero;
    lens[0] = 0u;
    lens[1] = 0u;
    lens[2] = 1u;
    AEAD_CHECK(aead_sm3_batch(msgs, lens, 3u, outs) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(outs + 0u, empty, 32u);
    AEAD_CHECK_EQ_MEM(outs + 32u, empty, 32u);
    AEAD_CHECK(aead_sm3(&zero, 1u, g_ref[0]) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(outs + 64u, g_ref[0], 32u);
}

AEAD_TEST(sm3_batch_streaming_vs_single)
{
    size_t iter;
    size_t l;

    for (iter = 0u; iter < 12u; iter++) {
        aead_sm3_batch_ctx ctx;
        size_t lens[AEAD_SM3_BATCH_MAX];
        size_t off[AEAD_SM3_BATCH_MAX];
        size_t step[AEAD_SM3_BATCH_MAX];
        size_t done[AEAD_SM3_BATCH_MAX];
        uint8_t out[32];
        uint8_t whole[32];

        fill_msgs(AEAD_SM3_BATCH_MAX, 3000u);
        for (l = 0u; l < AEAD_SM3_BATCH_MAX; l++) {
            lens[l] = rng_next() % 2500u;
            off[l] = 0u;
            step[l] = (rng_next() % 300u) + 1u;
            done[l] = 0u;
            AEAD_CHECK(aead_sm3(g_msgs[l], lens[l], g_ref[l]) == AEAD_OK);
        }
        AEAD_CHECK(aead_sm3_batch_init(&ctx, AEAD_SM3_BATCH_MAX) == AEAD_OK);

        /* Round-robin updates until every lane is fed. */
        for (;;) {
            int all_done = 1;

            for (l = 0u; l < AEAD_SM3_BATCH_MAX; l++) {
                if (off[l] < lens[l]) {
                    size_t take = step[l];

                    all_done = 0;
                    if (take > lens[l] - off[l]) {
                        take = lens[l] - off[l];
                    }
                    AEAD_CHECK(aead_sm3_batch_update(&ctx, l,
                                                     g_msgs[l] + off[l], take)
                               == AEAD_OK);
                    off[l] += take;
                }
            }
            if (all_done) {
                break;
            }
        }

        for (l = 0u; l < AEAD_SM3_BATCH_MAX; l++) {
            AEAD_CHECK(aead_sm3_batch_final(&ctx, l, out) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(out, g_ref[l], 32u);
            /* Second final on the same lane is a state error. */
            AEAD_CHECK(aead_sm3_batch_final(&ctx, l, whole)
                       == AEAD_ERR_STATE);
        }
        aead_sm3_batch_clear(&ctx);
        (void)done;
    }
}

AEAD_TEST(sm3_batch_contract)
{
    aead_sm3_batch_ctx ctx;
    uint8_t out[32];
    const uint8_t *msgs[2];
    size_t lens[2];

    AEAD_CHECK(aead_sm3_batch(NULL, NULL, 1u, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_sm3_batch(msgs, NULL, 1u, out) == AEAD_ERR_NULL_PTR);
    msgs[0] = (const uint8_t *)"";
    lens[0] = 0u;
    AEAD_CHECK(aead_sm3_batch(msgs, lens, 0u, out) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_sm3_batch(msgs, lens, AEAD_SM3_BATCH_MAX + 1u, out)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_sm3_batch(msgs, lens, 1u, NULL) == AEAD_ERR_NULL_PTR);

    AEAD_CHECK(aead_sm3_batch_init(NULL, 1u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_sm3_batch_init(&ctx, 0u) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_sm3_batch_init(&ctx, AEAD_SM3_BATCH_MAX + 1u)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_sm3_batch_init(&ctx, 2u) == AEAD_OK);

    AEAD_CHECK(aead_sm3_batch_update(NULL, 0u, msgs[0], 0u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_sm3_batch_update(&ctx, 2u, msgs[0], 0u)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_sm3_batch_update(&ctx, 0u, NULL, 1u)
               == AEAD_ERR_NULL_PTR);

    AEAD_CHECK(aead_sm3_batch_final(&ctx, 0u, out) == AEAD_OK);
    AEAD_CHECK(aead_sm3_batch_update(&ctx, 0u, msgs[0], 0u)
               == AEAD_ERR_STATE);
    AEAD_CHECK(aead_sm3_batch_final(&ctx, 0u, out) == AEAD_ERR_STATE);

    /* A zeroed context must be reported as corrupt, not crash. */
    aead_sm3_batch_clear(&ctx);
    AEAD_CHECK(aead_sm3_batch_update(&ctx, 0u, msgs[0], 0u)
               == AEAD_ERR_CTX_CORRUPT);
    AEAD_CHECK(aead_sm3_batch_final(&ctx, 0u, out)
               == AEAD_ERR_CTX_CORRUPT);

    /* The batch context is 64-byte aligned and fits the documented size. */
    AEAD_CHECK_EQ_U64((uint64_t)AEAD_SM3_BATCH_CTX_BYTES, 4096u);
}

AEAD_TEST(sm3_batch_matches_single_repeat)
{
    /* The forced-soft (portable) path is exercised by running this binary under
     * AEAD_FORCE_BACKEND=soft; see the shell evidence.  Here the invariant is
     * simply that the batch agrees with the frozen single-message API. */
    size_t lens[8];
    size_t l;

    fill_msgs(8u, 2048u);
    for (l = 0u; l < 8u; l++) {
        lens[l] = (rng_next() % 3000u) + 1u;
    }
    fill_ref(8u, lens);
    AEAD_CHECK(aead_sm3_batch(g_ptrs, lens, 8u, g_out[0]) == AEAD_OK);
    for (l = 0u; l < 8u; l++) {
        AEAD_CHECK_EQ_MEM(g_out[l], g_ref[l], 32u);
    }
}

/*
 * D1 regression: the one-shot driver pads a partial chunk with dummy lanes
 * (state zeroed, output discarded) but the multi-lane kernel still reads
 * `common` 64-byte blocks from every lane pointer.  A dummy pointer must
 * therefore reference at least `common` blocks.  Before the fix it pointed at
 * a single 64-byte zero block, so any n % simd != 0 with messages longer than
 * one block read out of bounds (ASan global-buffer-overflow; Release SIGSEGV
 * once `common` is large enough to leave the mapped page).
 *
 * The lane counts exercised depend on the host: 16 on AVX-512, 8 on AVX2.
 * n = 3, 5 leave dummy lanes under both; n = 8, 15 leave them only under
 * 16-lane; n = 17 leaves them under both.  The 64 KiB length makes the
 * over-read cross a page boundary even without ASan.
 */
AEAD_TEST(sm3_batch_dummy_lane_no_oob)
{
    static const size_t ns[] = { 3u, 5u, 8u, 15u, 17u };
    size_t ni;

    for (ni = 0u; ni < sizeof(ns) / sizeof(ns[0]); ni++) {
        size_t n = ns[ni];
        size_t lens[AEAD_SM3_BATCH_MAX];
        size_t l;
        size_t i;

        for (l = 0u; l < n; l++) {
            for (i = 0u; i < BATCH_BIG_MSG; i++) {
                g_big_msgs[l][i] = (uint8_t)rng_next();
            }
            g_big_ptrs[l] = g_big_msgs[l];
            lens[l] = BATCH_BIG_MSG;
            AEAD_CHECK(aead_sm3(g_big_msgs[l], lens[l], g_big_ref[l])
                       == AEAD_OK);
        }
        AEAD_CHECK(aead_sm3_batch(g_big_ptrs, lens, n, g_big_out[0])
                   == AEAD_OK);
        for (l = 0u; l < n; l++) {
            AEAD_CHECK_EQ_MEM(g_big_out[l], g_big_ref[l], 32u);
        }
    }

    /* Mixed lengths: the common prefix is still many blocks, and the shorter
     * lanes finish scalar while the dummy lanes keep the chunk full. */
    for (ni = 0u; ni < sizeof(ns) / sizeof(ns[0]); ni++) {
        size_t n = ns[ni];
        size_t lens[AEAD_SM3_BATCH_MAX];
        size_t l;
        size_t i;

        for (l = 0u; l < n; l++) {
            for (i = 0u; i < BATCH_BIG_MSG; i++) {
                g_big_msgs[l][i] = (uint8_t)rng_next();
            }
            g_big_ptrs[l] = g_big_msgs[l];
            lens[l] = BATCH_BIG_MSG - (l * 64u);
            AEAD_CHECK(aead_sm3(g_big_msgs[l], lens[l], g_big_ref[l])
                       == AEAD_OK);
        }
        AEAD_CHECK(aead_sm3_batch(g_big_ptrs, lens, n, g_big_out[0])
                   == AEAD_OK);
        for (l = 0u; l < n; l++) {
            AEAD_CHECK_EQ_MEM(g_big_out[l], g_big_ref[l], 32u);
        }
    }

    /* Boundary negative controls: common == 1 (exactly one block each) and
     * common == 0 (shorter than a block) never read past a 64-byte buffer. */
    {
        static const size_t edge[] = { 0u, 63u, 64u, 65u };
        size_t ei;

        for (ei = 0u; ei < sizeof(edge) / sizeof(edge[0]); ei++) {
            size_t n = 3u;
            size_t lens[3];
            size_t l;

            for (l = 0u; l < n; l++) {
                lens[l] = edge[ei];
                g_big_ptrs[l] = g_big_msgs[l];
                AEAD_CHECK(aead_sm3(g_big_msgs[l], lens[l], g_big_ref[l])
                           == AEAD_OK);
            }
            AEAD_CHECK(aead_sm3_batch(g_big_ptrs, lens, n, g_big_out[0])
                       == AEAD_OK);
            for (l = 0u; l < n; l++) {
                AEAD_CHECK_EQ_MEM(g_big_out[l], g_big_ref[l], 32u);
            }
        }
    }
}

#if defined(AEAD_ARCH_X86_64)
/*
 * D2 coverage: on a host with AVX-512 the batch driver always picks the
 * 16-lane kernel (the SOFT override is the only lane override it honours), so
 * the 8-lane AVX2 kernel is unreachable through the public batch API.  Drive
 * it directly and require byte-identical chaining values to the scalar
 * compress for every block count -- the same contract the 16-lane kernel is
 * held to.  The runtime AVX2 check keeps the qemu CPU matrix green on models
 * without AVX2 (the kernel body is compiled with -mavx2, so calling it on such
 * a model would trap).
 */
AEAD_TEST(sm3_batch_avx2_kernel_vs_scalar)
{
    static const uint32_t iv[8] = {
        0x7380166fu, 0x4914b2b9u, 0x172442d7u, 0xda8a0600u,
        0xa96f30bcu, 0x163138aau, 0xe38dee4du, 0xb0fb0e4eu
    };
    uint32_t states[8 * 8];
    uint32_t ref[8];
    const uint8_t *data[8];
    size_t blocks;
    size_t b;
    unsigned w;
    size_t i;

    if (aead_cpu_has(AEAD_CPU_AVX2) == 0) {
        return;
    }

    for (i = 0u; i < 8u; i++) {
        size_t k;

        for (k = 0u; k < BATCH_MAX_MSG; k++) {
            g_msgs[i][k] = (uint8_t)rng_next();
        }
        data[i] = g_msgs[i];
    }

    for (blocks = 0u; blocks <= 8u; blocks++) {
        for (w = 0u; w < 8u; w++) {
            for (i = 0u; i < 8u; i++) {
                states[w * 8u + i] = iv[w];
            }
        }
        aead_sm3_avx2_blocks(states, data, 8u, blocks);
        for (i = 0u; i < 8u; i++) {
            for (w = 0u; w < 8u; w++) {
                ref[w] = iv[w];
            }
            for (b = 0u; b < blocks; b++) {
                aead_sm3_compress(ref, g_msgs[i] + 64u * b);
            }
            for (w = 0u; w < 8u; w++) {
                AEAD_CHECK_EQ_U64(states[w * 8u + i], ref[w]);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* AVX-512 16-lane kernel vs scalar                                   */
/* ------------------------------------------------------------------ */

/*
 * aead_sm3_avx512_blocks() is not a private curiosity: sm3b_simd_lanes()
 * returns 16 whenever the CPU advertises AVX512F|AVX512VL, so every
 * aead_sm3_batch() call with two or more messages runs THIS kernel.  The
 * AVX2 counterpart has had a parity test since the batch module landed; the
 * AVX512 one had none, which meant a corrupted rotation constant in the
 * 512-bit round macro kept the whole suite green.
 *
 * Contract checked here:
 *   - lanes = 16, states layout states[word * 16 + lane]
 *   - block counts 0..8 (0 must be a no-op, 8 crosses the tail boundary)
 *   - every lane independently equal to the scalar aead_sm3_compress() chain
 */
AEAD_TEST(sm3_batch_avx512_kernel_vs_scalar)
{
    static const uint32_t iv[8] = {
        0x7380166fu, 0x4914b2b9u, 0x172442d7u, 0xda8a0600u,
        0xa96f30bcu, 0x163138aau, 0xe38dee4du, 0xb0fb0e4eu
    };
    enum { LANES = 16 };
    uint32_t states[8 * LANES];
    uint32_t ref[8];
    const uint8_t *data[LANES];
    size_t blocks;
    size_t b;
    unsigned w;
    size_t i;

    if (aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL) == 0) {
        printf("  AVX512F+VL not advertised; 16-lane kernel skipped\n");
        return;
    }

    for (i = 0u; i < LANES; i++) {
        size_t k;

        for (k = 0u; k < BATCH_MAX_MSG; k++) {
            g_msgs[i][k] = (uint8_t)rng_next();
        }
        data[i] = g_msgs[i];
    }

    for (blocks = 0u; blocks <= 8u; blocks++) {
        for (w = 0u; w < 8u; w++) {
            for (i = 0u; i < LANES; i++) {
                states[w * LANES + i] = iv[w];
            }
        }
        aead_sm3_avx512_blocks(states, data, LANES, blocks);
        for (i = 0u; i < LANES; i++) {
            for (w = 0u; w < 8u; w++) {
                ref[w] = iv[w];
            }
            for (b = 0u; b < blocks; b++) {
                aead_sm3_compress(ref, g_msgs[i] + 64u * b);
            }
            for (w = 0u; w < 8u; w++) {
                AEAD_CHECK_EQ_U64(states[w * LANES + i], ref[w]);
            }
        }
    }
}
#endif
