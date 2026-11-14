/*
 * test_arm_sve2_chacha20.c -- SVE2 ChaCha20 kernel, its dispatch and its gate.
 *
 * Before this work the SVE2 ChaCha20 kernel existed but was unpublished: the
 * ChaCha20 slot of aead_neon_ops pointed straight at the 4-way NEON kernel, so
 * no build could reach a single SVE2 instruction.  "Published" has to mean
 * three things, and each gets its own checks:
 *
 *   1. The kernel is correct against an absolute reference (RFC 8439 s.2.3.2
 *      block-function vector), not merely against NEON.  A kernel that is
 *      wrong in the same way as the portable one would otherwise hide.
 *   2. It agrees with NEON over lengths that straddle both switch points (the
 *      4-way NEON kernel switches at 256 bytes, SVE2 at svcntw()*64), through
 *      the kernel entry and through the dispatch entry and through the public
 *      streaming API.
 *   3. The gate holds.  aead_arm_sve2_available() must agree with AT_HWCAP2,
 *      and when SVE2 is hidden the dispatch entry must still return the NEON
 *      answer.
 *
 * The hidden-SVE2 mode is AEAD_SVE2_TEST_HIDE=1, which masks HWCAP2_SVE2 in a
 * local getauxval() override.  A definition in the executable wins over libc
 * for every call the statically linked library makes, which is the only way to
 * steer a gate that reads AT_HWCAP2: LD_PRELOAD/QEMU_LD_PRELOAD cannot
 * intercept a static link, and qemu-user cannot fake AT_HWCAP2.  The gate
 * caches its verdict on the first call, so the two modes have to be two
 * processes; tests/arm/CMakeLists.txt registers both.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"

#include "aead_arm_internal.h"
#include "aead_internal.h"

#include "aead/aead_chacha20.h"

#include <elf.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <unistd.h>

#ifndef HWCAP2_SVE2
#define HWCAP2_SVE2 (1UL << 1)
#endif

#define MAXB 16384u

/* ------------------------------------------------------------------ */
/* getauxval override used for the negative control                    */
/* ------------------------------------------------------------------ */

static int hide_sve2 = 0;

static unsigned long auxv_read(unsigned long type, int *found)
{
    unsigned long pair[2];
    ssize_t n;
    int fd = open("/proc/self/auxv", O_RDONLY);

    *found = 0;
    if (fd < 0) {
        return 0UL;
    }
    for (;;) {
        n = read(fd, pair, (size_t)sizeof pair);
        if (n != (ssize_t)sizeof pair) {
            (void)close(fd);
            return 0UL;
        }
        if (pair[0] == AT_NULL) {
            (void)close(fd);
            return 0UL;
        }
        if (pair[0] == type) {
            *found = 1;
            (void)close(fd);
            return pair[1];
        }
    }
}

/*
 * Read the real value from /proc/self/auxv and mask SVE2 out when the negative
 * control asks for it.  Everything else is passed through untouched, so any
 * other library code that calls getauxval() keeps working.
 */
unsigned long getauxval(unsigned long type)
{
    int found;
    unsigned long v = auxv_read(type, &found);

    if (!found) {
        return 0UL;
    }
    if (type == AT_HWCAP2 && hide_sve2 != 0) {
        return v & ~(unsigned long)HWCAP2_SVE2;
    }
    return v;
}

/*
 * The library caches the gate verdict on its first dispatch call, so the
 * environment has to be read before any test body runs.  A constructor is the
 * earliest point available: the harness owns main().
 */
static void __attribute__((constructor)) sve2_test_env_init(void)
{
    const char *e = getenv("AEAD_SVE2_TEST_HIDE");

    if (e != NULL && e[0] == '1') {
        hide_sve2 = 1;
    }
}

/* ------------------------------------------------------------------ */
/* Reference data and helpers                                          */
/* ------------------------------------------------------------------ */

static void load_le32(uint32_t *dst, const uint8_t *src, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        dst[i] = (uint32_t)src[4 * i]
                 | ((uint32_t)src[4 * i + 1] << 8)
                 | ((uint32_t)src[4 * i + 2] << 16)
                 | ((uint32_t)src[4 * i + 3] << 24);
    }
}

/* RFC 8439 s.2.3.2: block-function output for key 00..1f,
 * nonce 00:00:00:09:00:00:00:4a:00:00:00:00, counter 1.  This is the
 * KEYSTREAM, so it is compared against a zero plaintext.  Note the 0x09 at
 * nonce byte 3 and the 0x4a at byte 7 -- both are easy to drop when a vector
 * is retyped from memory, and either mistake looks exactly like a kernel bug
 * (it cost one false MISMATCH while wiring this up). */
static const uint8_t rfc_key[32] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
    0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f
};
static const uint8_t rfc_nonce[12] = {
    0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x4a, 0x00, 0x00, 0x00, 0x00
};
static const uint8_t rfc_block[64] = {
    0x10, 0xf1, 0xe7, 0xe4, 0xd1, 0x3b, 0x59, 0x15,
    0x50, 0x0f, 0xdd, 0x1f, 0xa3, 0x20, 0x71, 0xc4,
    0xc7, 0xd1, 0xf4, 0xc7, 0x33, 0xc0, 0x68, 0x03,
    0x04, 0x22, 0xaa, 0x9a, 0xc3, 0xd4, 0x6c, 0x4e,
    0xd2, 0x82, 0x64, 0x46, 0x07, 0x9f, 0xaa, 0x09,
    0x14, 0xc2, 0xd7, 0x05, 0xd9, 0x8b, 0x02, 0xa2,
    0xb5, 0x12, 0x9c, 0xd1, 0xde, 0x16, 0x4e, 0xb9,
    0xcb, 0xd0, 0x83, 0xe8, 0xa2, 0x50, 0x3c, 0x4e
};

static const size_t sweep[] = { 0u, 1u, 63u, 64u, 65u, 127u, 128u, 255u,
                                256u, 1000u, 1024u, 4096u, 16384u };

static void fill_pattern(uint8_t *p, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        p[i] = (uint8_t)(i * 31u + 11u);
    }
}

/* ------------------------------------------------------------------ */
/* Checks                                                             */
/* ------------------------------------------------------------------ */

AEAD_TEST(sve2_kernel_rfc8439_block)
{
    uint8_t zero[64];
    uint8_t ks[64];
    uint32_t kw[8];
    uint32_t nw[3];

    if (!aead_arm_sve2_available()) {
        printf("  SVE2 not advertised; kernel KAT skipped\n");
        return;
    }

    memset(zero, 0, sizeof zero);
    memset(ks, 0xcc, sizeof ks);
    load_le32(kw, rfc_key, 8u);
    load_le32(nw, rfc_nonce, 3u);
    aead_arm_sve2_chacha20(ks, zero, sizeof ks, kw, nw, 1u);
    AEAD_CHECK_EQ_MEM(ks, rfc_block, sizeof ks);
}

AEAD_TEST(sve2_kernel_matches_neon)
{
    static uint8_t in[MAXB];
    static uint8_t a[MAXB];
    static uint8_t b[MAXB];
    uint32_t kw[8];
    uint32_t nw[3];
    size_t i;

    if (!aead_arm_sve2_available()) {
        printf("  SVE2 not advertised; kernel parity skipped\n");
        return;
    }

    fill_pattern(in, sizeof in);
    load_le32(kw, rfc_key, 8u);
    load_le32(nw, rfc_nonce, 3u);

    for (i = 0u; i < sizeof sweep / sizeof sweep[0]; i++) {
        size_t n = sweep[i];

        memset(a, 0xaa, sizeof a);
        memset(b, 0xbb, sizeof b);
        aead_chacha20_xor_neon(a, in, n, rfc_key, rfc_nonce, 7u);
        aead_arm_sve2_chacha20(b, in, n, kw, nw, 7u);
        AEAD_CHECK_EQ_MEM(b, a, n);
        if (n < sizeof a) {
            AEAD_CHECK_EQ_U64(b[n], 0xbb);
        }
    }
}

AEAD_TEST(dispatch_slot_is_the_gated_entry)
{
    AEAD_CHECK(aead_neon_ops.chacha20_xor == aead_chacha20_xor_arm);
    AEAD_CHECK(aead_neon_ops.chacha20_xor != aead_chacha20_xor_neon);
}

AEAD_TEST(dispatch_matches_neon_at_every_length)
{
    static uint8_t in[MAXB];
    static uint8_t a[MAXB];
    static uint8_t b[MAXB];
    size_t i;

    fill_pattern(in, sizeof in);

    for (i = 0u; i < sizeof sweep / sizeof sweep[0]; i++) {
        size_t n = sweep[i];

        memset(a, 0x11, sizeof a);
        memset(b, 0x22, sizeof b);
        aead_chacha20_xor_neon(a, in, n, rfc_key, rfc_nonce, 1234u);
        aead_chacha20_xor_arm(b, in, n, rfc_key, rfc_nonce, 1234u);
        AEAD_CHECK_EQ_MEM(b, a, n);
        if (n < sizeof a) {
            AEAD_CHECK_EQ_U64(b[n], 0x22);
        }
    }
}

AEAD_TEST(dispatch_matches_public_api)
{
    static uint8_t in[MAXB];
    static uint8_t a[MAXB];
    static uint8_t b[MAXB];
    size_t i;

    fill_pattern(in, sizeof in);

    for (i = 0u; i < sizeof sweep / sizeof sweep[0]; i++) {
        size_t n = sweep[i];
        aead_chacha20_ctx ctx;

        memset(a, 0x33, sizeof a);
        memset(b, 0x44, sizeof b);
        AEAD_CHECK_EQ_U64(aead_chacha20_init(&ctx, rfc_key, rfc_nonce, 12u, 99u),
                          AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_chacha20_update(&ctx, in, n, a, sizeof a),
                          AEAD_OK);
        aead_chacha20_clear(&ctx);

        aead_chacha20_xor_arm(b, in, n, rfc_key, rfc_nonce, 99u);
        AEAD_CHECK_EQ_MEM(b, a, n);
    }
}

AEAD_TEST(gate_agrees_with_auxv)
{
    /*
     * The expected value must come from a source the gate does not read,
     * otherwise this check is a tautology: the library and the test would both
     * call the same overridden getauxval() and always agree.  auxv_read() goes
     * to /proc/self/auxv directly, bypassing the override entirely.
     */
    int found = 0;
    unsigned long raw = auxv_read(AT_HWCAP2, &found);
    unsigned long masked = getauxval(AT_HWCAP2);
    int expect;

    if (!found) {
        /* /proc not mounted: the gate sees 0 and so would any check, so the
         * whole SVE2 half of this file would silently "pass" by skipping.
         * Fail loudly instead of reporting a green run that proved nothing. */
        AEAD_CHECK_MSG(0, "/proc/self/auxv unavailable: SVE2 gate unverifiable");
        return;
    }

    expect = (masked & HWCAP2_SVE2) != 0;
    printf("  raw HWCAP2=0x%08lx masked=0x%08lx sve2_available=%d hide=%d\n",
           raw, masked, aead_arm_sve2_available(), hide_sve2);

    /* The override must actually do what it claims, or the closed-side test is
     * exercising nothing. */
    if (hide_sve2 != 0) {
        AEAD_CHECK_EQ_U64(masked, raw & ~(unsigned long)HWCAP2_SVE2);
        AEAD_CHECK_EQ_U64((masked & HWCAP2_SVE2), 0u);
    } else {
        AEAD_CHECK_EQ_U64(masked, raw);
    }

    AEAD_CHECK_EQ_U64(aead_arm_sve2_available(), expect);

    if (expect) {
        size_t group = aead_arm_sve2_chacha20_group_bytes();

        AEAD_CHECK(group > 0u);
        AEAD_CHECK(group % 64u == 0u);
        printf("  sve2 block group = %lu bytes\n", (unsigned long)group);
    }
}

AEAD_TEST(hidden_gate_falls_back_to_neon)
{
    static uint8_t in[MAXB];
    static uint8_t a[MAXB];
    static uint8_t b[MAXB];
    size_t i;

    if (hide_sve2 == 0) {
        printf("  not the hidden-SVE2 process; nothing to prove here\n");
        return;
    }

    /* The gate must report closed, and the dispatch must still be correct.
     * Reaching the checks is itself part of the proof: had the dispatch
     * executed the SVE2 kernel anyway, this process would have taken SIGILL
     * (exit 132) instead of printing anything. */
    AEAD_CHECK_EQ_U64(aead_arm_sve2_available(), 0u);

    fill_pattern(in, sizeof in);
    for (i = 0u; i < sizeof sweep / sizeof sweep[0]; i++) {
        size_t n = sweep[i];

        memset(a, 0x55, sizeof a);
        memset(b, 0x66, sizeof b);
        aead_chacha20_xor_neon(a, in, n, rfc_key, rfc_nonce, 31u);
        aead_chacha20_xor_arm(b, in, n, rfc_key, rfc_nonce, 31u);
        AEAD_CHECK_EQ_MEM(b, a, n);
    }
    printf("  gate closed; dispatch matched NEON at %lu lengths\n",
           (unsigned long)(sizeof sweep / sizeof sweep[0]));
}
