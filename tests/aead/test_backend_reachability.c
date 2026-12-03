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

#include "aead_soft_internal.h"

#include <stdio.h>
#include <stdlib.h>

#if defined(__linux__) && (defined(__arm__) || defined(__aarch64__))
#  include <sys/auxv.h>
#  define REACH_HAVE_AUXV 1
#else
#  define REACH_HAVE_AUXV 0
#endif

/*
 * How aead_cpu_supports() decides availability for one backend.  Three states,
 * because a single "required mask" cannot express all of them: a zero mask
 * would mean both "needs nothing" (SOFT) and "does not consult CPU bits at
 * all" (MIPS64), and those two must behave differently.
 */
typedef enum backend_gate {
    BACKEND_GATE_NO_BITS = 0, /* always available: SOFT                     */
    BACKEND_GATE_MASK,        /* available iff (features & mask) == mask    */
    BACKEND_GATE_TABLE        /* available iff the table is compiled in     */
} backend_gate;

typedef struct {
    aead_backend id;
    backend_gate gate;
    uint32_t mask;            /* meaningful only for BACKEND_GATE_MASK      */
} backend_rule;

/*
 * The backends this test sweeps, and the exact rule aead_cpu_supports() uses
 * for each.  MIRROR of that function: a change to any gate must be made in
 * both places (tmp/w498_maskcmp.py checks the masks mechanically).
 *
 * AESNI/AVX2/VAES/AVX512/GFNI are absent from ARM builds and NEON from x86
 * builds, so aead_backend_compiled() reports 0 there; listing every id costs
 * nothing because the loops skip whatever this build does not contain.
 */
static const backend_rule kBackends[] = {
    { AEAD_BACKEND_SOFT,      BACKEND_GATE_NO_BITS, 0u },
    { AEAD_BACKEND_AESNI,     BACKEND_GATE_MASK,
      AEAD_CPU_AESNI | AEAD_CPU_PCLMUL | AEAD_CPU_SSE41 },
    { AEAD_BACKEND_AVX2,      BACKEND_GATE_MASK,
      AEAD_CPU_AVX2 | AEAD_CPU_AESNI | AEAD_CPU_PCLMUL },
    { AEAD_BACKEND_VAES,      BACKEND_GATE_MASK,
      AEAD_CPU_AVX2 | AEAD_CPU_VAES | AEAD_CPU_AESNI | AEAD_CPU_PCLMUL },
    { AEAD_BACKEND_AVX512,    BACKEND_GATE_MASK,
      AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL | AEAD_CPU_AVX512BW |
      AEAD_CPU_VAES | AEAD_CPU_VPCLMUL },
    { AEAD_BACKEND_GFNI,      BACKEND_GATE_MASK,
      AEAD_CPU_GFNI | AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL |
      AEAD_CPU_AVX512BW | AEAD_CPU_VAES | AEAD_CPU_VPCLMUL },
    /* The arm-ce table publishes AES, PMULL GHASH and the SHA kernels, so its
     * gate needs all three bits.  Requiring NEON alone would flag a NEON-only
     * core (cortex-a15) as a false positive. */
    { AEAD_BACKEND_NEON,      BACKEND_GATE_MASK,
      AEAD_CPU_NEON | AEAD_CPU_ARM_AES | AEAD_CPU_ARM_PMULL },
    /* RISC-V publishes Zkne/Zknd (scalar crypto) kernels, not RVV kernels, and
     * Linux has no HWCAP bit for Zkn, so the library gates it on table presence
     * and lets riscv64.c probe the instructions itself. */
    { AEAD_BACKEND_RISCV64,   BACKEND_GATE_TABLE, 0u },
    { AEAD_BACKEND_PPC64LE,   BACKEND_GATE_MASK,
      AEAD_CPU_PPC_VSX | AEAD_CPU_PPC_CRYPTO },
    /* s390x publishes CPACF (facility 17) kernels, which are independent of the
     * vector (VX) facility, so VX is not a valid gate either. */
    { AEAD_BACKEND_S390X,     BACKEND_GATE_TABLE, 0u },
    /* MIPS64 needs no CPU bit; aead_cpu.c gates it on table presence. */
    { AEAD_BACKEND_MIPS64,    BACKEND_GATE_TABLE, 0u },
    /* LoongArch64 publishes portable scalar kernels only (no LSX/LASX), so the
     * table is gated on presence rather than on the vector extension. */
    { AEAD_BACKEND_LOONGARCH, BACKEND_GATE_TABLE, 0u }
};

/* Expected value of aead_backend_available() for one rule. */
static int backend_available_expected(const backend_rule *r, uint32_t features)
{
    switch (r->gate) {
    case BACKEND_GATE_NO_BITS:
        return 1;
    case BACKEND_GATE_MASK:
        return (features & r->mask) == r->mask ? 1 : 0;
    case BACKEND_GATE_TABLE:
        return aead_backend_compiled(r->id);
    }
    return -1; /* unreachable: keeps the switch exhaustive for -Wswitch */
}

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

/*
 * The AEAD_FORCE_BACKEND hook resolves the name through aead_backend_from_name(),
 * refuses it when aead_cpu_supports() or the table check fails, and reports the
 * verdict through aead_cpu_env_status().  None of that had an observer before
 * this test: aead_backend_available() short-circuits SOFT to 1 and never
 * consults the gate, so a wrong gate inside the hook was invisible.
 *
 * The expected outcome is derived here from the PUBLIC queries only, never by
 * repeating the hook's control flow: parse the name, then ask compiled() and
 * available().  A test that merely restated "status is OK or UNAVAILABLE"
 * accepted every broken hook (verified: three injected defects all passed).
 *
 * Three outcomes exist, not two: "auto" is a documented no-op that must leave
 * both the latch and the error slot untouched, so it cannot be folded into the
 * refusal branch without making a rejected name indistinguishable from an
 * explicitly unpinned run.
 *
 * The hook reads the environment once, at first aead_cpu_init(), and any later
 * aead_backend_force() overwrites the latched value, so this test must run
 * BEFORE every test that forces a backend.  The order in this file is that
 * contract.
 */
AEAD_TEST(backend_reachability_env_hook_contract)
{
    const char *raw = getenv("AEAD_FORCE_BACKEND");
    aead_status env_st;
    aead_backend named = AEAD_BACKEND_AUTO;
    aead_status parsed;
    int usable;

    AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_init(), (uint64_t)AEAD_OK);
    env_st = aead_cpu_env_status();

    if (raw == NULL || raw[0] == '\0') {
        /* Absent: nothing was forced and nothing was refused. */
        AEAD_CHECK_EQ_U64((uint64_t)env_st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_forced_get(),
                          (uint64_t)AEAD_BACKEND_AUTO);
        return;
    }

    parsed = aead_backend_from_name(raw, &named);

    if (parsed == AEAD_OK && named == AEAD_BACKEND_AUTO) {
        /*
         * "auto" is an explicit no-op, not a refusal: the hook returns before
         * reaching the gate, so nothing latches and no error is recorded.  An
         * absent variable and an "auto" variable must both mean "no pin", and
         * only this branch distinguishes them from a rejected name.
         */
        AEAD_CHECK_EQ_U64((uint64_t)env_st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_forced_get(),
                          (uint64_t)AEAD_BACKEND_AUTO);
        return;
    }

    usable = (parsed == AEAD_OK) &&
             aead_backend_compiled(named) &&
             aead_backend_available(named);

    if (usable) {
        /* Resolves and this build+CPU can run it: accept and latch it. */
        AEAD_CHECK_EQ_U64((uint64_t)env_st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_forced_get(), (uint64_t)named);
    } else {
        /*
         * Unparseable, uncompiled or unusable: refuse with exactly
         * AEAD_ERR_BACKEND_UNAVAILABLE and latch nothing.  A silent fallback
         * to SOFT would make a "force the portable path" run indistinguishable
         * from a run with no variable set.
         */
        AEAD_CHECK_EQ_U64((uint64_t)env_st,
                          (uint64_t)AEAD_ERR_BACKEND_UNAVAILABLE);
        AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_forced_get(),
                          (uint64_t)AEAD_BACKEND_AUTO);
    }
}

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
        const backend_rule *r = &kBackends[i];
        aead_backend be = r->id;
        int compiled = aead_backend_compiled(be);
        int expected = backend_available_expected(r, f);
        int avail = aead_backend_available(be);

        /*
         * aead_backend_available() answers "can this CPU run the backend",
         * independent of what this build contains (aead_cpu.h), so it must
         * agree with the exact rule aead_cpu_supports() applies.  Two traps
         * this guards against:
         *   - a single headline feature bit is a weaker predicate than the
         *     real gate (AVX-512F alone cannot run the AVX-512 backend);
         *   - a zero mask is ambiguous: SOFT needs no bits (always available)
         *     while MIPS64 consults the compiled table instead of any bit, so
         *     both cannot be expressed as "mask == 0 means anything goes".
         *
         * This assertion says nothing about `compiled`, which is the other,
         * independent question handled separately below.
         */
        if (avail != expected) {
            fprintf(stderr,
                    "reachability: %s avail=%d expected=%d (gate=%d mask=0x%08x)\n",
                    aead_backend_name(be), avail, expected, (int)r->gate,
                    (unsigned)r->mask);
        }
        AEAD_CHECK_MSG(avail == expected,
                       "aead_backend_available() disagrees with the rule "
                       "aead_cpu_supports() applies to this backend");
        if (compiled && expected) {
            /* The only defect case: the binary has the table and the rule says
             * the CPU can run it, so a context must really be able to use it. */
            AEAD_CHECK_MSG(avail,
                           "compiled backend reported unavailable although the "
                           "CPU has the features");
        }
    }
}

AEAD_TEST(backend_reachability_force_is_honest)
{
    size_t i;

    AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_init(), (uint64_t)AEAD_OK);

    for (i = 0u; i < sizeof(kBackends) / sizeof(kBackends[0]); i++) {
        aead_backend be = kBackends[i].id;
        aead_status st;

        if (be == AEAD_BACKEND_SOFT) {
            continue;
        }
        st = aead_backend_force(be);
        if (st == AEAD_OK) {
            /* Accepted: the dispatcher must really report that backend.  An
             * accept followed by a silent fallback makes every benchmark and
             * every parity test that forces a backend meaningless. */
            AEAD_CHECK_EQ_U64((uint64_t)aead_backend_forced(), (uint64_t)be);
        } else {
            /* Refused: it must be refused because the CPU cannot run it, not
             * for an unrelated reason. */
            AEAD_CHECK_EQ_U64((uint64_t)st,
                              (uint64_t)AEAD_ERR_BACKEND_UNAVAILABLE);
        }
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

/*
 * The AEAD_FORCE_BACKEND environment hook decides whether a named backend is
 * honoured by calling aead_cpu_supports() *and* checking the table, and it
 * reports its verdict through aead_cpu_env_status().  Nothing exercised either
 * half before this test: aead_backend_available() short-circuits SOFT to 1 and
 * never consults the gate, so a wrong SOFT rule inside the gate was invisible
 * (verified with an injected `return 0;` that every other check accepted).
 *
 * The hook reads the environment once, at first aead_cpu_init(), so this test
 * can only observe it when the harness process was started with the variable
 * set.  It must therefore run BEFORE any test that calls aead_backend_force(),
 * because that call overwrites the latched value; the registration order in
 * this file is the contract.
 */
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

/*
 * The AEAD_FORCE_BACKEND environment hook decides whether a named backend is
 * honoured by calling aead_cpu_supports() *and* checking the table, and it
 * reports its verdict through aead_cpu_env_status().  Nothing exercised either
 * half before this test: aead_backend_available() short-circuits SOFT to 1 and
 * never consults the gate, so a wrong SOFT rule inside the gate was invisible
 * (verified with an injected `return 0;` that every other check accepted).
 *
 * The hook reads the environment once, at first aead_cpu_init(), so this test
 * can only observe it when the harness process was started with the variable
 * set.  When it is absent the assertions below describe the "absent" contract.
 */
