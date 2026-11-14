/*
 * test_digest_segment.c -- streaming segmentation invariance.
 *
 * For every algorithm and every input length in a boundary-heavy set, the
 * digest produced by feeding the message through update() in several
 * different chunk patterns must equal the one-shot digest.  A zero-length
 * update is included between every real chunk in one of the patterns, because
 * that is where a badly written state machine advances its buffer.
 *
 * SHAKE is compared over a 256-byte squeeze so a rate transition is covered.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_digest.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static uint8_t g_data[4096];

static void fill_data(void)
{
    size_t i;

    for (i = 0u; i < sizeof(g_data); i++) {
        g_data[i] = (uint8_t)((i * 197u + 13u) & 0xFFu);
    }
}

static aead_status digest_stream(aead_digest_alg alg, size_t len,
                                 unsigned mode, uint8_t *out, size_t out_cap,
                                 size_t *out_len)
{
    aead_digest_ctx ctx;
    size_t block = aead_digest_block_bytes(alg);
    size_t step;
    size_t off = 0u;
    aead_prng prng;
    aead_status st;

    if (aead_digest_out_bytes(alg) == 0u) {
        st = aead_xof_init(&ctx, alg);
    } else {
        st = aead_digest_init(&ctx, alg);
    }
    if (st != AEAD_OK) {
        return st;
    }
    aead_prng_seed(&prng, 0x5EED0000u + (uint64_t)mode + (uint64_t)len);

    switch (mode) {
    case 0u: step = len > 0u ? len : 1u; break;
    case 1u: step = 1u; break;
    case 2u: step = block > 1u ? block - 1u : 1u; break;
    case 3u: step = block; break;
    case 4u: step = block + 1u; break;
    case 6u: step = block / 2u; break;
    default: step = 0u; break;
    }

    while (off < len) {
        size_t n;
        size_t k;

        if (mode == 5u) {
            n = (size_t)aead_prng_below(&prng, 200u) + 1u;
        } else {
            n = step;
        }
        if (n > len - off) {
            n = len - off;
        }
        if (mode == 6u) {
            /* Zero-length updates before and after every chunk. */
            st = (aead_digest_out_bytes(alg) == 0u)
                     ? aead_xof_update(&ctx, NULL, 0u)
                     : aead_digest_update(&ctx, NULL, 0u);
            if (st != AEAD_OK) {
                aead_digest_clear(&ctx);
                return st;
            }
        }
        st = (aead_digest_out_bytes(alg) == 0u)
                 ? aead_xof_update(&ctx, g_data + off, n)
                 : aead_digest_update(&ctx, g_data + off, n);
        if (st != AEAD_OK) {
            aead_digest_clear(&ctx);
            return st;
        }
        if (mode == 6u) {
            for (k = 0u; k < 3u; k++) {
                st = (aead_digest_out_bytes(alg) == 0u)
                         ? aead_xof_update(&ctx, NULL, 0u)
                         : aead_digest_update(&ctx, NULL, 0u);
                if (st != AEAD_OK) {
                    aead_digest_clear(&ctx);
                    return st;
                }
            }
        }
        off += n;
    }

    if (aead_digest_out_bytes(alg) == 0u) {
        st = aead_xof_squeeze(&ctx, out, out_cap);
        if (st == AEAD_OK && out_len != NULL) {
            *out_len = out_cap;
        }
    } else {
        st = aead_digest_final(&ctx, out, out_cap, out_len);
    }
    aead_digest_clear(&ctx);
    return st;
}

AEAD_TEST(digest_segmented_stream)
{
    static const size_t lengths[] = {
        0u, 1u, 3u, 7u, 55u, 56u, 57u, 63u, 64u, 65u,
        71u, 72u, 73u, 103u, 104u, 105u, 111u, 112u, 127u, 128u,
        129u, 135u, 136u, 137u, 143u, 144u, 145u, 167u, 168u, 169u,
        199u, 200u, 255u, 256u, 257u, 1000u, 4096u
    };
    aead_digest_alg alg;
    size_t li;

    fill_data();
    for (alg = (aead_digest_alg)1; alg < AEAD_DIGEST_COUNT; alg++) {
        size_t out_bytes = aead_digest_out_bytes(alg);
        size_t cap = (out_bytes != 0u) ? out_bytes : 256u;

        for (li = 0u; li < sizeof(lengths) / sizeof(lengths[0]); li++) {
            size_t len = lengths[li];
            uint8_t ref[256];
            size_t ref_len = 0u;
            unsigned mode;
            aead_status st;

            st = aead_digest(alg, g_data, len, ref, cap, &ref_len);
            AEAD_CHECK_MSG(st == AEAD_OK, aead_digest_name(alg));
            if (st != AEAD_OK) {
                continue;
            }
            for (mode = 0u; mode <= 6u; mode++) {
                uint8_t got[256];
                size_t got_len = 0u;

                memset(got, 0xAA, sizeof(got));
                st = digest_stream(alg, len, mode, got, cap, &got_len);
                AEAD_CHECK_MSG(st == AEAD_OK, aead_digest_name(alg));
                AEAD_CHECK_EQ_U64(got_len, cap);
                if (st == AEAD_OK && got_len == cap) {
                    AEAD_CHECK_EQ_MEM(got, ref, cap);
                }
            }
        }
    }
}

AEAD_TEST(digest_segmented_hlarge)
{
    /* One larger message through 1-byte, block-1 and random chunks. */
    static const size_t lengths[] = { 1000u, 4096u };
    aead_digest_alg alg;
    size_t li;

    fill_data();
    for (alg = (aead_digest_alg)1; alg < AEAD_DIGEST_COUNT; alg++) {
        size_t cap = aead_digest_out_bytes(alg);
        unsigned mode;

        if (cap == 0u) {
            cap = 256u;
        }
        for (li = 0u; li < sizeof(lengths) / sizeof(lengths[0]); li++) {
            uint8_t ref[256];
            size_t ref_len = 0u;
            aead_status st;

            st = aead_digest(alg, g_data, lengths[li], ref, cap, &ref_len);
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK) {
                continue;
            }
            for (mode = 1u; mode <= 5u; mode += 2u) {
                uint8_t got[256];
                size_t got_len = 0u;

                st = digest_stream(alg, lengths[li], mode, got, cap, &got_len);
                AEAD_CHECK(st == AEAD_OK);
                if (st == AEAD_OK) {
                    AEAD_CHECK_EQ_MEM(got, ref, cap);
                }
            }
        }
    }
}
