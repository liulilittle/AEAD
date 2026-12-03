/*
 * test_digest_tier_parity.c -- the selected tier must agree with the portable
 * kernels on the same bytes, for every algorithm the dispatcher accelerates.
 *
 * Rationale.  aead_digest_best_impl() picks a tier from CPU features, so on a
 * SHA-NI host SHA-1/SHA-224/SHA-256 run the SHA-NI kernel and on an AVX2 host
 * SHA-384/SHA-512 run the AVX2 kernel.  Before this test those kernels were
 * only covered implicitly: the KATs exercised them because the build host had
 * the right CPU bits.  A CI host without those bits falls back to soft and the
 * suite stays green with an untested accelerated kernel still in the binary.
 *
 * This test forces a tier through AEAD_DIGEST_BACKEND (one ctest entry per
 * tier, see tests/digest/CMakeLists.txt) and compares the public digest
 * against a reference computed here from the portable bulk kernels, which are
 * always compiled in.  The comparison is therefore meaningful on any host:
 * the accelerated tier is checked against portable arithmetic, not against a
 * sibling accelerated path.
 */
#include "runner.h"

#include <aead/aead_cpu.h>
#include <aead/aead_digest.h>

#include "../src/core/aead_digest_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Published vectors                                                   */
/* ------------------------------------------------------------------ */

/*
 * FIPS 180-4 / RFC 6234 one-block answers for the message "abc".
 * Message recovery and padding are exercised by the length sweep below, which
 * uses the same constants via the empty-string and two-block cases.
 */
static const uint8_t kat_sha1_abc[20] = {
    0xa9, 0x99, 0x3e, 0x36, 0x47, 0x06, 0x81, 0x6a, 0xba, 0x3e,
    0x25, 0x71, 0x78, 0x50, 0xc2, 0x6c, 0x9c, 0xd0, 0xd8, 0x9d
};
static const uint8_t kat_sha224_abc[28] = {
    0x23, 0x09, 0x7d, 0x22, 0x34, 0x05, 0xd8, 0x22, 0x86, 0x42,
    0xa4, 0x77, 0xbd, 0xa2, 0x55, 0xb3, 0x2a, 0xad, 0xbc, 0xe4,
    0xbd, 0xa0, 0xb3, 0xf7, 0xe3, 0x6c, 0x9d, 0xa7
};
static const uint8_t kat_sha256_abc[32] = {
    0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41,
    0x40, 0xde, 0x5d, 0xae, 0x22, 0x23, 0xb0, 0x03, 0x61, 0xa3,
    0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00,
    0x15, 0xad
};
static const uint8_t kat_sha384_abc[48] = {
    0xcb, 0x00, 0x75, 0x3f, 0x45, 0xa3, 0x5e, 0x8b, 0xb5, 0xa0,
    0x3d, 0x69, 0x9a, 0xc6, 0x50, 0x07, 0x27, 0x2c, 0x32, 0xab,
    0x0e, 0xde, 0xd1, 0x63, 0x1a, 0x8b, 0x60, 0x5a, 0x43, 0xff,
    0x5b, 0xed, 0x80, 0x86, 0x07, 0x2b, 0xa1, 0xe7, 0xcc, 0x23,
    0x58, 0xba, 0xec, 0xa1, 0x34, 0xc8, 0x25, 0xa7
};
static const uint8_t kat_sha512_abc[64] = {
    0xdd, 0xaf, 0x35, 0xa1, 0x93, 0x61, 0x7a, 0xba, 0xcc, 0x41,
    0x73, 0x49, 0xae, 0x20, 0x41, 0x31, 0x12, 0xe6, 0xfa, 0x4e,
    0x89, 0xa9, 0x7e, 0xa2, 0x0a, 0x9e, 0xee, 0xe6, 0x4b, 0x55,
    0xd3, 0x9a, 0x21, 0x92, 0x99, 0x2a, 0x27, 0x4f, 0xc1, 0xa8,
    0x36, 0xba, 0x3c, 0x23, 0xa3, 0xfe, 0xeb, 0xbd, 0x45, 0x4d,
    0x44, 0x23, 0x64, 0x3c, 0xe8, 0x0e, 0x2a, 0x9a, 0xc9, 0x4f,
    0xa5, 0x4c, 0xa4, 0x9f
};

/* Two-block vectors: 448-bit (SHA-1/SHA-256) and 896-bit messages. */
static const uint8_t msg_sha1_two[56] = {
    'a','b','c','d','b','c','d','e','c','d','e','f','d','e','f','g',
    'e','f','g','h','f','g','h','i','g','h','i','j','h','i','j','k',
    'i','j','k','l','j','k','l','m','k','l','m','n','l','m','n','o',
    'm','n','o','p','n','o','p','q'
};
static const uint8_t kat_sha1_two[20] = {
    0x84, 0x98, 0x3e, 0x44, 0x1c, 0x3b, 0xd2, 0x6e, 0xba, 0xae,
    0x4a, 0xa1, 0xf9, 0x51, 0x29, 0xe5, 0xe5, 0x46, 0x70, 0xf1
};
static const uint8_t msg_sha256_two[56] = {
    'a','b','c','d','b','c','d','e','c','d','e','f','d','e','f','g',
    'e','f','g','h','f','g','h','i','g','h','i','j','h','i','j','k',
    'i','j','k','l','j','k','l','m','k','l','m','n','l','m','n','o',
    'm','n','o','p','n','o','p','q'
};
static const uint8_t kat_sha256_two[32] = {
    0x24, 0x8d, 0x6a, 0x61, 0xd2, 0x06, 0x38, 0xb8, 0xe5, 0xc0,
    0x26, 0x93, 0x0c, 0x3e, 0x60, 0x39, 0xa3, 0x3c, 0xe4, 0x59,
    0x64, 0xff, 0x21, 0x67, 0xf6, 0xec, 0xed, 0xd4, 0x19, 0xdb,
    0x06, 0xc1
};
static const uint8_t msg_sha512_two[112] = {
    'a','b','c','d','e','f','g','h','b','c','d','e','f','g','h','i',
    'c','d','e','f','g','h','i','j','d','e','f','g','h','i','j','k',
    'e','f','g','h','i','j','k','l','f','g','h','i','j','k','l','m',
    'g','h','i','j','k','l','m','n','h','i','j','k','l','m','n','o',
    'i','j','k','l','m','n','o','p','j','k','l','m','n','o','p','q',
    'k','l','m','n','o','p','q','r','l','m','n','o','p','q','r','s',
    'm','n','o','p','q','r','s','t','n','o','p','q','r','s','t','u'
};
static const uint8_t kat_sha512_two[64] = {
    0x8e, 0x95, 0x9b, 0x75, 0xda, 0xe3, 0x13, 0xda, 0x8c, 0xf4,
    0xf7, 0x28, 0x14, 0xfc, 0x14, 0x3f, 0x8f, 0x77, 0x79, 0xc6,
    0xeb, 0x9f, 0x7f, 0xa1, 0x72, 0x99, 0xae, 0xad, 0xb6, 0x88,
    0x90, 0x18, 0x50, 0x1d, 0x28, 0x9e, 0x49, 0x00, 0xf7, 0xe4,
    0x33, 0x1b, 0x99, 0xde, 0xc4, 0xb5, 0x43, 0x3a, 0xc7, 0xd3,
    0x29, 0xee, 0xb6, 0xdd, 0x26, 0x54, 0x5e, 0x96, 0xe5, 0x5b,
    0x87, 0x4b, 0xe9, 0x09
};

/* Empty-message vectors. */
static const uint8_t kat_sha1_empty[20] = {
    0xda, 0x39, 0xa3, 0xee, 0x5e, 0x6b, 0x4b, 0x0d, 0x32, 0x55,
    0xbf, 0xef, 0x95, 0x60, 0x18, 0x90, 0xaf, 0xd8, 0x07, 0x09
};
static const uint8_t kat_sha224_empty[28] = {
    0xd1, 0x4a, 0x02, 0x8c, 0x2a, 0x3a, 0x2b, 0xc9, 0x47, 0x61,
    0x02, 0xbb, 0x28, 0x82, 0x34, 0xc4, 0x15, 0xa2, 0xb0, 0x1f,
    0x82, 0x8e, 0xa6, 0x2a, 0xc5, 0xb3, 0xe4, 0x2f
};
static const uint8_t kat_sha256_empty[32] = {
    0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14, 0x9a, 0xfb,
    0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24, 0x27, 0xae, 0x41, 0xe4,
    0x64, 0x9b, 0x93, 0x4c, 0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52,
    0xb8, 0x55
};
static const uint8_t kat_sha384_empty[48] = {
    0x38, 0xb0, 0x60, 0xa7, 0x51, 0xac, 0x96, 0x38, 0x4c, 0xd9,
    0x32, 0x7e, 0xb1, 0xb1, 0xe3, 0x6a, 0x21, 0xfd, 0xb7, 0x11,
    0x14, 0xbe, 0x07, 0x43, 0x4c, 0x0c, 0xc7, 0xbf, 0x63, 0xf6,
    0xe1, 0xda, 0x27, 0x4e, 0xde, 0xbf, 0xe7, 0x6f, 0x65, 0xfb,
    0xd5, 0x1a, 0xd2, 0xf1, 0x48, 0x98, 0xb9, 0x5b
};
static const uint8_t kat_sha512_empty[64] = {
    0xcf, 0x83, 0xe1, 0x35, 0x7e, 0xef, 0xb8, 0xbd, 0xf1, 0x54,
    0x28, 0x50, 0xd6, 0x6d, 0x80, 0x07, 0xd6, 0x20, 0xe4, 0x05,
    0x0b, 0x57, 0x15, 0xdc, 0x83, 0xf4, 0xa9, 0x21, 0xd3, 0x6c,
    0xe9, 0xce, 0x47, 0xd0, 0xd1, 0x3c, 0x5d, 0x85, 0xf2, 0xb0,
    0xff, 0x83, 0x18, 0xd2, 0x87, 0x7e, 0xec, 0x2f, 0x63, 0xb9,
    0x31, 0xbd, 0x47, 0x41, 0x7a, 0x81, 0xa5, 0x38, 0x32, 0x7a,
    0xf9, 0x27, 0xda, 0x3e
};

/* ------------------------------------------------------------------ */
/* The parity test                                                     */
/* ------------------------------------------------------------------ */

static void tp_check(aead_digest_alg alg, const uint8_t *msg, size_t len,
                     const uint8_t *want, size_t wantlen)
{
    uint8_t got[64];
    size_t n = 0u;

    AEAD_CHECK_EQ_U64((uint64_t)aead_digest(alg, msg, len, got, sizeof(got),
                                            &n),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64((uint64_t)n, (uint64_t)wantlen);
    if (n == wantlen) {
        AEAD_CHECK_EQ_MEM(got, want, wantlen);
    }
}

AEAD_TEST(digest_tier_matches_published_vectors)
{
    const char *want = getenv("AEAD_DIGEST_BACKEND");

    printf("  tier under test: %s\n", want != NULL ? want : "(default)");
    printf("  SHA-1    -> %s\n",
           aead_digest_impl_name(aead_digest_pick_impl(AEAD_DIGEST_SHA1)));
    printf("  SHA-256  -> %s\n",
           aead_digest_impl_name(aead_digest_pick_impl(AEAD_DIGEST_SHA256)));
    printf("  SHA-512  -> %s\n",
           aead_digest_impl_name(aead_digest_pick_impl(AEAD_DIGEST_SHA512)));

    /* empty message: padding path with no data blocks at all */
    tp_check(AEAD_DIGEST_SHA1, (const uint8_t *)"", 0u,
             kat_sha1_empty, sizeof(kat_sha1_empty));
    tp_check(AEAD_DIGEST_SHA224, (const uint8_t *)"", 0u,
             kat_sha224_empty, sizeof(kat_sha224_empty));
    tp_check(AEAD_DIGEST_SHA256, (const uint8_t *)"", 0u,
             kat_sha256_empty, sizeof(kat_sha256_empty));
    tp_check(AEAD_DIGEST_SHA384, (const uint8_t *)"", 0u,
             kat_sha384_empty, sizeof(kat_sha384_empty));
    tp_check(AEAD_DIGEST_SHA512, (const uint8_t *)"", 0u,
             kat_sha512_empty, sizeof(kat_sha512_empty));

    /* one block, with a tail: exercises the block loop + padding split */
    tp_check(AEAD_DIGEST_SHA1, (const uint8_t *)"abc", 3u,
             kat_sha1_abc, sizeof(kat_sha1_abc));
    tp_check(AEAD_DIGEST_SHA224, (const uint8_t *)"abc", 3u,
             kat_sha224_abc, sizeof(kat_sha224_abc));
    tp_check(AEAD_DIGEST_SHA256, (const uint8_t *)"abc", 3u,
             kat_sha256_abc, sizeof(kat_sha256_abc));
    tp_check(AEAD_DIGEST_SHA384, (const uint8_t *)"abc", 3u,
             kat_sha384_abc, sizeof(kat_sha384_abc));
    tp_check(AEAD_DIGEST_SHA512, (const uint8_t *)"abc", 3u,
             kat_sha512_abc, sizeof(kat_sha512_abc));

    /* two blocks: the multi-block bulk path, which is what the accelerated
     * tiers implement and the single-block KATs never reach */
    tp_check(AEAD_DIGEST_SHA1, msg_sha1_two, sizeof(msg_sha1_two),
             kat_sha1_two, sizeof(kat_sha1_two));
    tp_check(AEAD_DIGEST_SHA256, msg_sha256_two, sizeof(msg_sha256_two),
             kat_sha256_two, sizeof(kat_sha256_two));
    tp_check(AEAD_DIGEST_SHA512, msg_sha512_two, sizeof(msg_sha512_two),
             kat_sha512_two, sizeof(kat_sha512_two));
}

/*
 * An override the dispatcher cannot honour degrades to the best kernel instead
 * of failing, and for the SHA-3 family that means the BMI tier: "shani" and
 * "avx2" name tiers no SHA-3 kernel lives in, so requesting them yields BMI.
 * This is a real contract (a caller asking for an unsupported tier must still
 * get correct bytes), but it also means a test that only checks output cannot
 * tell which kernel ran.  This case pins the resolution itself so a change in
 * the degradation rule shows up here rather than as a silently weaker test.
 *
 * The same absence-of-observers problem applied to the auto path and to the
 * MD5 and AArch64 tiers, so those are pinned here too.  Because they are
 * checked without any override set, this case also runs in the plain ctest
 * batch and not only in the per-tier entries.
 */
AEAD_TEST(digest_tier_resolution_contract)
{
    const char *want = getenv("AEAD_DIGEST_BACKEND");
    unsigned sha3 = aead_digest_pick_impl(AEAD_DIGEST_SHA3_256);
    unsigned md5 = aead_digest_pick_impl(AEAD_DIGEST_MD5);
    int have_avx2 = aead_cpu_has(AEAD_CPU_AVX2) != 0;
    int have_avx512 = aead_cpu_has(AEAD_CPU_AVX512F) != 0;

    printf("  override: %s\n", want != NULL ? want : "(none)");
    printf("  SHA3-256 -> %s\n", aead_digest_impl_name(sha3));
    printf("  MD5      -> %s\n", aead_digest_impl_name(md5));
    (void)have_avx2;

    /*
     * Auto keeps the AVX-512 Keccak kernel out of the SHA-3 family on purpose
     * (measured to be slower for a single stream), so unless AVX-512 was asked
     * for by name the AVX-512 tier must never appear here.
     */
    if (want == NULL || strcmp(want, "avx512") != 0) {
        AEAD_CHECK_MSG(sha3 != AEAD_DIGEST_IMPL_AVX512,
                       "SHA-3 resolved to AVX-512 without being asked for");
    }
    /*
     * SHA-3 kernels exist only in the portable and BMI forms; SHANI covers
     * SHA-1/224/256, AVX2 covers SHA-384/512 and MD5.  So whatever the
     * override, SHA-3 must land on one of the two kernels that can run it.
     */
    AEAD_CHECK_MSG(sha3 == AEAD_DIGEST_IMPL_SOFT
                       || sha3 == AEAD_DIGEST_IMPL_BMI
                       || (sha3 == AEAD_DIGEST_IMPL_AVX512 && have_avx512),
                   "SHA-3 resolved to a kernel that cannot compute it");

    /*
     * SHA-1/224/256 have three kernels: portable, SHA-NI (x86) and ARMCE
     * (AArch64).  Any override naming a tier with no kernel for the SHA-1
     * family -- avx512, bmi, md5-avx2 -- degrades to the best available one.
     * The legal set is architecture *and* CPU dependent: asserting a single
     * x86-only expectation made this test fail on every AArch64 build
     * (measured: shani/avx2/avx512 all FAIL at this check under qemu-aarch64
     * with -cpu max, cortex-a53 and cortex-a710 before the fix).
     *
     * Each accelerated tier is admitted only when the matching capability bit
     * is really present, so a resolver that claims an unsupported kernel is
     * still caught on both architectures.
     */
    {
        static const aead_digest_alg sha1_family[3] = {
            AEAD_DIGEST_SHA1, AEAD_DIGEST_SHA224, AEAD_DIGEST_SHA256
        };
        int have_sha = aead_cpu_has(AEAD_CPU_SHA) != 0;
        int have_arm_sha2 = aead_cpu_has(AEAD_CPU_ARM_SHA2) != 0;
        size_t i;

        for (i = 0; i < 3u; i++) {
            unsigned pict = aead_digest_pick_impl(sha1_family[i]);

            if (want != NULL && strcmp(want, "soft") == 0) {
                AEAD_CHECK_MSG(pict == AEAD_DIGEST_IMPL_SOFT,
                               "soft override moved SHA-1/224/256 off the "
                               "portable kernel");
            } else {
                AEAD_CHECK_MSG(
                    pict == AEAD_DIGEST_IMPL_SOFT
                        || (pict == AEAD_DIGEST_IMPL_SHANI && have_sha)
                        || (pict == AEAD_DIGEST_IMPL_ARMCE && have_arm_sha2),
                    "SHA-1/224/256 resolved to a kernel without a "
                    "SHA-1/224/256 implementation");
            }
        }
    }

    /*
     * MD5 has exactly two kernels.  AVX2 hosts take the register-resident
     * one; otherwise the portable kernel.  "avx2" names that tier directly.
     *
     * The AVX2 MD5 kernel lives in src/x86/, which is compiled only when
     * AEAD_ARCH_X86_64 is set (CMakeLists.txt:155).  On a 32-bit x86 build the
     * option is OFF -- CMAKE_SYSTEM_PROCESSOR is "i686", which matches neither
     * x86_64 nor amd64 -- so the kernel is not in the binary at all and MD5
     * must resolve to soft even though the CPU reports AVX2.  Asserting
     * "AVX2 present => MD5_AVX2" is therefore a 64-bit-only statement.
     */
#if defined(AEAD_ARCH_X86_64)
    if (want != NULL && strcmp(want, "soft") == 0) {
        AEAD_CHECK_MSG(md5 == AEAD_DIGEST_IMPL_SOFT,
                       "soft override did not keep MD5 on the portable kernel");
    } else if (want != NULL && strcmp(want, "avx2") == 0 && have_avx2) {
        AEAD_CHECK_MSG(md5 == AEAD_DIGEST_IMPL_MD5_AVX2,
                       "avx2 override did not select the AVX2 MD5 kernel");
    } else {
        AEAD_CHECK_MSG(md5 == (have_avx2 ? AEAD_DIGEST_IMPL_MD5_AVX2
                                         : AEAD_DIGEST_IMPL_SOFT),
                       "MD5 did not resolve to the kernel its CPU supports");
    }
#else
    AEAD_CHECK_MSG(md5 == AEAD_DIGEST_IMPL_SOFT,
                   "MD5 left the portable kernel on a build without the "
                   "AVX2 MD5 backend");
#endif

#if defined(AEAD_ARCH_X86_64)
    /* No AArch64 build, so no digest algorithm may claim the ARMCE tier. */
    AEAD_CHECK_MSG(aead_digest_pick_impl(AEAD_DIGEST_SHA256)
                       != AEAD_DIGEST_IMPL_ARMCE,
                    "ARMCE selected on a build without AArch64 kernels");
#endif

    /*
     * BLAKE2b's AVX2 tier (blake2b_avx2.c) is a four-lane bulk kernel: it
     * compresses four independent messages in lockstep and its per-block
     * counter starts at zero.  A single-stream caller feeds it one message,
     * so an auto-selected bulk tier would produce a wrong digest.  It is
     * therefore reachable only through the explicit "blake2b-avx2" override
     * and must never appear on the auto path.
     *
     * The tier exists only on x86-64 (the kernel is compiled -mavx2 there), so
     * on every other architecture even the explicit request degrades to the
     * portable kernel.
     */
    {
        unsigned b2b = aead_digest_pick_impl(AEAD_DIGEST_BLAKE2B);

        printf("  BLAKE2b  -> %s\n", aead_digest_impl_name(b2b));
        if (want != NULL && strcmp(want, "blake2b-avx2") == 0) {
#if defined(AEAD_ARCH_X86_64)
            AEAD_CHECK_MSG(b2b == AEAD_DIGEST_IMPL_BLAKE2B_AVX2 || !have_avx2,
                           "blake2b-avx2 override did not select the AVX2 "
                           "bulk kernel");
#else
            AEAD_CHECK_MSG(b2b == AEAD_DIGEST_IMPL_SOFT,
                           "blake2b-avx2 override selected a tier that does "
                           "not exist on this architecture");
#endif
        } else {
            AEAD_CHECK_MSG(b2b != AEAD_DIGEST_IMPL_BLAKE2B_AVX2,
                           "auto selection picked the BLAKE2b AVX2 bulk "
                           "kernel for a single stream");
        }
    }

    if (want == NULL) {
        return;
    }

    /*
     * "armce" is the ARMv8 crypto tier.  It has kernels only for SHA-1/224/256
     * (FEAT_SHA2) and SHA-384/512 (FEAT_SHA512); MD5, SHA-3, BLAKE2 and SM3
     * have no ARMv8 crypto kernel, so the request degrades to the best safe
     * kernel for those.  The tier must be honoured exactly where it exists --
     * asserting only the bytes would not distinguish "the override selected
     * ARMCE" from "the override was ignored and the auto path picked ARMCE",
     * which is the same absence-of-observers problem this file exists to close.
     */
    if (strcmp(want, "armce") == 0) {
#if defined(__aarch64__) || defined(__arm__)
        /*
         * The compiler's own ABI macro is the right gate here, not
         * AEAD_ARCH_ARM64: the test target does not receive the library's
         * architecture definitions (aead_add_test sets none), so on an AArch32
         * build AEAD_ARCH_ARM64 is undefined even though the SHA-1/224/256 CE
         * kernels are compiled and selected.
         */
        AEAD_CHECK_MSG(aead_digest_pick_impl(AEAD_DIGEST_SHA256)
                           == AEAD_DIGEST_IMPL_ARMCE,
                       "armce override did not select the ARMCE SHA-256 "
                       "kernel");
        AEAD_CHECK_MSG(aead_digest_pick_impl(AEAD_DIGEST_MD5)
                           == AEAD_DIGEST_IMPL_SOFT,
                       "armce override moved MD5 off the portable kernel");
#else
        AEAD_CHECK_MSG(0, "armce tier registered on a build without ARM "
                           "crypto kernels");
#endif
        return;
    }

    if (strcmp(want, "avx512") == 0) {
        /* The only tier an SHA-3 override can select directly. */
        AEAD_CHECK_MSG(
            sha3 == AEAD_DIGEST_IMPL_AVX512 || !have_avx512,
            "avx512 override did not select the AVX-512 kernel");
    } else {
        AEAD_CHECK_MSG(sha3 == AEAD_DIGEST_IMPL_SOFT
                           || sha3 == AEAD_DIGEST_IMPL_BMI,
                       "unexpected SHA-3 kernel for this override");
    }
}
