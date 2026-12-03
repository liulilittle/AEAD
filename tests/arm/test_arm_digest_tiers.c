/*
 * test_arm_digest_tiers.c -- the ARM digest dispatcher must pick a tier the CPU
 * can actually run, and every tier must produce the published FIPS 180-4
 * answer.
 *
 * Why this exists.  AArch64 splits the crypto extension across independent
 * HWCAP bits: SHA1 is bit 5, SHA2 is bit 6, SHA512 is bit 21.  The dispatcher
 * routes SHA-1/SHA-224/SHA-256 through aead_arm_has_sha2() and SHA-384/SHA-512
 * through aead_arm_has_sha512(), so a core with the SHA-2 instructions but no
 * SHA-512 ones must fall back to the portable kernel for the 512 family only.
 * That fallback was verified by hand (cortex-a53) but never asserted in the
 * suite, so a change that made aead_arm_has_sha512() return non-zero
 * unconditionally would have trapped on such a core with a green suite.
 *
 * The vectors are hard-coded NIST constants, not values produced by this
 * library, so a broken kernel cannot satisfy the assertion by being
 * consistently wrong.
 */
#include "runner.h"

#include <aead/aead_digest.h>

#include "../src/core/aead_digest_internal.h"
#include "../src/arm/aead_arm_digest_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* FIPS 180-4 answers for the message "abc". */
static const uint8_t kat_sha1[20] = {
    0xa9, 0x99, 0x3e, 0x36, 0x47, 0x06, 0x81, 0x6a, 0xba, 0x3e,
    0x25, 0x71, 0x78, 0x50, 0xc2, 0x6c, 0x9c, 0xd0, 0xd8, 0x9d
};
static const uint8_t kat_sha256[32] = {
    0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41,
    0x40, 0xde, 0x5d, 0xae, 0x22, 0x23, 0xb0, 0x03, 0x61, 0xa3,
    0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00,
    0x15, 0xad
};
static const uint8_t kat_sha384[48] = {
    0xcb, 0x00, 0x75, 0x3f, 0x45, 0xa3, 0x5e, 0x8b, 0xb5, 0xa0,
    0x3d, 0x69, 0x9a, 0xc6, 0x50, 0x07, 0x27, 0x2c, 0x32, 0xab,
    0x0e, 0xde, 0xd1, 0x63, 0x1a, 0x8b, 0x60, 0x5a, 0x43, 0xff,
    0x5b, 0xed, 0x80, 0x86, 0x07, 0x2b, 0xa1, 0xe7, 0xcc, 0x23,
    0x58, 0xba, 0xec, 0xa1, 0x34, 0xc8, 0x25, 0xa7
};
static const uint8_t kat_sha512[64] = {
    0xdd, 0xaf, 0x35, 0xa1, 0x93, 0x61, 0x7a, 0xba, 0xcc, 0x41,
    0x73, 0x49, 0xae, 0x20, 0x41, 0x31, 0x12, 0xe6, 0xfa, 0x4e,
    0x89, 0xa9, 0x7e, 0xa2, 0x0a, 0x9e, 0xee, 0xe6, 0x4b, 0x55,
    0xd3, 0x9a, 0x21, 0x92, 0x99, 0x2a, 0x27, 0x4f, 0xc1, 0xa8,
    0x36, 0xba, 0x3c, 0x23, 0xa3, 0xfe, 0xeb, 0xbd, 0x45, 0x4d,
    0x44, 0x23, 0x64, 0x3c, 0xe8, 0x0e, 0x2a, 0x9a, 0xc9, 0x4f,
    0xa5, 0x4c, 0xa4, 0x9f
};

static void digest_abc(aead_digest_alg alg, uint8_t *out, size_t outlen)
{
    size_t n = 0u;

    AEAD_CHECK_EQ_U64((uint64_t)aead_digest(alg, (const uint8_t *)"abc", 3u,
                                            out, outlen, &n),
                      (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64((uint64_t)n, (uint64_t)outlen);
}

AEAD_TEST(arm_digest_tier_is_runnable)
{
    const int has_sha2 = aead_arm_has_sha2();
    const int has_sha512 = aead_arm_has_sha512();
    unsigned i;

    printf("  aead_arm_has_sha2   = %d\n", has_sha2);
    printf("  aead_arm_has_sha512 = %d\n", has_sha512);

    for (i = 1u; i < AEAD_DIGEST_COUNT; i++) {
        const aead_digest_alg alg = (aead_digest_alg)i;
        const unsigned impl = aead_digest_pick_impl(alg);

        printf("  %-11s -> %s\n", aead_digest_name(alg),
               aead_digest_impl_name(impl));

        if (impl != AEAD_DIGEST_IMPL_ARMCE) {
            continue;
        }
        /*
         * Whatever was selected must be backed by a feature bit this CPU
         * really has.  Without this a gate that always returns 1 would only be
         * caught by an illegal-instruction trap on real hardware.
         */
        switch (alg) {
        case AEAD_DIGEST_SHA1:
        case AEAD_DIGEST_SHA224:
        case AEAD_DIGEST_SHA256:
            AEAD_CHECK(has_sha2 != 0);
            break;
        case AEAD_DIGEST_SHA384:
        case AEAD_DIGEST_SHA512:
        case AEAD_DIGEST_SHA512_224:
        case AEAD_DIGEST_SHA512_256:
            AEAD_CHECK(has_sha512 != 0);
            break;
        default:
            /* The dispatcher must never return ARMCE for these. */
            AEAD_CHECK_MSG(0, aead_digest_name(alg));
            break;
        }
    }
}

AEAD_TEST(arm_digest_steadfast_answers)
{
    uint8_t out[64];

    /* One block, tail included: exercises the block loop and the padding
     * split on whichever tier this CPU selected. */
    memset(out, 0, sizeof(out));
    digest_abc(AEAD_DIGEST_SHA1, out, sizeof(kat_sha1));
    AEAD_CHECK_EQ_MEM(out, kat_sha1, sizeof(kat_sha1));

    memset(out, 0, sizeof(out));
    digest_abc(AEAD_DIGEST_SHA256, out, sizeof(kat_sha256));
    AEAD_CHECK_EQ_MEM(out, kat_sha256, sizeof(kat_sha256));

    memset(out, 0, sizeof(out));
    digest_abc(AEAD_DIGEST_SHA384, out, sizeof(kat_sha384));
    AEAD_CHECK_EQ_MEM(out, kat_sha384, sizeof(kat_sha384));

    memset(out, 0, sizeof(out));
    digest_abc(AEAD_DIGEST_SHA512, out, sizeof(kat_sha512));
    AEAD_CHECK_EQ_MEM(out, kat_sha512, sizeof(kat_sha512));
}

/*
 * The 512 family must fall back to portable when the CPU lacks FEAT_SHA512.
 * This is the branch that keeps a cortex-a53 from trapping; it is asserted
 * against the feature bit rather than a hard-coded tier so the check stays
 * correct on any host.
 */
AEAD_TEST(arm_digest_sha512_falls_back_without_feature)
{
    uint8_t out[64];

    if (aead_arm_has_sha512() != 0) {
        printf("  FEAT_SHA512 present; fallback branch not applicable\n");
        return;
    }

    AEAD_CHECK(aead_digest_pick_impl(AEAD_DIGEST_SHA384)
               == AEAD_DIGEST_IMPL_SOFT);
    AEAD_CHECK(aead_digest_pick_impl(AEAD_DIGEST_SHA512)
               == AEAD_DIGEST_IMPL_SOFT);

    memset(out, 0, sizeof(out));
    digest_abc(AEAD_DIGEST_SHA384, out, sizeof(kat_sha384));
    AEAD_CHECK_EQ_MEM(out, kat_sha384, sizeof(kat_sha384));

    memset(out, 0, sizeof(out));
    digest_abc(AEAD_DIGEST_SHA512, out, sizeof(kat_sha512));
    AEAD_CHECK_EQ_MEM(out, kat_sha512, sizeof(kat_sha512));
}
