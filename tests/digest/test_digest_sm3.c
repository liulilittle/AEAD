/*
 * test_digest_sm3.c -- SM3 (GB/T 32905-2016, GM/T 0004-2012).
 *
 * Vector sources:
 *
 *   "abc"         GB/T 32905-2016 Appendix A.1 example 1 (hash value
 *                 66c7f0f4 62eeedd9 d1f2d46b dc10e4e2 4167c487 5cf2f7a2
 *                 297da02b 8f4ba8e0), reproduced in draft-sca-cfrg-sm3 A.1.
 *   "abcd" x 16   GB/T 32905-2016 Appendix A.2 example 2 (512-bit plaintext,
 *                 hash debe9ff9 2275b8a1 38604889 c18e5a4d 6fdb70e5 387e5765
 *                 293dcba3 9c0c5732), reproduced in draft-sca-cfrg-sm3 A.2.
 *   "" and the    Not in the standard.  Derived independently with three
 *   other cases   implementations that agree byte for byte:
 *                   $ printf '' | openssl dgst -sm3
 *                   SM3(stdin)= 1ab21d8355cfa17f8e61194831e81a8f22bec8c728
 *                   fefb747ed035eb5082aa2b
 *                   $ python3 -c 'import hashlib;print(hashlib.new("sm3",b"").hexdigest())'
 *                 and a from-scratch implementation written directly from the
 *                 GB/T 32905 pseudocode (see the task report).
 *   "a" x 1e6     Not a standard vector; cross-checked the same way.  It is
 *                 included because it forces 15625 blocks through the bulk
 *                 path, which the short vectors never exercise.
 *
 * The empty-string digest is the one value people most often copy wrong, so it
 * is recorded above together with the command that produced it.
 *
 * The structural tests (padding boundaries, chunked feeding) deliberately use
 * lengths around 55/56/64/65 bytes, where the 0x80 terminator, the zero run
 * and the 64-bit big-endian length field interact.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_digest.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void kat_hex(const char *msg, const char *want_hex)
{
    uint8_t want[32];
    uint8_t got[32];
    size_t want_len = 0u;
    size_t got_len = 0u;
    size_t n = (msg != NULL) ? strlen(msg) : 0u;
    aead_status st;

    if (aead_hex_decode(want_hex, want, sizeof(want), &want_len) != 0) {
        AEAD_CHECK_MSG(0, "bad expected hex in test table");
        return;
    }
    st = aead_digest(AEAD_DIGEST_SM3, (const uint8_t *)(const void *)msg, n,
                     got, sizeof(got), &got_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "aead_digest(SM3)");
    AEAD_CHECK_EQ_U64(got_len, 32u);
    AEAD_CHECK_EQ_U64(want_len, 32u);
    if (got_len == 32u) {
        AEAD_CHECK_EQ_MEM(got, want, 32u);
    }

    /* The one-shot wrapper must agree byte for byte. */
    memset(got, 0xAA, sizeof(got));
    st = aead_sm3((const uint8_t *)(const void *)msg, n, got);
    AEAD_CHECK_MSG(st == AEAD_OK, "aead_sm3()");
    AEAD_CHECK_EQ_MEM(got, want, 32u);
}

AEAD_TEST(digest_sm3_kat_gbt32905)
{
    kat_hex("", "1ab21d8355cfa17f8e61194831e81a8f22bec8c728fefb747ed035eb5082aa2b");
    kat_hex("abc",
            "66c7f0f462eeedd9d1f2d46bdc10e4e24167c4875cf2f7a2297da02b8f4ba8e0");
    kat_hex("abcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcd",
            "debe9ff92275b8a138604889c18e5a4d6fdb70e5387e5765293dcba39c0c5732");
}

AEAD_TEST(digest_sm3_kat_block_boundaries)
{
    /* Exactly one block of 'a' (padding then needs a second block). */
    kat_hex("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
            "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
            "616ec433c359e7c2b19f360e2b8f2a1b6e9ed76b8dc1a7d207b31a5341c611e9");

    /* 55 bytes: the 0x80 byte still fits, the length lands in this block. */
    kat_hex("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
            "aaaaaaaaaaaaaaaaaaaaaaa",
            "288337eef51eec62e7544d7270424c8dbe656254c99852870a73b2453a6a7fb1");
}

AEAD_TEST(digest_sm3_kat_million_a)
{
    static uint8_t msg[1000000];
    uint8_t want[32];
    uint8_t got[32];
    size_t want_len = 0u;
    size_t got_len = 0u;
    aead_digest_ctx ctx;

    memset(msg, 'a', sizeof(msg));
    AEAD_CHECK(aead_hex_decode(
        "c8aaf89429554029e231941a2acc0ad61ff2a5acd8fadd25847a3a732b3b02c3",
        want, sizeof(want), &want_len) == 0);

    AEAD_CHECK(aead_sm3(msg, sizeof(msg), got) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(got, want, 32u);

    /* Same message through the streaming API in 4096-byte chunks. */
    AEAD_CHECK(aead_digest_init(&ctx, AEAD_DIGEST_SM3) == AEAD_OK);
    {
        size_t off = 0u;

        while (off < sizeof(msg)) {
            size_t n = sizeof(msg) - off;

            if (n > 4096u) {
                n = 4096u;
            }
            AEAD_CHECK(aead_digest_update(&ctx, msg + off, n) == AEAD_OK);
            off += n;
        }
    }
    AEAD_CHECK(aead_digest_final(&ctx, got, sizeof(got), &got_len) == AEAD_OK);
    AEAD_CHECK_EQ_U64(got_len, 32u);
    AEAD_CHECK_EQ_MEM(got, want, 32u);
    aead_digest_clear(&ctx);
}

static uint8_t g_data[4096];

static void fill_data(void)
{
    size_t i;

    for (i = 0u; i < sizeof(g_data); i++) {
        g_data[i] = (uint8_t)((i * 197u + 13u) & 0xFFu);
    }
}

/* Feed `len` bytes in fixed-size chunks and return the digest. */
static void sm3_stream(const uint8_t *msg, size_t len, size_t step,
                       uint8_t out[32])
{
    aead_digest_ctx ctx;
    size_t off = 0u;
    size_t out_len = 0u;

    AEAD_CHECK(aead_digest_init(&ctx, AEAD_DIGEST_SM3) == AEAD_OK);
    while (off < len) {
        size_t n = (step > len - off) ? len - off : step;

        AEAD_CHECK(aead_digest_update(&ctx, msg + off, n) == AEAD_OK);
        off += n;
    }
    AEAD_CHECK(aead_digest_final(&ctx, out, 32u, &out_len) == AEAD_OK);
    AEAD_CHECK_EQ_U64(out_len, 32u);
    aead_digest_clear(&ctx);
}

AEAD_TEST(digest_sm3_segmentation)
{
    static const size_t lengths[] = {
        0u, 1u, 3u, 7u, 54u, 55u, 56u, 57u, 63u, 64u, 65u,
        119u, 120u, 121u, 127u, 128u, 129u, 191u, 192u, 193u,
        255u, 256u, 257u, 1000u, 4096u
    };
    static const size_t steps[] = { 1u, 7u, 63u, 64u, 65u };
    size_t li;
    size_t si;

    fill_data();
    for (li = 0u; li < sizeof(lengths) / sizeof(lengths[0]); li++) {
        size_t len = lengths[li];
        uint8_t ref[32];
        uint8_t got[32];

        AEAD_CHECK(aead_sm3(g_data, len, ref) == AEAD_OK);
        for (si = 0u; si < sizeof(steps) / sizeof(steps[0]); si++) {
            memset(got, 0xAA, sizeof(got));
            sm3_stream(g_data, len, steps[si], got);
            AEAD_CHECK_EQ_MEM(got, ref, 32u);
        }
    }
}

AEAD_TEST(digest_sm3_padding_boundary_sweep)
{
    /* Every length in [0, 300] must be reproducible by 1-byte chunking.  This
     * walks both padding cases (length fits after 0x80, and it does not) for
     * every possible tail offset, not just the round numbers. */
    uint8_t ref[32];
    uint8_t got[32];
    size_t len;

    fill_data();
    for (len = 0u; len <= 300u; len++) {
        AEAD_CHECK(aead_sm3(g_data, len, ref) == AEAD_OK);
        sm3_stream(g_data, len, 1u, got);
        AEAD_CHECK_EQ_MEM(got, ref, 32u);
    }
}

AEAD_TEST(digest_sm3_metadata)
{
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SM3), 32u);
    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_SM3), 64u);
    AEAD_CHECK(strcmp(aead_digest_name(AEAD_DIGEST_SM3), "SM3") == 0);
    AEAD_CHECK_EQ_U64((uint64_t)aead_digest_is_legacy(AEAD_DIGEST_SM3), 0u);
    /* SM3 is not an XOF: it has a fixed 32-byte output. */
    AEAD_CHECK(aead_digest_out_bytes(AEAD_DIGEST_SM3) != 0u);
    AEAD_CHECK(AEAD_DIGEST_SM3 < AEAD_DIGEST_COUNT);
}

AEAD_TEST(digest_sm3_context_contract)
{
    aead_digest_ctx ctx;
    uint8_t out[32];
    uint8_t small[31];
    size_t n = 0u;

    /* A 31-byte buffer must be rejected, a 32-byte one accepted. */
    AEAD_CHECK(aead_digest_init(&ctx, AEAD_DIGEST_SM3) == AEAD_OK);
    AEAD_CHECK(aead_digest_update(&ctx, (const uint8_t *)"abc", 3u) == AEAD_OK);
    AEAD_CHECK(aead_digest_final(&ctx, small, sizeof(small), &n)
               == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_digest_final(&ctx, out, sizeof(out), &n) == AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 32u);
    /* final() is one-shot. */
    AEAD_CHECK(aead_digest_final(&ctx, out, sizeof(out), &n) == AEAD_ERR_STATE);
    aead_digest_clear(&ctx);

    /* An SM3 context may be copied and continued at the new address. */
    {
        aead_digest_ctx a;
        aead_digest_ctx b;
        uint8_t oa[32];
        uint8_t ob[32];
        uint8_t whole[32];

        AEAD_CHECK(aead_digest_init(&a, AEAD_DIGEST_SM3) == AEAD_OK);
        AEAD_CHECK(aead_digest_update(&a, (const uint8_t *)"abcde", 5u)
                   == AEAD_OK);
        memcpy(&b, &a, sizeof(b));
        AEAD_CHECK(aead_digest_update(&a, (const uint8_t *)"fgh", 3u)
                   == AEAD_OK);
        AEAD_CHECK(aead_digest_update(&b, (const uint8_t *)"fgh", 3u)
                   == AEAD_OK);
        AEAD_CHECK(aead_digest_final(&a, oa, sizeof(oa), &n) == AEAD_OK);
        AEAD_CHECK(aead_digest_final(&b, ob, sizeof(ob), &n) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(oa, ob, 32u);
        AEAD_CHECK(aead_sm3((const uint8_t *)"abcdefgh", 8u, whole)
                   == AEAD_OK);
        AEAD_CHECK_EQ_MEM(oa, whole, 32u);
        aead_digest_clear(&a);
        aead_digest_clear(&b);
    }

    /* SM3 rejects the XOF entry points. */
    AEAD_CHECK(aead_xof_init(&ctx, AEAD_DIGEST_SM3) == AEAD_ERR_INVALID_ARG);
}
