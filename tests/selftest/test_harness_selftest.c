/*
 * Self-tests for the harness. These validate the helpers that every other
 * test depends on, so a harness regression is caught early.
 */
#include "backend_log.h"
#include "hexio.h"
#include "runner.h"

#include <stdio.h>
#include <string.h>

AEAD_TEST(harness_hex_encode_edges)
{
    char buf[8];

    AEAD_CHECK_EQ_U64(aead_hex_encode("", 0, buf, sizeof(buf)), 0);
    /* Capacity too small: len*2+1 == 5 > 4. */
    AEAD_CHECK_EQ_U64(aead_hex_encode("ab", 2, buf, 4), 0);
    AEAD_CHECK_EQ_U64(aead_hex_encode("ab", 2, buf, 5), 4);
    AEAD_CHECK(strcmp(buf, "6162") == 0);
    /* Uppercase input decodes as well. */
    {
        unsigned char out[2];
        size_t n = 0;
        AEAD_CHECK_EQ_U64(aead_hex_decode("DEAD", out, sizeof(out), &n), 0);
        AEAD_CHECK_EQ_U64(n, 2);
        AEAD_CHECK_EQ_U64(out[0], 0xde);
        AEAD_CHECK_EQ_U64(out[1], 0xad);
    }
}

AEAD_TEST(harness_hex_trunc_bounded)
{
    unsigned char data[100];
    const char *s;
    size_t i;

    for (i = 0; i < sizeof(data); i++) {
        data[i] = (unsigned char)i;
    }
    s = aead_hex_trunc_n(data, sizeof(data), 4);
    AEAD_CHECK(strcmp(s, "00010203...") == 0);
    s = aead_hex_trunc_n(data, 4, 64);
    AEAD_CHECK(strcmp(s, "00010203") == 0);
    s = aead_hex_trunc_n(data, 0, 64);
    AEAD_CHECK(strcmp(s, "(empty)") == 0);
    /* Four rotating buffers must not alias. */
    {
        const char *a = aead_hex_trunc_n(data, 1, 64);
        const char *b = aead_hex_trunc_n(data + 1, 1, 64);
        AEAD_CHECK(a != b);
        AEAD_CHECK(strcmp(a, "00") == 0);
        AEAD_CHECK(strcmp(b, "01") == 0);
    }
}

AEAD_TEST(harness_prng_stream_shape)
{
    aead_prng p;
    uint64_t v[4];
    int i;
    int nonzero = 0;

    aead_prng_seed(&p, 1);
    for (i = 0; i < 4; i++) {
        v[i] = aead_prng_next(&p);
        if (v[i] != 0u) {
            nonzero++;
        }
    }
    AEAD_CHECK_EQ_U64(nonzero, 4);
    /* A zero seed must not produce an all-zero state. */
    aead_prng_seed(&p, 0);
    AEAD_CHECK((p.s[0] | p.s[1] | p.s[2] | p.s[3]) != 0u);
}

AEAD_TEST(harness_prng_bytes_spans_words)
{
    aead_prng p;
    unsigned char buf[17];
    size_t i;
    int nonzero = 0;

    aead_prng_seed(&p, 42);
    memset(buf, 0, sizeof(buf));
    aead_prng_bytes(&p, buf, sizeof(buf));
    for (i = 0; i < sizeof(buf); i++) {
        if (buf[i] != 0) {
            nonzero++;
        }
    }
    AEAD_CHECK(nonzero > 8);
}

AEAD_TEST(harness_registration_metadata)
{
    const char *name = aead_test_name();

    AEAD_CHECK(name != NULL);
    AEAD_CHECK(strcmp(name, "harness_registration_metadata") == 0);
    AEAD_CHECK_EQ_U64(aead_test_failures(), 0);
}

AEAD_TEST(harness_backend_log_rotation)
{
    unsigned i;

    aead_backend_reset();
    AEAD_CHECK(aead_backend_last() == NULL);
    for (i = 0; i < AEAD_BACKEND_SLOTS + 3u; i++) {
        aead_backend_report("soft");
    }
    AEAD_CHECK_EQ_U64(aead_backend_calls(), AEAD_BACKEND_SLOTS + 3u);
    /* Only one distinct name, the slot table must not overflow. */
    AEAD_CHECK_EQ_U64(aead_backend_distinct_count(), 1);
    AEAD_CHECK(aead_backend_distinct(AEAD_BACKEND_SLOTS) == NULL);
    aead_backend_reset();
    AEAD_CHECK_EQ_U64(aead_backend_calls(), 0);
}

AEAD_TEST(harness_cycles_monotonic)
{
    uint64_t a, b, c;

    if (!aead_cycles_available()) {
        printf("  cycle counter unavailable on this target, skipped\n");
        return;
    }
    a = aead_cycles_now();
    b = aead_cycles_now();
    c = aead_cycles_now();
    AEAD_CHECK(b >= a);
    AEAD_CHECK(c >= b);
}
