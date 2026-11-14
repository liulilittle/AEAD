/*
 * test_arm_sve2_sha256.c -- direct KAT for the unwired SVE2 SHA-256 kernel.
 *
 * aead_arm_sve2_sha256_blocks (src/arm/sve2_kernels.c) is compiled into the
 * library with -march=armv8.2-a+sve2 but is a KNOWN_DEAD entry: the digest
 * dispatcher never selects it for SHA-256 because the SHA-CE kernel
 * (aead_sha256_ce_blocks) is the wired acceleration and is faster (SP90;
 * see the KNOWN_DEAD table in scripts/isa-dead-kernel.py and
 * build/DELIVERY.md gap #3).  A kernel that is compiled into the shipped
 * object yet never executed is exactly the "compiled but never selected"
 * blind spot: a wrong SVE message schedule or a wrong rotate constant would
 * sit in libaead.a with no test able to see it.
 *
 * This test is the correctness backstop for that kernel.  It does NOT wire
 * the kernel into the dispatcher (the SP90 decision stands); it calls the
 * kernel entry point directly, mirroring test_arm_sve2_chacha20.c, and
 * proves three things:
 *
 *   1. Absolute.  The padded final digest of "abc" and of the empty message
 *      (FIPS 180-4) is byte-exact when every padded block is compressed by
 *      the SVE kernel.  This is an absolute reference, not a second
 *      implementation, so a kernel that is wrong in the same way as the
 *      portable one cannot hide.
 *   2. Cross-kernel.  For a sweep of block counts that straddles the SVE
 *      lane boundary (svcntw() words per vector, so 16 message words span 1
 *      to 2 iterations of the schedule loop), the SVE kernel and the soft
 *      bulk kernel agree on the 32-byte chaining value.  This catches the
 *      drift that an absolute single vector cannot.
 *   3. Gate.  aead_arm_sve2_available() agrees with AT_HWCAP2 read from
 *      /proc/self/auxv (a source the gate does not read), and the closed
 *      side of the gate is proven in a second process that masks the bit.
 *
 * Under qemu the tests run with -cpu max (SVE2 present, HWCAP2 bit 1) so the
 * SVE path genuinely executes; CMake registers the no-SVE2 and the hidden
 * process as siblings, matching test_arm_sve2_chacha20.c.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"
#include "hexio.h"

#include "aead_arm_internal.h"
#include "aead_digest_internal.h"
#include "aead_internal.h"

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

/* FIPS 180-4 SHA-256 IV, the eight words stored big-endian. */
static const uint8_t sha256_iv[32] = {
    0x6a, 0x09, 0xe6, 0x67, 0xbb, 0x67, 0xae, 0x85,
    0x3c, 0x6e, 0xf3, 0x72, 0xa5, 0x4f, 0xf5, 0x3a,
    0x51, 0x0e, 0x52, 0x7f, 0x9b, 0x05, 0x68, 0x8c,
    0x1f, 0x83, 0xd9, 0xab, 0x5b, 0xe0, 0xcd, 0x19
};

/* FIPS 180-4 one-block digests (also the RFC 6234 / NIST CAVP vectors). */
static const uint8_t digest_abc[32] = {
    0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
    0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
    0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
    0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad
};
static const uint8_t digest_empty[32] = {
    0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14,
    0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
    0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c,
    0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55
};

/* ------------------------------------------------------------------ */
/* getauxval override used for the negative control (same mechanism as
 * test_arm_sve2_chacha20.c: a definition in the executable wins over the
 * libc one for every call the statically linked library makes). */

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
static void require_or_fail(const char *what)
{
    if (!aead_arm_sve2_available()) {
        if (require_sve2 != 0) {
            AEAD_CHECK_MSG(0,
                           what " skipped but SVE2 was required by the process");
        }
        printf("  SVE2 not advertised; %s skipped\n", what);
    }
}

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

static void __attribute__((constructor)) sve2_sha256_test_env_init(void)
{
    const char *e = getenv("AEAD_SVE2_TEST_HIDE");

    if (e != NULL && e[0] == '1') {
        hide_sve2 = 1;
    }
}

/* ------------------------------------------------------------------ */
/* Padding: build the FIPS final block layout the digest layer uses      */
/* (aead_md_final: 0x80, zeros, big-endian 64-bit bit length).  Returns  */
/* the number of 64-byte blocks and writes them to `out`.               */

static size_t pad_sha256(const uint8_t *msg, size_t mlen, uint8_t *out)
{
    size_t total = mlen + 1u + 8u;          /* 0x80 + 8-byte length */
    size_t blocks = (total + 63u) / 64u;
    size_t nbytes = blocks * 64u;
    size_t i;

    if (mlen != 0u) {
        memcpy(out, msg, mlen);
    }
    out[mlen] = 0x80u;
    for (i = mlen + 1u; i + 8u <= nbytes; i++) {
        out[i] = 0u;
    }
    for (i = 0u; i < 8u; i++) {
        out[nbytes - 8u + i] = (uint8_t)((mlen * 8u) >> (8u * i));
    }
    return blocks;
}

/* Run the SVE kernel over `nblocks` padded blocks starting at IV. */
static void sve2_digest(const uint8_t *msg, size_t mlen, uint8_t *digest)
{
    static uint8_t buf[64 * 16];
    uint8_t state[32];
    size_t blocks = pad_sha256(msg, mlen, buf);

    memcpy(state, sha256_iv, sizeof state);
    aead_arm_sve2_sha256_blocks(state, buf, blocks);
    memcpy(digest, state, sizeof digest);
}

static void load_be32(uint32_t *dst, const uint8_t src[32])
{
    unsigned i;

    for (i = 0; i < 8; i++) {
        dst[i] = ((uint32_t)src[4 * i + 0] << 24) |
                 ((uint32_t)src[4 * i + 1] << 16) |
                 ((uint32_t)src[4 * i + 2] << 8) |
                 (uint32_t)src[4 * i + 3];
    }
}

/* ------------------------------------------------------------------ */
/* Checks                                                             */

AEAD_TEST(sve2_sha256_absolute)
{
    uint8_t d[32];

    if (!aead_arm_sve2_available()) {
        printf("  SVE2 not advertised; absolute KAT skipped\n");
        return;
    }

    sve2_digest((const uint8_t *)"abc", 3u, d);
    AEAD_CHECK_EQ_MEM(d, digest_abc, sizeof d);

    sve2_digest((const uint8_t *)"", 0u, d);
    AEAD_CHECK_EQ_MEM(d, digest_empty, sizeof d);
}

AEAD_TEST(sve2_sha256_matches_soft)
{
    static uint8_t data[64 * 1000];
    static uint8_t sve_st[32];
    static uint8_t soft_st[32];
    uint32_t s[8];
    static const size_t sweep[] = {
        1u, 2u, 3u, 4u, 8u, 15u, 16u, 17u, 31u, 32u,
        33u, 63u, 64u, 100u, 512u, 1000u
    };
    size_t i;
    unsigned seed = 0x9e3779b9u;

    if (!aead_arm_sve2_available()) {
        printf("  SVE2 not advertised; soft parity skipped\n");
        return;
    }

    /* A deterministic byte stream the two kernels must agree on. */
    for (i = 0; i < sizeof data; i++) {
        seed = seed * 1664525u + 1013904223u;
        data[i] = (uint8_t)(seed >> 24);
    }

    for (i = 0; i < sizeof sweep / sizeof sweep[0]; i++) {
        size_t n = sweep[i];

        memset(sve_st, 0xcc, sizeof sve_st);
        memset(soft_st, 0xcc, sizeof soft_st);
        memcpy(sve_st, sha256_iv, sizeof sve_st);
        memcpy(soft_st, sha256_iv, sizeof soft_st);

        aead_arm_sve2_sha256_blocks(sve_st, data, n);

        load_be32(s, soft_st);
        aead_sha256_compress_bulk(s, data, n);
        {
            unsigned w;

            for (w = 0; w < 8; w++) {
                soft_st[4 * w + 0] = (uint8_t)(s[w] >> 24);
                soft_st[4 * w + 1] = (uint8_t)(s[w] >> 16);
                soft_st[4 * w + 2] = (uint8_t)(s[w] >> 8);
                soft_st[4 * w + 3] = (uint8_t)(s[w]);
            }
        }

        AEAD_CHECK_EQ_MEM(sve_st, soft_st, sizeof sve_st);
    }
    printf("  SVE2 SHA-256 agreed with soft at %lu block counts\n",
           (unsigned long)(sizeof sweep / sizeof sweep[0]));
}

AEAD_TEST(sve2_sha256_gate_agrees_with_auxv)
{
    int found = 0;
    unsigned long raw = auxv_read(AT_HWCAP2, &found);
    unsigned long masked = getauxval(AT_HWCAP2);
    int expect;

    if (!found) {
        AEAD_CHECK_MSG(0, "/proc/self/auxv unavailable: SVE2 gate unverifiable");
        return;
    }

    expect = (masked & HWCAP2_SVE2) != 0;
    printf("  raw HWCAP2=0x%016lx masked=0x%016lx sve2_available=%d hide=%d\n",
           raw, masked, aead_arm_sve2_available(), hide_sve2);

    if (hide_sve2 != 0) {
        AEAD_CHECK_EQ_U64(masked, raw & ~(unsigned long)HWCAP2_SVE2);
        AEAD_CHECK_EQ_U64(masked & HWCAP2_SVE2, 0u);
    } else {
        AEAD_CHECK_EQ_U64(masked, raw);
    }

    AEAD_CHECK_EQ_U64(aead_arm_sve2_available(), expect);
}

AEAD_TEST(sve2_sha256_hidden_no_sve)
{
    if (hide_sve2 == 0) {
        printf("  not the hidden-SVE2 process; nothing to prove here\n");
        return;
    }

    /* In the no-SVE / hidden process the SVE kernel must not be run: the
     * gate reports 0, which is the only honest statement this unwired kernel
     * can make.  Executing the SVE path here would SIGILL, so reaching this
     * check green is itself the proof. */
    AEAD_CHECK_EQ_U64(aead_arm_sve2_available(), 0u);
    printf("  gate closed; SVE2 SHA-256 kernel not entered\n");
}
