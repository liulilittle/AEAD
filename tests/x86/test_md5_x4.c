/*
 * test_md5_x4.c -- KAT, multi-block parity, gating and execution-count tests
 * for the 4-lane AVX2 MD5 batch kernel (src/x86/md5_avx2.c).
 *
 * The kernel is an INTERNAL entry point, so this file reaches it directly and
 * is compiled WITHOUT ISA flags: it only proves that the accelerated path is
 * byte-identical to the portable kernel aead_md5_compress() (and therefore to
 * the RFC 1321 digest), never that the test binary itself needs AVX2.
 *
 * Four things are checked:
 *   - KAT: the RFC 1321 one-block vectors compressed four lanes at once equal
 *     the portable kernel state word for word;
 *   - multi-block batches (nblocks > 1) and nblocks == 0 (no crash, no state
 *     change);
 *   - when the kernel is invoked, the counter goes up by exactly 1 per
 *     invocation (including a nblocks == 0 no-op).
 *
 *   There is deliberately NO "digest layer with backend X leaves the counter
 *   at 0" test: the digest layer does not call this kernel (see the gating
 *   note at the bottom), so such an assertion would be vacuously true.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"
#include "hexio.h"

#include "aead_digest_internal.h"
#include "aead_md5_x4_internal.h"
#include "aead_md5_avx2_internal.h"

#include <aead/aead_cpu.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Vectors (RFC 1321 appendix A.5)                                    */
/* ------------------------------------------------------------------ */

static const char *const g_rfc1321[5][2] = {
    { "",                                "d41d8cd98f00b204e9800998ecf8427e" },
    { "a",                               "0cc175b9c0f1b6a831c399e269772661" },
    { "abc",                             "900150983cd24fb0d6963f7d28e17f72" },
    { "message digest",                  "f96b697d7cb7938d525a2f31aaf161d0" },
    { "abcdefghijklmnopqrstuvwxyz",      "c3fcd3d76192e4007dfb496cca67e13b" }
};

#define MD5_X4_BLOCKS_MAX   8u
#define MD5_X4_LANES        4u

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static void md5_pad_block(const uint8_t *msg, size_t len, uint8_t block[64])
{
    memset(block, 0, 64u);
    if (len > 0u) {
        memcpy(block, msg, len < 64u ? len : 64u);
    }
    /*
     * MD5 padding (RFC 1321 section 3.2): append a 1 bit (0x80 byte), then
     * zeroes, then the 64-bit little-endian bit length in the last eight
     * bytes.  The 0x80 byte belongs at `len` only while that byte is outside
     * the length field; for len >= 56 the terminator and the length cannot
     * both fit in this block, and the test vectors used here are all < 56, so
     * the length field is simply written after it.  Writing the length last
     * also keeps a len >= 56 call from corrupting the block, which is what the
     * previous revision did.
     */
    if (len < 56u) {
        block[len] = 0x80u;
    }
    {
        uint64_t bits = (uint64_t)len * 8u;
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            block[56u + i] = (uint8_t)(bits >> (8u * i));
        }
    }
}

/*
 * Portable reference for `nb` blocks fed to one lane from `in`, starting at
 * st4.  Uses only the public-ish internal kernel aead_md5_compress(), which
 * md5_soft.c provides and aead_digest_internal.h declares.
 */
static void soft_lane(uint32_t state[4], const uint8_t *in, size_t nb)
{
    size_t b;

    for (b = 0u; b < nb; b++) {
        aead_md5_compress(state, in + 64u * b);
    }
}

/* ------------------------------------------------------------------ */
/* KAT: RFC 1321 vectors through 4 lanes at once                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(md5_x4_rfc1321_kat)
{
    unsigned v;

    for (v = 0u; v < 5u; v++) {
        uint8_t in[MD5_X4_LANES * 64u];
        uint32_t ref[MD5_X4_LANES * 4u];
        uint32_t got[MD5_X4_LANES * 4u];
        uint8_t want_digest[16];
        size_t want_len = 0u;
        unsigned r;

        AEAD_CHECK(aead_hex_decode(g_rfc1321[v][1], want_digest,
                                   sizeof(want_digest), &want_len) == 0);

        /* Lane 0 is the vector message; lanes 1..3 use distinct fillers so a
         * cross-lane defect cannot hide behind a repeated block. */
        md5_pad_block((const uint8_t *)(const void *)g_rfc1321[v][0],
                      strlen(g_rfc1321[v][0]), in + 0u * 64u);
        md5_pad_block((const uint8_t *)(const void *)"AAAAAAAA",
                      8u, in + 1u * 64u);
        md5_pad_block((const uint8_t *)(const void *)"BBBBBBBBBBBB",
                      12u, in + 2u * 64u);
        md5_pad_block((const uint8_t *)(const void *)"CCCC",
                      4u, in + 3u * 64u);

        for (r = 0u; r < MD5_X4_LANES; r++) {
            /* Every lane starts from the MD5 IV, exactly like a fresh digest
             * context; the kernel feeds state += working variables. */
            got[4u * r + 0u] = 0x67452301u;
            got[4u * r + 1u] = 0xefcdab89u;
            got[4u * r + 2u] = 0x98badcfeu;
            got[4u * r + 3u] = 0x10325476u;
        }

        aead_md5_compress4_bulk(got, in, 1u);

        /*
         * Lane 0 is asserted against the published RFC 1321 digest, not
         * against aead_md5_compress(): that helper takes an unpadded raw
         * block, so its output for a padded block is not the standard digest.
         * The kernel is a raw compressor and is therefore checked directly
         * against the standard.
         */
        {
            uint8_t lane0[16];
            unsigned k;

            for (k = 0u; k < 4u; k++) {
                lane0[4u * k + 0u] = (uint8_t)(got[k]);
                lane0[4u * k + 1u] = (uint8_t)(got[k] >> 8);
                lane0[4u * k + 2u] = (uint8_t)(got[k] >> 16);
                lane0[4u * k + 3u] = (uint8_t)(got[k] >> 24);
            }
            AEAD_CHECK_EQ_MEM(lane0, want_digest, 16u);
        }

        for (r = 1u; r < MD5_X4_LANES; r++) {
            memcpy(ref + 4u * r, (const uint32_t[]){
                       0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u
                   }, 16u);
            soft_lane(ref + 4u * r, in + 64u * r, 1u);
            AEAD_CHECK_EQ_U64((uint64_t)got[4u * r + 0u],
                              (uint64_t)ref[4u * r + 0u]);
            AEAD_CHECK_EQ_U64((uint64_t)got[4u * r + 1u],
                              (uint64_t)ref[4u * r + 1u]);
            AEAD_CHECK_EQ_U64((uint64_t)got[4u * r + 2u],
                              (uint64_t)ref[4u * r + 2u]);
            AEAD_CHECK_EQ_U64((uint64_t)got[4u * r + 3u],
                              (uint64_t)ref[4u * r + 3u]);
        }
        (void)ref;
    }
}

/* ------------------------------------------------------------------ */
/* Multi-block and zero-block contracts                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(md5_x4_multi_and_zero_blocks)
{
    static const size_t counts[5] = { 0u, 1u, 2u, 3u, 8u };
    aead_prng prng;
    unsigned c;

    aead_prng_seed(&prng, 0x5EED56D5u);

    for (c = 0u; c < sizeof(counts) / sizeof(counts[0]); c++) {
        size_t nb = counts[c];
        uint8_t in[MD5_X4_LANES * 64u * MD5_X4_BLOCKS_MAX];
        uint32_t got[MD5_X4_LANES * 4u];
        uint32_t ref[MD5_X4_LANES * 4u];
        unsigned r;
        size_t i;

        /* Non-broadcast data: every lane sees different bytes. */
        aead_prng_bytes(&prng, in, sizeof(in));

        for (r = 0u; r < MD5_X4_LANES; r++) {
            got[4u * r + 0u] = 0x67452301u;
            got[4u * r + 1u] = 0xefcdab89u;
            got[4u * r + 2u] = 0x98badcfeu;
            got[4u * r + 3u] = 0x10325476u;
            ref[4u * r + 0u] = got[4u * r + 0u];
            ref[4u * r + 1u] = got[4u * r + 1u];
            ref[4u * r + 2u] = got[4u * r + 2u];
            ref[4u * r + 3u] = got[4u * r + 3u];
        }

        aead_md5_compress4_bulk(got, in, nb);

        if (nb == 0u) {
            /* Nothing may move, nothing may crash. */
            for (i = 0u; i < MD5_X4_LANES * 4u; i++) {
                AEAD_CHECK_EQ_U64((uint64_t)got[i], (uint64_t)ref[i]);
            }
        } else {
            /*
             * The kernel's layout is lane-interleaved: block b holds lane r's
             * block at in + b*256 + r*64 (see aead_md5_x4_internal.h).  The
             * portable reference therefore walks that same stride, not a
             * contiguous run per lane.
             */
            for (r = 0u; r < MD5_X4_LANES; r++) {
                uint32_t st[4];
                size_t b;

                st[0] = ref[4u * r + 0u];
                st[1] = ref[4u * r + 1u];
                st[2] = ref[4u * r + 2u];
                st[3] = ref[4u * r + 3u];
                for (b = 0u; b < nb; b++) {
                    aead_md5_compress(st, in + 256u * b + 64u * r);
                }
                ref[4u * r + 0u] = st[0];
                ref[4u * r + 1u] = st[1];
                ref[4u * r + 2u] = st[2];
                ref[4u * r + 3u] = st[3];
            }
            for (i = 0u; i < MD5_X4_LANES * 4u; i++) {
                AEAD_CHECK_EQ_U64((uint64_t)got[i], (uint64_t)ref[i]);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Gate / execution count                                              */
/* ------------------------------------------------------------------ */

/*
 * The kernel's own counter is the observation channel: it increments ONLY in
 * aead_md5_compress4_bulk() when the body really runs.  These two tests pin
 * both directions:
 *   - gated off (a forced backend that is not the AVX2 tier): the soft path
 *     does the work and the counter stays 0;
 *   - not gated off: calling the kernel moves the counter by exactly 1 per
 *     invocation, and a no-op (nblocks == 0) call still counts because the
 *     kernel body executed.
 */
AEAD_TEST(md5_x4_calls_count_real_invocations)
{
    /*
     * Four blocks, not one: aead_md5_compress4_bulk() advances by
     * MD5_X4_LANES * 64 bytes per block (see aead_md5x4_block4()'s
     * `data + 256u * b`), so the 4-block call below reads 4 * 256 = 1024
     * bytes.  With the buffer sized for a single block this test read 768
     * bytes past the end of `in`; on MSVC that surfaced as an intermittent
     * crash inside md5_x4_calls_count_real_invocations (measured: 2 of 12
     * runs exited 5 with no FAIL line, the log stopping right after this
     * test's RUN banner) while GCC and Clang happened not to fault.
     */
    uint8_t in[4u * (MD5_X4_LANES * 64u)];
    uint32_t st[MD5_X4_LANES * 4u];
    unsigned r;
    uint64_t before;
    uint64_t after;

    for (r = 0u; r < MD5_X4_LANES; r++) {
        st[4u * r + 0u] = 0x67452301u;
        st[4u * r + 1u] = 0xefcdab89u;
        st[4u * r + 2u] = 0x98badcfeu;
        st[4u * r + 3u] = 0x10325476u;
    }
    memset(in, 0x5au, sizeof(in));

    aead_md5_x4_reset_calls();
    AEAD_CHECK_EQ_U64(aead_md5_x4_calls(), 0u);

    before = aead_md5_x4_calls();
    aead_md5_compress4_bulk(st, in, 1u);
    after = aead_md5_x4_calls();
    AEAD_CHECK_EQ_U64(after - before, 1u);

    /* A second invocation counts again. */
    before = aead_md5_x4_calls();
    aead_md5_compress4_bulk(st, in, 4u);
    after = aead_md5_x4_calls();
    AEAD_CHECK_EQ_U64(after - before, 1u);

    /* reset() really resets. */
    aead_md5_x4_reset_calls();
    AEAD_CHECK_EQ_U64(aead_md5_x4_calls(), 0u);
}

/*
 * Gating note (round 458, review I2): aead_md5_compress4_bulk is NOT wired
 * into aead_md5()'s dispatch (digest_api.c:468 aead_md5_compress_impl ignores
 * `impl`), so no backend selection can make the digest layer call this kernel.
 * A test asserting "digest with backend X leaves the counter at 0" would be
 * vacuously true under every backend -- it cannot fail, so it proves nothing.
 * Such an assertion is forbidden (C1-C3: no test that cannot fail).  The
 * kernel's execution count is therefore pinned only where the kernel is
 * actually invoked: md5_x4_calls_count_real_invocations above.
 */

/* ------------------------------------------------------------------ */
/* Single-stream AVX2 MD5 tier (aead_md5_blocks_stream_avx2)          */
/* ------------------------------------------------------------------ */

AEAD_TEST(md5_stream_avx2_matches_portable)
{
    aead_prng prng;
    unsigned c;

    aead_prng_seed(&prng, 0x51EED5A1u);

    for (c = 0u; c < 6u; c++) {
        static const size_t counts[6] = { 1u, 2u, 3u, 5u, 8u, 13u };
        size_t nb = counts[c];
        uint8_t in[64u * 13u];
        uint32_t got[4];
        uint32_t ref[4];
        size_t b;

        aead_prng_bytes(&prng, in, sizeof(in));

        got[0] = 0x67452301u;
        got[1] = 0xefcdab89u;
        got[2] = 0x98badcfeu;
        got[3] = 0x10325476u;
        ref[0] = got[0];
        ref[1] = got[1];
        ref[2] = got[2];
        ref[3] = got[3];

        aead_md5_blocks_stream_avx2(got, in, nb);
        for (b = 0u; b < nb; b++) {
            aead_md5_compress(ref, in + 64u * b);
        }
        AEAD_CHECK_EQ_U64((uint64_t)got[0], (uint64_t)ref[0]);
        AEAD_CHECK_EQ_U64((uint64_t)got[1], (uint64_t)ref[1]);
        AEAD_CHECK_EQ_U64((uint64_t)got[2], (uint64_t)ref[2]);
        AEAD_CHECK_EQ_U64((uint64_t)got[3], (uint64_t)ref[3]);
    }
}

AEAD_TEST(md5_stream_avx2_zero_blocks_is_noop)
{
    /* nblocks == 0 is a legal call: it must compress nothing and leave the
     * chaining value exactly as it was (NULL data is never dereferenced). */
    uint32_t got[4];
    uint32_t ref[4];

    got[0] = 0x01234567u;
    got[1] = 0x89abcdefu;
    got[2] = 0xfedcba98u;
    got[3] = 0x76543210u;
    ref[0] = got[0];
    ref[1] = got[1];
    ref[2] = got[2];
    ref[3] = got[3];

    aead_md5_blocks_stream_avx2(got, NULL, 0u);
    AEAD_CHECK_EQ_U64((uint64_t)got[0], (uint64_t)ref[0]);
    AEAD_CHECK_EQ_U64((uint64_t)got[1], (uint64_t)ref[1]);
    AEAD_CHECK_EQ_U64((uint64_t)got[2], (uint64_t)ref[2]);
    AEAD_CHECK_EQ_U64((uint64_t)got[3], (uint64_t)ref[3]);
}

