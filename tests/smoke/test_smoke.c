/*
 * Smoke test.
 *
 * Purpose: prove that the static library links, that the harness works, and
 * that the binary is runnable under every CPU model in scripts/qemu-matrix.sh.
 * It must never require any instruction set beyond the x86-64/ARMv8 baseline.
 */
#include "backend_log.h"
#include "hexio.h"
#include "runner.h"

#include <stdio.h>
#include <string.h>

/* aead_version_string() is declared in <aead/aead_version.h>; the contract says
 * it returns AEAD_VERSION_STRING with static storage. */
#include <aead/aead_version.h>

AEAD_TEST(smoke_version_string)
{
    const char *v = aead_version_string();

    AEAD_CHECK(v != NULL);
    if (v == NULL) {
        return;
    }
    /* The header is the single source of truth: do not restate the literal
     * here, or the test will pin whatever the implementation happens to say. */
    AEAD_CHECK_MSG(strcmp(v, AEAD_VERSION_STRING) == 0, v);
    /* Sanity: the string must agree with the numeric version. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_version_number(),
                      (uint64_t)AEAD_VERSION_NUMBER);
    AEAD_CHECK_EQ_U64((uint64_t)aead_abi_version(),
                      (uint64_t)AEAD_ABI_VERSION);
    printf("  version: %s (0x%06x, abi %u)\n", v,
           (unsigned)aead_version_number(), (unsigned)aead_abi_version());
}

AEAD_TEST(smoke_hex_roundtrip)
{
    static const unsigned char bytes[] = {0x00, 0x0f, 0xa5, 0xff, 0x10};
    static const char *expect = "000fa5ff10";
    char buf[32];
    unsigned char back[8];
    size_t out_len = 0;
    size_t n;

    n = aead_hex_encode(bytes, sizeof(bytes), buf, sizeof(buf));
    AEAD_CHECK_EQ_U64(n, strlen(expect));
    AEAD_CHECK(strcmp(buf, expect) == 0);

    AEAD_CHECK_EQ_U64(aead_hex_decode(expect, back, sizeof(back), &out_len), 0);
    AEAD_CHECK_EQ_U64(out_len, sizeof(bytes));
    AEAD_CHECK_EQ_MEM(back, bytes, sizeof(bytes));

    AEAD_CHECK_EQ_U64(aead_hex_decode("abc", back, sizeof(back), &out_len), -1);
    AEAD_CHECK_EQ_U64(aead_hex_decode("zz", back, sizeof(back), &out_len), -1);
}

AEAD_TEST(smoke_prng_deterministic)
{
    aead_prng a;
    aead_prng b;
    unsigned char x[64];
    unsigned char y[64];

    aead_prng_seed(&a, 0x12345678u);
    aead_prng_seed(&b, 0x12345678u);
    aead_prng_bytes(&a, x, sizeof(x));
    aead_prng_bytes(&b, y, sizeof(y));

    AEAD_CHECK_EQ_MEM(x, y, sizeof(x));

    aead_prng_seed(&b, 0x12345679u);
    aead_prng_bytes(&b, y, sizeof(y));
    AEAD_CHECK(memcmp(x, y, sizeof(x)) != 0);

    AEAD_CHECK(aead_prng_below(&a, 0) == 0u);
    AEAD_CHECK(aead_prng_below(&a, 7) < 7u);
}

AEAD_TEST(smoke_backend_log_capture)
{
    aead_backend_reset();
    aead_backend_report("soft");
    aead_backend_report("soft");
    aead_backend_report("aesni");

    AEAD_CHECK_EQ_U64(aead_backend_calls(), 3);
    AEAD_CHECK_EQ_U64(aead_backend_distinct_count(), 2);
    AEAD_CHECK(strcmp(aead_backend_distinct(0), "soft") == 0);
    AEAD_CHECK(strcmp(aead_backend_distinct(1), "aesni") == 0);
    AEAD_CHECK(strcmp(aead_backend_last(), "aesni") == 0);

    printf("  backends seen: %s, %s\n", aead_backend_distinct(0),
           aead_backend_distinct(1));
}

AEAD_TEST(smoke_baseline_memcpy)
{
    unsigned char src[4096];
    unsigned char dst[4096];
    size_t i;

    for (i = 0; i < sizeof(src); i++) {
        src[i] = (unsigned char)(i * 31u + 7u);
    }
    memset(dst, 0, sizeof(dst));
    memcpy(dst, src, sizeof(src));
    AEAD_CHECK_EQ_MEM(dst, src, sizeof(src));
}

AEAD_TEST(smoke_cycles)
{
    uint64_t t0, t1;

    if (!aead_cycles_available()) {
        printf("  cycle counter unavailable on this target, skipped\n");
        return;
    }
    t0 = aead_cycles_now();
    t1 = aead_cycles_now();
    AEAD_CHECK(t1 >= t0);
    printf("  cycles: %llu -> %llu\n", (unsigned long long)t0,
           (unsigned long long)t1);
}
