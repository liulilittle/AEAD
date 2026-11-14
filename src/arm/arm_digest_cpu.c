/*
 * arm_digest_cpu.c -- HWCAP queries for the AArch64 digest kernels.
 *
 * Kept separate from src/core/aead_cpu.c so the public CPU-feature surface
 * (include/aead/aead_cpu.h, a frozen API header) does not have to grow a bit
 * for FEAT_SHA512.  The digest dispatcher asks these functions instead.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_arm_digest_internal.h"

#if (defined(__aarch64__) || defined(__arm__)) && defined(__ARM_FEATURE_CRYPTO)

#include <sys/auxv.h>

#ifndef AT_HWCAP
#  define AT_HWCAP 16
#endif
#ifndef AT_HWCAP2
#  define AT_HWCAP2 26
#endif
#ifndef HWCAP_SHA2
#  define HWCAP_SHA2 (1ul << 6)
#endif
#ifndef HWCAP_SHA512
#  define HWCAP_SHA512 (1ul << 21)
#endif

/*
 * AArch32 splits the crypto features across TWO auxv words.  NEON is in
 * AT_HWCAP bit 12, but SHA1 is AT_HWCAP2 bit 2 and SHA2 is AT_HWCAP2 bit 3
 * (verified against /usr/arm-linux-gnueabihf/include/asm/hwcap.h).  AArch64
 * puts both SHA bits in AT_HWCAP (SHA2 bit 6, SHA512 bit 21).  Reading the
 * AArch64 bit positions on ARM32 returns 0 on every CPU, which would silently
 * disable the CE kernels even on a core that has them.
 *
 * FEAT_SHA512 does not exist in AArch32 at all, so aead_arm_has_sha512() is
 * constant 0 there and the dispatcher correctly keeps SHA-384/512 on the
 * portable path.
 */
#if defined(__arm__) && !defined(__aarch64__)
#  ifndef HWCAP2_SHA1
#    define HWCAP2_SHA1 (1ul << 2)
#  endif
#  ifndef HWCAP2_SHA2
#    define HWCAP2_SHA2 (1ul << 3)
#  endif

int aead_arm_has_sha2(void)
{
    /* SHA-1 and SHA-256 ship together in the ARMv8 AArch32 crypto extension;
     * require both so a core with only one cannot select the wrong kernel. */
    unsigned long h2 = getauxval((unsigned long)AT_HWCAP2);

    return ((h2 & (unsigned long)HWCAP2_SHA1) != 0ul) &&
           ((h2 & (unsigned long)HWCAP2_SHA2) != 0ul);
}

int aead_arm_has_sha512(void)
{
    return 0;
}

#else

int aead_arm_has_sha2(void)
{
    return (getauxval((unsigned long)AT_HWCAP) & (unsigned long)HWCAP_SHA2) != 0ul;
}

int aead_arm_has_sha512(void)
{
    return (getauxval((unsigned long)AT_HWCAP) & (unsigned long)HWCAP_SHA512) != 0ul;
}

#endif

#else

int aead_arm_has_sha2(void) { return 0; }
int aead_arm_has_sha512(void) { return 0; }

#endif
