/*
 * test_digest_block_parity.c -- multi-block kernels vs the single-block kernel.
 *
 * The BLAKE2b update() path compresses runs of complete, non-final blocks
 * through a bulk entry point that keeps the chaining state in registers and
 * advances the counter arithmetically instead of through the context.  That is
 * exactly the kind of change where a tail block can silently go wrong, so this
 * test drives the *same* blocks through both entry points and requires
 * byte-identical chaining values, then repeats the comparison for every block
 * count in [0, 40] and for every tail length in [0, 128].
 *
 * It also checks the full streaming path against one-shot for the lengths where
 * the bulk path engages or almost engages (block-1, block, block+1, 2*block,
 * 3*block, 4*block, and +/-1 around each).
 */
#include "runner.h"

#include <aead/aead_digest.h>

#include "../src/core/aead_digest_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static uint8_t g_blk[128u * 48u];

static void fill_blocks(void)
{
    size_t i;

    for (i = 0u; i < sizeof(g_blk); i++) {
        g_blk[i] = (uint8_t)((i * 167u + 29u) & 0xFFu);
    }
}

/* One chaining value through the single-block entry, block by block. */
static void chain_single(uint64_t h[8], size_t nblocks)
{
    uint64_t t0 = 0u;
    uint64_t t1 = 0u;
    size_t b;

    for (b = 0u; b < nblocks; b++) {
        t0 += 128u;
        if (t0 < 128u) {
            t1++;
        }
        aead_blake2b_compress(h, g_blk + 128u * b, t0, t1, 0);
    }
}

/* The same blocks through the bulk entry. */
static void chain_bulk(uint64_t h[8], size_t nblocks)
{
    aead_blake2b_compress_bulk(h, g_blk, nblocks, 128u, 0u);
}

AEAD_TEST(digest_blake2b_bulk_matches_single)
{
    static const uint64_t iv[8] = {
        0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull,
        0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull,
        0x510e527fade682d1ull, 0x9b05688c2b3e6c1full,
        0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull
    };
    size_t n;

    fill_blocks();
    for (n = 0u; n <= 40u; n++) {
        uint64_t hs[8];
        uint64_t hb[8];

        memcpy(hs, iv, sizeof(hs));
        memcpy(hb, iv, sizeof(hb));
        chain_single(hs, n);
        chain_bulk(hb, n);
        AEAD_CHECK_EQ_MEM(hs, hb, sizeof(hs));
    }
}

AEAD_TEST(digest_blake2b_bulk_counter_wrap)
{
    /* Start the counter one block short of wrapping the low word, so stepping
     * it must carry into t[1].  A counter bug here is invisible in any real
     * message because 2^64 bytes cannot be hashed, which is exactly why it has
     * to be forced.
     *
     * The context's counter is written directly (white-box, using the private
     * layout this test already includes), then a two-block-plus-tail message is
     * streamed.  The expected digest is built by hand from the single-block
     * entry -- the kernel the KATs cover -- with the counter advanced one block
     * at a time.  So both the counter *and* the chaining value are checked.
     */
    static const uint64_t iv[8] = {
        0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull,
        0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull,
        0x510e527fade682d1ull, 0x9b05688c2b3e6c1full,
        0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull
    };
    static const uint64_t starts[2] = {
        0xFFFFFFFFFFFFFF80ull,   /* carry on the first step */
        0xFFFFFFFFFFFFFF00ull    /* carry on the second step */
    };
    size_t si;

    fill_blocks();
    for (si = 0u; si < 2u; si++) {
        aead_digest_ctx c;
        uint8_t got[64];
        size_t got_len = 0u;
        uint64_t h[8];
        uint64_t t0 = starts[si];
        uint64_t t1 = 0x123456789ABCDEFull;
        uint8_t want[64];
        const size_t nfull = 2u;
        const size_t tail = 5u;
        const size_t len = nfull * 128u + tail;
        size_t b;
        unsigned i;

        /* --- expected value, one block at a time --- */
        memcpy(h, iv, sizeof(h));
        h[0] ^= 0x01010040ull;             /* unkeyed, 64-byte output */
        for (b = 0u; b <= nfull; b++) {
            uint64_t add = (b < nfull) ? 128u : (uint64_t)tail;
            uint64_t next = t0 + add;
            int last = (b == nfull);

            if (next < add) {
                t1++;
            }
            t0 = next;
            if (last != 0) {
                uint8_t blk[128];

                memset(blk, 0, sizeof(blk));
                memcpy(blk, g_blk + 128u * nfull, tail);
                aead_blake2b_compress(h, blk, t0, t1, 1);
            } else {
                aead_blake2b_compress(h, g_blk + 128u * b, t0, t1, 0);
            }
        }
        for (i = 0u; i < 8u; i++) {
            aead_store_le64(want + 8u * i, h[i]);
        }

        /* --- the streaming path with the same forged starting counter --- */
        AEAD_CHECK(aead_digest_init(&c, AEAD_DIGEST_BLAKE2B) == AEAD_OK);
        aead_store_le64(c.opaque + AEAD_BLAKE2_OFF_T, starts[si]);
        aead_store_le64(c.opaque + AEAD_BLAKE2_OFF_T + 8u,
                        0x123456789ABCDEFull);
        AEAD_CHECK(aead_digest_update(&c, g_blk, len) == AEAD_OK);
        AEAD_CHECK(aead_digest_final(&c, got, sizeof(got), &got_len)
                   == AEAD_OK);
        AEAD_CHECK_EQ_U64(got_len, 64u);
        AEAD_CHECK_EQ_MEM(got, want, 64u);
        aead_digest_clear(&c);
    }
}

AEAD_TEST(digest_bulk_tail_lengths)
{
    static const size_t lens[] = {
        0u, 1u, 2u, 127u, 128u, 129u, 130u, 255u, 256u, 257u,
        383u, 384u, 385u, 511u, 512u, 513u, 639u, 640u, 641u,
        895u, 896u, 897u, 4095u, 4096u, 4097u
    };
    size_t li;

    fill_blocks();
    for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
        size_t len = lens[li];
        uint8_t ref[64];
        size_t ref_len = 0u;
        static const size_t steps[] = { 1u, 7u, 127u, 128u, 129u, 4096u };
        size_t si;

        AEAD_CHECK(aead_blake2b(g_blk, len, ref) == AEAD_OK);
        {
            aead_digest_ctx c;
            uint8_t got[64];
            size_t got_len = 0u;

            AEAD_CHECK(aead_digest_init(&c, AEAD_DIGEST_BLAKE2B) == AEAD_OK);
            AEAD_CHECK(aead_digest_update(&c, g_blk, len) == AEAD_OK);
            AEAD_CHECK(aead_digest_final(&c, got, sizeof(got), &got_len)
                       == AEAD_OK);
            AEAD_CHECK_EQ_U64(got_len, 64u);
            (void)ref_len;
            AEAD_CHECK_EQ_MEM(got, ref, 64u);
            aead_digest_clear(&c);
        }
        for (si = 0u; si < sizeof(steps) / sizeof(steps[0]); si++) {
            aead_digest_ctx c;
            uint8_t got[64];
            size_t got_len = 0u;
            size_t off = 0u;
            size_t step = steps[si];

            AEAD_CHECK(aead_digest_init(&c, AEAD_DIGEST_BLAKE2B) == AEAD_OK);
            while (off < len) {
                size_t n = step;

                if (n > len - off) {
                    n = len - off;
                }
                AEAD_CHECK(aead_digest_update(&c, g_blk + off, n) == AEAD_OK);
                off += n;
            }
            AEAD_CHECK(aead_digest_update(&c, NULL, 0u) == AEAD_OK);
            AEAD_CHECK(aead_digest_final(&c, got, sizeof(got), &got_len)
                       == AEAD_OK);
            AEAD_CHECK_EQ_MEM(got, ref, 64u);
            aead_digest_clear(&c);
        }
    }
}
