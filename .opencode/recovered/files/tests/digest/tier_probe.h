/*
 * tier_probe.h -- shared tier -> (implementation, algorithm, ISA) mapping for
 * the digest tests.
 *
 * Two tests need exactly the same knowledge:
 *   - test_digest_dispatch.c's digest_gate_matches_cpu, which asks whether the
 *     dispatcher's choice agrees with the CPU;
 *   - test_digest_kat.c's digest_kat_forced_backend, which asks whether the
 *     kernel a forced tier selects actually computes the right digest.
 *
 * Keeping one copy matters: the s390x SHA-256/SHA-512 split was already lost
 * once when the gate tracked a single hard-coded function code (discover
 * D-287), and a second copy of that table would let the two answers drift.
 */
#ifndef AEAD_TESTS_DIGEST_TIER_PROBE_H
#define AEAD_TESTS_DIGEST_TIER_PROBE_H

#include <string.h>

#include <aead/aead_cpu.h>
#include <aead/aead_digest.h>

#include "aead_digest_internal.h"

#if defined(AEAD_ARCH_S390X) || defined(AEAD_ARCH_RISCV64)
/* AEAD_S390X_CAP_KIMD_SHA256 / aead_s390x_cpacf_caps() and the AEAD_RV_ZK*
 * feature bits / aead_riscv_zkn_available() live in the SP4 internal header,
 * which is only present when the sp4 tree is built. */
#  include "aead_sp4_internal.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct aead_tier_expect {
    unsigned impl;        /* AEAD_DIGEST_IMPL_* the tier names */
    aead_digest_alg alg;  /* algorithm whose ISA bit gates that tier */
    int isa_present;      /* the CPU can execute the tier's kernels */
    int auto_by_contract; /* tier is supposed to win auto when ISA present */
} aead_tier_expect;

/* Returns 0 and fills *out for a known tier, -1 for an unknown name, and 1 for
 * a NULL/empty name (nothing to check). */
static inline int aead_tier_expect_lookup(const char *tier,
                                          aead_tier_expect *out)
{
    unsigned impl;
    aead_digest_alg alg;
    int auto_by_contract;
    int isa_present = 0;

    if (tier == NULL || tier[0] == '\0') {
        return 1;
    }

    /*
     * Each tier serves a specific algorithm family; asking the wrong one makes
     * pick_impl() fall through to auto and the probe would measure nothing.
     * `auto_by_contract` records whether the tier is supposed to win
     * auto-selection when its ISA is present.  Three tiers are deliberately
     * excluded from auto even on capable hardware:
     *   avx512      -- measured slower than BMI for SHA-3 (see digest_api.c)
     *   ppc-sha     -- its single-stream entry does 4x redundant work
     *   blake2-avx2 -- measured 11.3-18.0% slower than portable for BLAKE2b
     *                  and it turns perf-floor-gate.sh from PASS into FAIL
     * For those the only dispatch assertion is the safety one: never active
     * without the ISA.  The tiers are still listed here so that a request for
     * one is validated rather than rejected as an unknown name -- that
     * rejection was audit finding R-2/R-3.
     */
    if (strcmp(tier, "shani") == 0) {
        impl = AEAD_DIGEST_IMPL_SHANI;
        alg = AEAD_DIGEST_SHA256;
        auto_by_contract = 1;
    } else if (strcmp(tier, "avx2") == 0) {
        impl = AEAD_DIGEST_IMPL_AVX2;
        alg = AEAD_DIGEST_SHA512;
        auto_by_contract = 1;
    } else if (strcmp(tier, "blake2-avx2") == 0) {
        impl = AEAD_DIGEST_IMPL_BLAKE2_AVX2;
        alg = AEAD_DIGEST_BLAKE2B;
        auto_by_contract = 0;
    } else if (strcmp(tier, "avx512") == 0) {
        impl = AEAD_DIGEST_IMPL_AVX512;
        alg = AEAD_DIGEST_SHA3_256;
        auto_by_contract = 0;
    } else if (strcmp(tier, "bmi") == 0) {
        impl = AEAD_DIGEST_IMPL_BMI;
        alg = AEAD_DIGEST_SHA3_256;
        auto_by_contract = 1;
    } else if (strcmp(tier, "md5-avx2") == 0) {
        impl = AEAD_DIGEST_IMPL_MD5_AVX2;
        alg = AEAD_DIGEST_MD5;
        auto_by_contract = 1;
    } else if (strcmp(tier, "ppc-sha") == 0) {
        impl = AEAD_DIGEST_IMPL_PPC_SHA;
        alg = AEAD_DIGEST_SHA256;
        auto_by_contract = 0;
    } else if (strcmp(tier, "s390x-kimd") == 0) {
        impl = AEAD_DIGEST_IMPL_S390X_KIMD;
        alg = AEAD_DIGEST_SHA256;
        auto_by_contract = 1;
    } else if (strcmp(tier, "s390x-kimd-sha512") == 0) {
        /* Same tier id, different function code.  The gate for SHA-512 is a
         * separate bit, so it needs its own round trip: asserting the SHA-256
         * node says nothing about whether fc=3 was wired (discover D-287). */
        impl = AEAD_DIGEST_IMPL_S390X_KIMD;
        alg = AEAD_DIGEST_SHA512;
        auto_by_contract = 1;
    } else if (strcmp(tier, "riscv-zkn") == 0) {
        impl = AEAD_DIGEST_IMPL_RISCV_ZKN;
        alg = AEAD_DIGEST_SHA256;
        auto_by_contract = 1;
    } else if (strcmp(tier, "riscv-zkn-sha512") == 0) {
        /* Same tier, the other Zknh opcode group.  Separate entry for the same
         * reason as s390x-kimd-sha512: one family's gate says nothing about
         * the other's wiring. */
        impl = AEAD_DIGEST_IMPL_RISCV_ZKN;
        alg = AEAD_DIGEST_SHA512;
        auto_by_contract = 1;
    } else {
        return -1;
    }

    switch (impl) {
    case AEAD_DIGEST_IMPL_SHANI:
        isa_present = aead_cpu_has(AEAD_CPU_SHA) != 0;
        break;
    case AEAD_DIGEST_IMPL_AVX2:
    case AEAD_DIGEST_IMPL_MD5_AVX2:
    case AEAD_DIGEST_IMPL_BLAKE2_AVX2:
        isa_present = aead_cpu_has(AEAD_CPU_AVX2) != 0;
        break;
    case AEAD_DIGEST_IMPL_AVX512:
        isa_present =
            aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL
                         | AEAD_CPU_AVX512BW) != 0;
        break;
    case AEAD_DIGEST_IMPL_BMI:
        isa_present = aead_cpu_has(AEAD_CPU_BMI) != 0;
        break;
    case AEAD_DIGEST_IMPL_PPC_SHA:
        isa_present = aead_cpu_has(AEAD_CPU_PPC_CRYPTO) != 0;
        break;
#if defined(AEAD_ARCH_S390X)
    case AEAD_DIGEST_IMPL_S390X_KIMD:
        /* The gate must track the function code of the algorithm under test,
         * not a single hard-coded code: asserting SHA-512's gate against the
         * SHA-256 bit would pass on a machine that advertises only one. */
        isa_present = (aead_s390x_cpacf_caps()
                       & ((alg == AEAD_DIGEST_SHA256)
                              ? AEAD_S390X_CAP_KIMD_SHA256
                              : AEAD_S390X_CAP_KIMD_SHA512)) != 0;
        break;
#endif
#if defined(AEAD_ARCH_RISCV64)
    case AEAD_DIGEST_IMPL_RISCV_ZKN:
        isa_present = ((unsigned)aead_riscv_zkn_available()
                       & AEAD_RV_ZKNH) != 0u;
        break;
#endif
    default:
        isa_present = 0;
        break;
    }

    out->impl = impl;
    out->alg = alg;
    out->isa_present = isa_present;
    out->auto_by_contract = auto_by_contract;
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* AEAD_TESTS_DIGEST_TIER_PROBE_H */

