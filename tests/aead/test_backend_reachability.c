/*
 * test_backend_reachability.c -- every backend this build ships must be
 * reachable, and a forced selection must never silently degrade.
 *
 * Why this test exists (discover D-2026-10-23-142): the ARM32 SHA-1/SHA-256 CE
 * kernels were compiled, correct, and *unreachable*, because the capability
 * query they depend on was itself compiled out by a CMake filename match that
 * missed it.  Every existing test passed both before and after the fix, because
 * the portable path produced the right bytes either way.  Nothing in the suite
 * could see "compiled but never selected".
 *
 * The check is about REACHABILITY, not performance:
 *   1. on ARM, the library's feature word must agree with an INDEPENDENT auxv
 *      read done here -- using aead_cpu_features() as its own oracle would make
 *      the test unable to detect the very bug it exists for (a mutation that
 *      clears a feature bit would simply shrink the expectation too)
 *   2. a backend with a table in this binary, on a CPU that has the features,
 *      must report aead_backend_available() == 1
 *   3. aead_backend_force() must either be honoured or refused -- never accepted
 *      and then silently served by a different backend
 *   4. the dispatcher's chosen backend must itself be available and compiled
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"

#include "aead/aead.h"
#include "aead/aead_cpu.h"

#if defined(__linux__) && (defined(__arm__) || defined(__aarch64__))
#  include <sys/auxv.h>
#  define REACH_HAVE_AUXV 1
#else
#  define REACH_HAVE_AUXV 0
#endif

typedef struct {
    aead_backend id;
    const char *name;
    uint32_t need;
} backend_req;

static const backend_req kBackends[] = {
    { AEAD_BACKEND_SOFT,   "soft",   0u },
    { AEAD_BACKEND_AESNI,  "aesni",  AEAD_CPU_AESNI },
    { AEAD_BACKEND_AVX2,   "avx2",   AEAD_CPU_AVX2 },
    { AEAD_BACKEND_VAES,   "vaes",   AEAD_CPU_VAES },
    { AEAD_BACKEND_AVX512, "avx512", AEAD_CPU_AVX512F },
    { AEAD_BACKEND_GFNI,   "gfni",   AEAD_CPU_GFNI },
    /* The arm-ce table publishes AES, PMULL GHASH and the SHA kernels, so its
     * gate needs all three bits.  Requiring NEON alone would flag a NEON-only
     * core (cortex-a15) as a false positive. */
    { AEAD_BACKEND_NEON,   "arm-ce", AEAD_CPU_NEON | AEAD_CPU_ARM_AES |
                                     AEAD_CPU_ARM_PMULL }
};

#if REACH_HAVE_AUXV
/*
 * Independent re-derivation of the ARM feature bits straight from the kernel's
 * auxv.  This is deliberately a SECOND implementation of the same query: if the
 * library's detector is compiled out or reads the wrong word, the two disagree
 * and the test fails.  AArch32 keeps AES/PMULL/SHA in AT_HWCAP2, AArch64 keeps
 * them in AT_HWCAP, and getting that wrong is a real defect this catches.
 */
static uint32_t reach_arm_features_from_auxv(void)
{
    unsigned long h1 = getauxval((unsigned long)AT_HWCAP);
    uint32_t f = 0u;

#  if defined(__aarch64__)
    if ((h1 & (1ul << 1)) != 0ul)  f |= AEAD_CPU_NEON;      /* ASIMD */
    if ((h1 & (1ul << 3)) != 0ul)  f |= AEAD_CPU_ARM_AES;   /* AES */
    if ((h1 & (1ul << 4)) != 0ul)  f |= AEAD_CPU_ARM_PMULL; /* PMULL */
    if ((h1 & (1ul << 6)) != 0ul)  f |= AEAD_CPU_ARM_SHA2;  /* SHA2 */
#  else
    {
        unsigned long h2 = getauxval((unsigned long)AT_HWCAP2);

        if ((h1 & (1ul << 12)) != 0ul) f |= AEAD_CPU_NEON;      /* NEON */
        if ((h2 & (1ul << 0)) != 0ul)  f |= AEAD_CPU_ARM_AES;   /* AES */
        if ((h2 & (1ul << 1)) != 0ul)  f |= AEAD_CPU_ARM_PMULL; /* PMULL */
        if ((h2 & (1ul << 3)) != 0ul)  f |= AEAD_CPU_ARM_SHA2;  /* SHA2 */
    }
#  endif
    return f;
}
#endif

AEAD_TEST(backend_reachability_features_match_auxv)
{
#if REACH_HAVE_AUXV
    uint32_t lib, own;

    AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_init(), (uint64_t)AEAD_OK);
    lib = aead_cpu_features();
    own = reach_arm_features_from_auxv();

    /* Compare only the ARM bits: the library may legitimately add feature bits
     * from other sources, but these four must agree exactly. */
    AEAD_CHECK_EQ_U64((uint64_t)(lib & (AEAD_CPU_NEON | AEAD_CPU_ARM_AES |
                                       AEAD_CPU_ARM_PMULL |
                                       AEAD_CPU_ARM_SHA2)),
                      (uint64_t)own);
#endif
}

AEAD_TEST(backend_reachability_available)
{
    uint32_t f;
    size_t i;

    AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_init(), (uint64_t)AEAD_OK);
    f = aead_cpu_features();

    for (i = 0u; i < sizeof(kBackends) / sizeof(kBackends[0]); i++) {
        int compiled = aead_backend_compiled(kBackends[i].id);
        int cpu_can = (kBackends[i].need == 0u) ||
                      ((f & kBackends[i].need) == kBackends[i].need);
        int avail = aead_backend_available(kBackends[i].id);

        if (compiled && cpu_can) {
            /* The only defect case: the binary has the table and the CPU has
             * the features, so the query must not say no. */
            AEAD_CHECK_MSG(avail,
                           "compiled backend reported unavailable although the "
                           "CPU has the features");
        } else {
            AEAD_CHECK_EQ_U64((uint64_t)avail, 0u);
        }
    }
}

AEAD_TEST(backend_reachability_force_is_honest)
{
    size_t i;

    AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_init(), (uint64_t)AEAD_OK);

    for (i = 0u; i < sizeof(kBackends) / sizeof(kBackends[0]); i++) {
        aead_status st;

        if (kBackends[i].id == AEAD_BACKEND_SOFT) {
            continue;
        }
        st = aead_backend_force(kBackends[i].id);
        if (st == AEAD_OK) {
            /* Accepted: the dispatcher must really report that backend.  An
             * accept followed by a silent fallback makes every benchmark and
             * every parity test that forces a backend meaningless. */
            AEAD_CHECK_EQ_U64((uint64_t)aead_backend_forced(),
                              (uint64_t)kBackends[i].id);
        } else {
            /* Refused: it must be refused because the CPU cannot run it, not
             * for an unrelated reason. */
            AEAD_CHECK_EQ_U64((uint64_t)st,
                              (uint64_t)AEAD_ERR_BACKEND_UNAVAILABLE);
        }
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

AEAD_TEST(backend_reachability_best_is_usable)
{
    aead_backend best;

    AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_init(), (uint64_t)AEAD_OK);
    (void)aead_backend_force(AEAD_BACKEND_AUTO);

    best = aead_backend_best();
    AEAD_CHECK(best != AEAD_BACKEND_AUTO);
    AEAD_CHECK_EQ_U64((uint64_t)aead_backend_available(best), 1u);
    AEAD_CHECK_EQ_U64((uint64_t)aead_backend_compiled(best), 1u);
}
