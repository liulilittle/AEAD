/*
 * digest_api.c -- generic digest/XOF dispatch, metadata and streaming state
 * machines.
 *
 * One 512-byte context carries every supported algorithm.  The implementation
 * id is chosen once at init(), gated by aead_cpu_has(), and stored in the
 * private header; update/final never execute an instruction the CPU lacks.
 * AEAD_DIGEST_BACKEND=soft|shani|avx2|avx512 pins the choice for testing.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_digest_internal.h"
#include "../core/aead_atomic.h"
#include "../core/aead_ascon_internal.h"

#include <aead/aead_cpu.h>

/*
 * SP4 (PowerPC64LE / s390x / RISC-V) SHA-256 kernels.  Only the declarations
 * and the feature-bit constants are needed here: the kernels themselves are
 * compiled with their own ISA flags, so this translation unit must not be
 * built for VSX / CPACF / Zkn.  Same arrangement as src/sp4/sp4_ops.c.
 */
#if defined(AEAD_ARCH_PPC64LE) || defined(AEAD_ARCH_S390X) \
    || defined(AEAD_ARCH_RISCV64)
#  include "../sp4/aead_sp4_internal.h"
#endif

#if defined(AEAD_ARCH_X86_64)
#  include "../x86/aead_x86_digest_internal.h"
#endif
#if defined(AEAD_ARCH_ARM64)
#  include "../arm/aead_arm_digest_internal.h"
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
















































































static int aead_digest_impl_supported(aead_digest_alg alg, unsigned impl)
{
    if (impl == AEAD_DIGEST_IMPL_SOFT) {
        return 1;
    }
#if defined(AEAD_ARCH_ARM64)
    if (impl == AEAD_DIGEST_IMPL_ARMCE) {
        switch (alg) {
        case AEAD_DIGEST_SHA1:
        case AEAD_DIGEST_SHA224:
        case AEAD_DIGEST_SHA256:
            return aead_arm_has_sha2();
        case AEAD_DIGEST_SHA384:
        case AEAD_DIGEST_SHA512:
        case AEAD_DIGEST_SHA512_224:
        case AEAD_DIGEST_SHA512_256:
            return aead_arm_has_sha512();
        case AEAD_DIGEST_SHA3_224:
        case AEAD_DIGEST_SHA3_256:
        case AEAD_DIGEST_SHA3_384:
        case AEAD_DIGEST_SHA3_512:
        case AEAD_DIGEST_SHAKE128:
        case AEAD_DIGEST_SHAKE256:
            /* FEAT_SHA3 is a separate HWCAP bit from FEAT_SHA256/512, and a
             * CPU may advertise one without the other, so it needs its own
             * probe rather than reusing has_sha2(). */
            return aead_arm_sha3_available();
        case AEAD_DIGEST_SM3:
            /* FEAT_SM4, not FEAT_SHA3: vsm3* is its own extension. */
            return aead_arm_sm3_available();
        default:
            /* MD5/BLAKE2/Ascon have no ARMv8 crypto extension at all. */
            return 0;
        }
    }
#endif
#if defined(AEAD_ARCH_X86_64)
    if (impl == AEAD_DIGEST_IMPL_SHANI) {
        if (alg != AEAD_DIGEST_SHA1 && alg != AEAD_DIGEST_SHA224
            && alg != AEAD_DIGEST_SHA256) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_SHA) != 0;
    }
    if (impl == AEAD_DIGEST_IMPL_AVX2) {
        switch (alg) {
        case AEAD_DIGEST_SHA384:
        case AEAD_DIGEST_SHA512:
        case AEAD_DIGEST_SHA512_224:
        case AEAD_DIGEST_SHA512_256:
            /* sha512_avx2.c is compiled -mbmi -mbmi2: it uses ANDN (BMI1)
             * and RORX (BMI2).  Require the whole set so a CPU that has
             * AVX2 but not BMI2 falls back to the portable kernel instead of
             * trapping on the first block. */
            return aead_cpu_has(AEAD_CPU_AVX2 | AEAD_CPU_BMI
                                | AEAD_CPU_BMI2) != 0;
        default:
            return 0;
        }
    }
    if (impl == AEAD_DIGEST_IMPL_BLAKE2_AVX2) {
        /* blake2_avx2.c is compiled -mavx2 and uses only AVX2 (no BMI). */
        if (alg != AEAD_DIGEST_BLAKE2B && alg != AEAD_DIGEST_BLAKE2S) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_AVX2) != 0;
    }
    if (impl == AEAD_DIGEST_IMPL_MD5_AVX2) {
        /* md5_avx2.c is compiled -mavx2.  The single-stream kernel it selects
         * is scalar (MD5's rounds are a serial chain), but it is built in the
         * AVX2 translation unit alongside the x4/x8 vector kernels, so it is
         * gated on AVX2 exactly like they are: a host without AVX2 must take
         * the portable kernel rather than a tier that only exists for that
         * build. */
        if (alg != AEAD_DIGEST_MD5) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_AVX2) != 0;
    }
    if (impl == AEAD_DIGEST_IMPL_AVX512) {
        if (alg != AEAD_DIGEST_SHA3_224 && alg != AEAD_DIGEST_SHA3_256
            && alg != AEAD_DIGEST_SHA3_384 && alg != AEAD_DIGEST_SHA3_512
            && alg != AEAD_DIGEST_SHAKE128 && alg != AEAD_DIGEST_SHAKE256) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL
                            | AEAD_CPU_AVX512BW) != 0;
    }
    if (impl == AEAD_DIGEST_IMPL_BMI) {
        if (alg != AEAD_DIGEST_SHA3_224 && alg != AEAD_DIGEST_SHA3_256
            && alg != AEAD_DIGEST_SHA3_384 && alg != AEAD_DIGEST_SHA3_512
            && alg != AEAD_DIGEST_SHAKE128 && alg != AEAD_DIGEST_SHAKE256) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_BMI) != 0;
    }
#elif defined(AEAD_ARCH_PPC64LE)
    /*
     * PowerPC64LE: the vshasigmaw kernel (ppc64le_sha.c) is only safe when the
     * CPU advertises HWCAP2 PPC_FEATURE2_VEC_CRYPTO.  Digest dispatch is a
     * compile-time architecture branch, NOT the backend table, so the run-time
     * check has to happen here or a CPU without vec_crypto traps (SIGILL).
     */
    if (impl == AEAD_DIGEST_IMPL_PPC_SHA) {
        /* SHA-256 only.  SHA-224 uses the same compression function with a
         * different IV and would very likely work, but it is not covered by a
         * test, and advertising a tier that was never executed is exactly the
         * kind of unverified claim this tree avoids.  SHA-224 stays portable. */
        if (alg != AEAD_DIGEST_SHA256) {
            return 0;
        }
        return aead_cpu_has(AEAD_CPU_PPC_CRYPTO) != 0;
    }
    (void)alg;
#elif defined(AEAD_ARCH_S390X)
    /*
     * s390x: KIMD reports its supported function codes through a query
     * instruction.  The kernel re-checks internally, but reporting it here
     * keeps aead_digest_best_impl() honest -- otherwise every s390x build would
     * claim "accelerated" while silently running the portable kernel.
     */
    if (impl == AEAD_DIGEST_IMPL_S390X_KIMD) {
        /*
         * KIMD function codes: 2 = SHA-256, 3 = SHA-512.  Both are queried at
         * run time (s390x_query_kimd), and the SHA-512 code is advertised
         * independently, so each family is gated on its own bit.
         *
         * SHA-384 and the truncated variants carry a different IV but the
         * SAME compression function, and KIMD takes the chaining value from
         * the parameter block -- so one function code serves all four.  They
         * are admitted because test_digest_kat covers each of them over a
         * multi-block message (digest_sha2_long_message), which is what
         * exercises the hardware compression path rather than the IV alone.
         */
        if (alg == AEAD_DIGEST_SHA256) {
            return (aead_s390x_cpacf_caps() & AEAD_S390X_CAP_KIMD_SHA256) != 0;
        }
        if (alg == AEAD_DIGEST_SHA384 || alg == AEAD_DIGEST_SHA512
            || alg == AEAD_DIGEST_SHA512_224
            || alg == AEAD_DIGEST_SHA512_256) {
            return (aead_s390x_cpacf_caps() & AEAD_S390X_CAP_KIMD_SHA512) != 0;
        }
        return 0;
    }
    (void)alg;
#elif defined(AEAD_ARCH_RISCV64)
    /*
     * RISC-V: the Zknh kernel replaces the four sigma/shift expressions of
     * SHA-256 with single instructions.  Availability is read from
     * /proc/cpuinfo's isa string, so a build targeting rv64gc (no Zkn) on a
     * CPU without it reports 0 and the tier is never selected.
     */
    if (impl == AEAD_DIGEST_IMPL_RISCV_ZKN) {
        /* SHA-256 (Zknh's sha256*) and the SHA-512 family (Zknh's sha512*).
         * One extension bit covers both -- Zknh is defined over the SHA-2
         * family -- but they are distinct opcodes, so each family is KAT-ed
         * separately.  SHA-224 stays portable for the same reason it does on
         * PPC: it shares the compression function but has no hardware KAT. */
        if (alg == AEAD_DIGEST_SHA256) {
            return ((unsigned)aead_riscv_zkn_available()
                    & AEAD_RV_ZKNH) != 0u;
        }
        if (alg == AEAD_DIGEST_SHA384 || alg == AEAD_DIGEST_SHA512
            || alg == AEAD_DIGEST_SHA512_224
            || alg == AEAD_DIGEST_SHA512_256) {
            return ((unsigned)aead_riscv_zkn_available()
                    & AEAD_RV_ZKNH) != 0u;
        }
        return 0;
    }
    (void)alg;
#else
    (void)alg;
#endif
    return 0;
}

/*
 * Auto policy: newest usable tier wins, with two measured exceptions.
 *
 * SHA-512: the x86 AVX2 kernel (sha512_avx2.c) is selected by auto.  It now
 * uses OpenSSL's round function (BMI2 rorx + BMI1 andn) with the scalar ring
 * schedule, and measures ~398 cyc/block against ~407 for the portable kernel
 * and ~290 for OpenSSL on this host (Zen 4).  It is kept because it is
 * faster than the portable kernel, not because it reaches OpenSSL;
 * AEAD_DIGEST_BACKEND=soft still exposes the portable kernel.
 *
 * The SHA-3 / SHAKE family's AVX-512 kernel stays excluded from auto, by
 * measurement.  Keccak-f[1600] is 1600 bits, so a 512-bit register holds only
 * five of its 25 lanes; rho/pi then costs five VPERMI2Q, five VPERMQ and five
 * masked blends per round, which is more work than the scalar form's constant
 * rotates.  Auto selects the BMI1 kernel (sha3_bmi.c) instead: its ANDN-based
 * chi is ~15-19% faster than the portable permutation and is within ~1.1x of
 * OpenSSL.  AEAD_DIGEST_BACKEND=avx512 still selects the AVX-512 tier, which
 * remains byte-exact (same KAT, same OpenSSL differential groups) and is the
 * right choice when several independent permutations are batched, which the
 * single-stream digest API cannot express but a future multi-buffer API could.
 */
static int aead_digest_auto_skips_avx512(aead_digest_alg alg)
{
    switch (alg) {
    case AEAD_DIGEST_SHA3_224:
    case AEAD_DIGEST_SHA3_256:
    case AEAD_DIGEST_SHA3_384:
    case AEAD_DIGEST_SHA3_512:
    case AEAD_DIGEST_SHAKE128:
    case AEAD_DIGEST_SHAKE256:
        return 1;
    default:
        return 0;
    }
}

static unsigned aead_digest_best_impl(aead_digest_alg alg)
{
    if (!aead_digest_auto_skips_avx512(alg)
        && aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_AVX512)) {
        return AEAD_DIGEST_IMPL_AVX512;
    }
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_SHANI)) {
        return AEAD_DIGEST_IMPL_SHANI;
    }
    /*
     * SHA-512: auto selects the x86 kernel (sha512_avx2.c).  It uses OpenSSL's
     * round function (BMI2 rorx + BMI1 andn) with the scalar ring schedule and
     * measures ~2% faster than the portable kernel on this host (Zen 4), so it
     * is a small real win rather than a neutral wiring-in.  It does not reach
     * OpenSSL (~1.38x); the override path still exposes the portable kernel,
     * and AEAD_DIGEST_BACKEND=soft keeps it.
     */
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_AVX2)) {
        return AEAD_DIGEST_IMPL_AVX2;
    }
    /*
     * BLAKE2: the AVX2 kernel (blake2_avx2.c) stays EXCLUDED from auto, by
     * measurement, exactly like the SHA-3 AVX-512 tier below.  It compresses
     * one block per call with the chaining value round-tripping through
     * memory, and its 4-lane G layout needs vpermq lane rotations, so it is
     * slower than the fully-unrolled portable kernel whose state stays in
     * general registers across a whole run.
     *
     * MEASURED TWICE on 2026-10-30 with bench_digest (Zen 4, 64 KiB, median
     * of 9, pinned core, three repeats each; the two repeats agreed):
     *   BLAKE2b  soft 1.848-1.900 cpb   AVX2 2.114-2.181 cpb  (11.3-18.0% slower)
     *   BLAKE2s  soft 3.116-3.228 cpb   AVX2 3.309-3.421 cpb  ( 2.5-9.8% slower)
     * Both ranges pair best-with-best and worst-with-worst, so they bound the
     * measurement spread rather than cherry-picking one run.
     *
     * A frequency-normalised kernel A/B (a dependent add chain after every
     * measurement, so the result is core cycles rather than TSC) was also
     * tried.  It is deliberately NOT cited here: run twice on the same tree it
     * came out +9.8% and -15.0%, i.e. the sign flipped, so it does not support
     * any conclusion in either direction.  The gate numbers below do.
     *
     * And the project's own acceptance gate agrees:
     *   scripts/perf-floor-gate.sh --primitives blake2b
     *     AEAD_DIGEST_BACKEND=soft  cpb=1.917449 ratio=1.0365 PASS
     *     auto (this tier selected)  cpb=2.187100 ratio=1.1822 FAIL
     * That 1.1822 is the number below, which is why this tier must not be
     * auto-selected: turning it on breaks the gate.
     *
     * The bulk entry points (aead_blake2b_compress_bulk_avx2 and friends) DO
     * exist and ARE wired -- but "a bulk entry point exists" is not the same
     * claim as "the bulk entry point is faster".  b2b_block() still indexes the
     * sigma table at run time (`b2_sigma[r % 10]`, then `block + 8u*s[6]`),
     * which blocks unrolling and constant folding; blake2_soft.c's own header
     * says that run-time indexing is exactly what made BLAKE2s 1.6x slower than
     * OpenSSL before it was inlined.  So the AVX2 file pays both costs: the
     * vector form AND the un-inlined schedule.
     *
     * RE-CHECKED 2026-11-02 (SP99, build/BLAKE2-AVX2-RECHECK.md).  The obvious
     * fix -- unroll the round loop so b2_sigma[] folds to constants -- was
     * implemented and measured: movzbl dropped 74 -> 0, but vpinsrq rose
     * 19 -> 108 and the bulk kernel grew 218 -> 667 instructions, because the
     * 8 scalar inserts per _mm256_set_epi64x are re-emitted every round instead
     * of being shared by the loop.  BLAKE2b was unchanged and BLAKE2s 3-5%
     * slower, so the change was reverted.  Eliminating vpinsrq with vpermq
     * needs each message quad to span few 4-word groups; of the 48 quads only
     * 10 do, 38 span 3-4 groups (build/sp99/b2_quads.py), so the 4-lane layout
     * cannot express this cheaply.  Cross-process and in-process measurements
     * (with the A/B order alternated, see D-291) both reproduce the original
     * 13% deficit, so the decision below stands on re-verified evidence.
     *
     * MEASURED 2026-11-02 (SP105, build/SP105-BLAKE2-AVX512.md): an AVX-512VL
     * kernel was written and is byte-exact with this scalar kernel, and it is
     * 20-25% SLOWER (same process, TSC, alternating order, median of 41 paired
     * ratios: shipped/avx512 = 0.80).  It replaces the four-loads-plus-three-
     * inserts message build with a single vpermt2q and the shift pairs with
     * vprorq, cutting a block from 1820 to 523 instructions -- and still loses.
     * The decisive number is the floor: with the message fetch stubbed out to




















     * of perf-floor-gate.sh alone: it normalises against the host's OpenSSL, so
     * on a loaded host the reference slows down too and the ratio can land
     * under the 1.1x threshold even with the slow tier enabled (measured:
     * ratio 1.1902 FAIL on a quiet run, 1.0849 PASS on a loaded one, same
     * mutation).  The durable guard is the correctness phase -- specifically
     * digest_blake2_tier_selection, which asserts that auto picks SOFT on an
     * AVX2 host -- plus digest_backend_name_round_trip, which is what actually
     * catches the tier name becoming unrecognisable (digest_gate_blake2-avx2
     * does NOT: rename the tier and it still reports "[OK] ... -> soft", so it
     * proves the env override is accepted but not that the name resolves).
     * Those are deterministic and do not depend on load.
     */
    /*
     * MD5: the x86 AVX2 tier (md5_avx2.c) is selected by auto.  Its
     * single-stream kernel keeps the chaining value in registers for the whole
     * run and reads the message schedule as folded memory operands, which
     * removes the portable kernel's per-block state round trip and its
     * per-block stack wipe; the rounds themselves stay scalar because MD5 is
     * a serial add/rotate/add chain that SIMD cannot shorten (the x4/x8 vector
     * kernels in the same file need an independent-message batch API this tree
     * does not expose).  Measured on this host (Zen 4, taskset -c 2, TSC,
     * min-of-9, kernel entry point) below the SHA-512 tier.
     */
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_MD5_AVX2)) {
        return AEAD_DIGEST_IMPL_MD5_AVX2;
    }
    /*
     * SHA-3 / SHAKE: the BMI1 kernel (sha3_bmi.c) uses ANDN for the chi step
     * and measures faster than the portable permutation on every BMI-capable
     * host tried; the AVX-512 kernel stays excluded from auto (see the note
     * above) and is still reachable through AEAD_DIGEST_BACKEND=avx512.
     */
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_BMI)) {
        return AEAD_DIGEST_IMPL_BMI;
    }
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_ARMCE)) {
        return AEAD_DIGEST_IMPL_ARMCE;
    }
    /*
     * SP4 tiers.  Performance on real hardware is UNMEASURED from this
     * environment (qemu-user does not model the pipeline), so each one is
     * selected on the strength of what the kernel actually does.
     *
     * MEASURED UNDER qemu-s390x (2026-11-02), i.e. the one place it CAN be
     * measured, and the answer is that the emulator is slower on KIMD:
     *   4 x 1 MiB SHA-512   KIMD 262 ms   portable 172 ms
     * That is a property of qemu, which implements CPACF with a helper
     * function per instruction and no pipeline or overlap, NOT evidence about
     * z13/z14/z15 hardware where KIMD is a dedicated engine.  It is recorded
     * here so nobody later reads the emulator number as a real regression.
     * The selection still rests on instruction count, and the gate on the
     * CPACF query, not on a qemu timing (build/sp98/sha512_bench.log).
     *
     * s390x KIMD: the kernel is a single `kimd` instruction per call over the
     * whole buffer, which is the hardware's own SHA engine.  Selecting it
     * cannot be a pessimisation on the target.  Auto-selected.
     *
     * ppc64le vshasigmaw: NOT auto-selected, deliberately.  The only
     * single-stream entry point (aead_ppc_sha256_compress) replicates the one
     * block into all four lanes and then keeps lane 0 (ppc64le_sha.c:333-345),
     * i.e. it does four times the work for one result, and the file's own
     * header says "it does not make one stream faster - the win is in the
     * four-buffer form, which is why the digest layer is deliberately NOT
     * rewired to it".  Auto-selecting it would make SHA-256 slower on every
     * POWER8+ machine.  It stays reachable through
     * AEAD_DIGEST_BACKEND=ppc-sha for the ISA evidence and for a future
     * batch API; see build/SHA256-DISPATCH.md.
     */
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_S390X_KIMD)) {
        return AEAD_DIGEST_IMPL_S390X_KIMD;
    }
    /*
     * RISC-V Zknh (SHA-2, both the sha256* and sha512* opcodes): auto-selected.
     * Unlike the ppc64le tier this kernel does one stream's work for one
     * stream's result -- the sigma/sum chains become single instructions and
     * nothing is replicated across lanes -- so it cannot be a pessimisation the
     * way the four-lane vshasigmaw single-stream entry point is.  Performance
     * on real hardware is UNMEASURED from this environment (qemu-user does not
     * model the pipeline); the selection rests on the instruction count, not a
     * timing.
     */
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_RISCV_ZKN)) {
        return AEAD_DIGEST_IMPL_RISCV_ZKN;
    }
    return AEAD_DIGEST_IMPL_SOFT;
}

/*
 * The override is resolved once per process.  Resolving it per call would put
 * getenv() (a linear scan of environ) on the one-shot path.
 *
 * Two variables are honoured, in this order:
 *   AEAD_DIGEST_BACKEND  soft | shani | avx2 | avx512
 *   AEAD_FORCE_BACKEND   the library-wide name, mapped onto the digest set
 *                        (aesni -> shani, vaes -> avx2, gfni -> avx512)
 * The second is what lets the existing qemu matrix drive this layer with the
 * same environment variable it already uses.
 *
 * Both are process-start settings: read at the first digest operation.
 *
 * CONCURRENCY (discover D-2026-10-23-157).  This used to be a bare
 * "if (state == 0) { ...write... state = 1; }", which let two threads that
 * both observed state == 0 resolve simultaneously and write the three globals
 * concurrently.  The writes were non-atomic, so that is a data race in C99 even
 * though both threads compute the same values -- ThreadSanitizer reported it
 * under real contention.  The fix is the same three-state handshake used by
 * aead_cpu_init() and aead_init(): CAS elects ONE resolver, the losers wait for
 * READY, and the result is published by a release store the readers pair with
 * an acquire load.  This keeps the "resolved once" property AND makes it true.
 */
#define AEAD_OVERRIDE_UNRESOLVED 0u
#define AEAD_OVERRIDE_BUSY       1u
#define AEAD_OVERRIDE_READY      2u

static uint32_t g_override_state = AEAD_OVERRIDE_UNRESOLVED;
static int g_override_valid = 0;   /* 1 = an override was requested */
static unsigned g_override_impl = AEAD_DIGEST_IMPL_SOFT;

unsigned aead_digest_override(int *valid)
{
    if (aead_atomic_load_u32(&g_override_state) != AEAD_OVERRIDE_READY) {
        if (aead_atomic_cas_u32(&g_override_state, AEAD_OVERRIDE_UNRESOLVED,
                                AEAD_OVERRIDE_BUSY)) {
            const char *env = getenv("AEAD_DIGEST_BACKEND");
            unsigned want = AEAD_DIGEST_IMPL_SOFT;
            int known = 0;

            if (env == NULL) {
                env = getenv("AEAD_FORCE_BACKEND");
            }
            if (env != NULL) {
                if (strcmp(env, "soft") == 0) {
                    want = AEAD_DIGEST_IMPL_SOFT;
                    known = 1;
                } else if (strcmp(env, "shani") == 0
                           || strcmp(env, "aesni") == 0) {
                    want = AEAD_DIGEST_IMPL_SHANI;
                    known = 1;
                } else if (strcmp(env, "avx2") == 0
                           || strcmp(env, "vaes") == 0) {
                    want = AEAD_DIGEST_IMPL_AVX2;
                    known = 1;
                } else if (strcmp(env, "avx512") == 0
                           || strcmp(env, "gfni") == 0) {
                    want = AEAD_DIGEST_IMPL_AVX512;
                    known = 1;
                } else if (strcmp(env, "bmi") == 0) {
                    want = AEAD_DIGEST_IMPL_BMI;
                    known = 1;
                } else if (strcmp(env, "md5-avx2") == 0) {
                    want = AEAD_DIGEST_IMPL_MD5_AVX2;
                    known = 1;
                } else if (strcmp(env, "blake2-avx2") == 0) {
                    /* aead_digest_impl_name() prints this, so the parser must
                     * accept it: otherwise a caller that reads the tier name
                     * and feeds it back gets a different tier than it asked
                     * for.  ("avx2" also reaches this tier, through the
                     * alias below.) */
                    want = AEAD_DIGEST_IMPL_BLAKE2_AVX2;
                    known = 1;
                } else if (strcmp(env, "armce") == 0) {
                    /* Same reason as blake2-avx2: impl_name() emits it.  On a
                     * non-ARM host impl_supported() rejects it and the request
                     * degrades to the best safe kernel, which is the correct
                     * outcome for a tier the CPU cannot run. */
                    want = AEAD_DIGEST_IMPL_ARMCE;
                    known = 1;
                } else if (strcmp(env, "ppc-sha") == 0) {
                    want = AEAD_DIGEST_IMPL_PPC_SHA;
                    known = 1;
                } else if (strcmp(env, "s390x-kimd") == 0) {
                    want = AEAD_DIGEST_IMPL_S390X_KIMD;
                    known = 1;
                } else if (strcmp(env, "riscv-zkn") == 0) {
                    want = AEAD_DIGEST_IMPL_RISCV_ZKN;
                    known = 1;
                }
            }
            g_override_impl = want;
            g_override_valid = known;
            /* Publish: everything written above is visible to a thread that
             * observes READY through the acquire load below. */
            aead_atomic_store_u32(&g_override_state, AEAD_OVERRIDE_READY);
        } else {
            /* Another thread is resolving.  The window is two getenv() calls
             * and four strcmp()s, so a bounded spin is enough and needs no
             * lock -- the same reasoning as aead_cpu_init(). */
            while (aead_atomic_load_u32(&g_override_state)
                   != AEAD_OVERRIDE_READY) {
                /* nothing */
            }
        }
    }
    *valid = g_override_valid;
    return g_override_impl;
}

unsigned aead_digest_pick_impl(aead_digest_alg alg)
{
    int valid = 0;
    unsigned want;

    if (!aead_digest_alg_valid(alg)) {
        return AEAD_DIGEST_IMPL_SOFT;
    }
    want = aead_digest_override(&valid);
    if (valid != 0) {
        /* "avx2" names the AVX2 tier of the algorithm, not the SHA-512
         * kernel specifically: a pins BLAKE2s/BLAKE2b onto their AVX2 tier
         * (blake2_avx2.c) even though that tier carries a distinct id. */
        if (want == AEAD_DIGEST_IMPL_AVX2
            && aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_BLAKE2_AVX2)) {
            return AEAD_DIGEST_IMPL_BLAKE2_AVX2;
        }
        /* Same rule for MD5: "avx2" names the AVX2 tier of MD5, which carries
         * its own id. */
        if (want == AEAD_DIGEST_IMPL_AVX2
            && aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_MD5_AVX2)) {
            return AEAD_DIGEST_IMPL_MD5_AVX2;
        }
        if (aead_digest_impl_supported(alg, want)) {
            return want;
        }
        /* A request the CPU cannot run degrades to the best safe kernel. */
        return aead_digest_best_impl(alg);
    }
    return aead_digest_best_impl(alg);
}

const char *aead_digest_impl_name(unsigned impl)
{
    switch (impl) {
    case AEAD_DIGEST_IMPL_SOFT:   return "soft";
    case AEAD_DIGEST_IMPL_SHANI:  return "shani";
    case AEAD_DIGEST_IMPL_AVX2:   return "avx2";
    case AEAD_DIGEST_IMPL_AVX512: return "avx512";
    case AEAD_DIGEST_IMPL_BMI:    return "bmi";
    case AEAD_DIGEST_IMPL_ARMCE:  return "armce";
    case AEAD_DIGEST_IMPL_BLAKE2_AVX2: return "blake2-avx2";
    case AEAD_DIGEST_IMPL_MD5_AVX2:    return "md5-avx2";
    case AEAD_DIGEST_IMPL_PPC_SHA:     return "ppc-sha";
    case AEAD_DIGEST_IMPL_S390X_KIMD:  return "s390x-kimd";
    case AEAD_DIGEST_IMPL_RISCV_ZKN:   return "riscv-zkn";
    default:                      return "unknown";
    }
}

/* ------------------------------------------------------------------ */
/* Wipe                                                                */
/* ------------------------------------------------------------------ */

/*
 * aead_secure_zero() is a volatile byte-at-a-time loop.  For a 512-byte
 * context that is more work than compressing a block, and it is on the
 * one-shot path.  Word-sized volatile stores are equally un-elidable (each
 * store is observable) but eight times fewer.  The tail is byte-wise because
 * no digest payload length is guaranteed to be a multiple of 8.
 */
static void aead_digest_wipe(void *ptr, size_t len)
{
    volatile uint64_t *w = (volatile uint64_t *)ptr;
    volatile uint8_t *b = (volatile uint8_t *)ptr;
    size_t nwords = len / 8u;
    size_t i;

    for (i = 0u; i < nwords; i++) {
        w[i] = 0u;
    }
    for (i = nwords * 8u; i < len; i++) {
        b[i] = 0u;


































































































































    aead_sha1_compress(s, blk);
#endif
    for (i = 0u; i < 5u; i++) {
        aead_store_be32(st + 4u * i, s[i]);
    }
}

static void aead_sha256_compress_impl(unsigned impl, uint8_t *st,
                                      const uint8_t *blk)
{
    uint32_t s[8];
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        s[i] = aead_load_be32(st + 4u * i);
    }
#if defined(AEAD_ARCH_X86_64)
    if (impl == AEAD_DIGEST_IMPL_SHANI) {
        aead_sha256_shani_compress(s, blk);
    } else {
        aead_sha256_compress(s, blk);
    }
#elif defined(AEAD_ARCH_ARM64)
    if (impl == AEAD_DIGEST_IMPL_ARMCE) {
        aead_sha256_ce_compress(s, blk);
    } else {
        aead_sha256_compress(s, blk);
    }
#elif defined(AEAD_ARCH_PPC64LE)
    /* The PPC kernel is a multi-block entry point; one block is nblocks = 1.
     * It takes host-endian words, which is exactly what `s` holds here. */
    if (impl == AEAD_DIGEST_IMPL_PPC_SHA) {
        aead_ppc_sha256_blocks(s, blk, 1u);
    } else {
        aead_sha256_compress(s, blk);
    }
#elif defined(AEAD_ARCH_RISCV64)
    if (impl == AEAD_DIGEST_IMPL_RISCV_ZKN) {
        aead_riscv_zkn_sha256_blocks(s, blk, 1u);
    } else {
        aead_sha256_compress(s, blk);
    }
#elif defined(AEAD_ARCH_S390X)
    /* KIMD consumes the big-endian chaining value as a 32-byte parameter
     * block, so the kernel takes `st` (the byte view) rather than `s`.  It
     * therefore has to run before the load/store_be32 round trip below; the
     * `s` array is left untouched and the trailing loop rewrites identical
     * bytes. */
    if (impl == AEAD_DIGEST_IMPL_S390X_KIMD) {
        aead_s390x_sha256_blocks(st, blk, 1u);
        return;
    }
    aead_sha256_compress(s, blk);
#else
    (void)impl;
    aead_sha256_compress(s, blk);
#endif
    for (i = 0u; i < 8u; i++) {
        aead_store_be32(st + 4u * i, s[i]);
    }































































































































































































































#define AEAD_ASCON_HASH_RATE 8u    /* bytes, SP 800-232 Table 13: r/8 = 8   */
#define AEAD_ASCON_HASH_OUT  32u   /* bits 256, four 64-bit little-endian   */

/*
 * SP 800-232 Table 13/14 IV, assembled from its fields (variant 2 = hash,
 * a = 12, b = 12, t = 256, r/8 = 8) so the value cannot be copied wrong.  The
 * static assertion below pins it to Table 14's hexadecimal integer.
 */
#define AEAD_ASCON_HASH256_IV                                                \
    (((uint64_t)2u << 0) | ((uint64_t)12u << 16) | ((uint64_t)12u << 20)      \
     | ((uint64_t)256u << 24) | ((uint64_t)AEAD_ASCON_HASH_RATE << 40))

AEAD_STATIC_ASSERT(AEAD_ASCON_HASH256_IV == 0x0000080100cc0002ull,
                   ascon_hash256_iv);

/* Load the state words and the byte position inside the current rate block. */
static void aead_ascon_hash_load(uint64_t x[5], uint64_t *pos,
                                 const uint8_t *p)
{
    unsigned i;

    for (i = 0u; i < 5u; i++) {
        x[i] = aead_load_le64(p + AEAD_ASCON_HASH_OFF_STATE + 8u * i);
    }
    *pos = aead_load_le64(p + AEAD_ASCON_HASH_OFF_POS);
}

static void aead_ascon_hash_store(const uint64_t x[5], uint64_t pos,
                                  uint8_t *p)
{
    unsigned i;

    for (i = 0u; i < 5u; i++) {
        aead_store_le64(p + AEAD_ASCON_HASH_OFF_STATE + 8u * i, x[i]);
    }
    aead_store_le64(p + AEAD_ASCON_HASH_OFF_POS, pos);
}

static void aead_ascon_hash_init_payload(uint8_t *p)
{
    uint64_t x[5];
    unsigned i;

    /* Section 5.1: S <- Ascon-p[12](IV || 0^256), then absorb. */
    x[0] = AEAD_ASCON_HASH256_IV;
    for (i = 1u; i < 5u; i++) {
        x[i] = 0u;
    }
    aead_ascon_p12(x);
    aead_ascon_hash_store(x, 0u, p);
    aead_secure_zero(x, sizeof(x));
}

/*
 * Absorb `len` bytes.  A rate block is XORed into x[0] and permuted as soon as
 * it is full, which reproduces Algorithm 5's "S ^= Mi; S = p[12](S)" for every
 * full block: when the message ends on a block boundary the permutation has
 * already happened, and the digest then absorbs the extra padded block.
 */
static aead_status aead_ascon_hash_update(aead_digest_hdr *h, uint8_t *p,
                                          const uint8_t *data, size_t len)
{
    uint64_t x[5];
    uint64_t pos;
    size_t i;

    if (!aead_digest_hdr_valid(p)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (h->state != (uint8_t)AEAD_DIGEST_STATE_ABSORB) {
        return AEAD_ERR_STATE;
    }
    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }

    aead_ascon_hash_load(x, &pos, p);

    /* Finish a partially filled block first (at most 7 bytes). */
    while (len != 0u && pos != (uint64_t)AEAD_ASCON_HASH_RATE) {
        x[0] ^= (uint64_t)(*data) << (8u * (unsigned)pos);
        data++;
        len--;
        pos++;
    }
    if (pos == (uint64_t)AEAD_ASCON_HASH_RATE) {
        aead_ascon_p12(x);
        pos = 0u;
    }

    /* Whole blocks straight out of the input, one permutation each. */
    while (len >= (size_t)AEAD_ASCON_HASH_RATE) {
        x[0] ^= aead_load_le64(data);
        aead_ascon_p12(x);
        data += (size_t)AEAD_ASCON_HASH_RATE;
        len -= (size_t)AEAD_ASCON_HASH_RATE;
    }




































































































static void aead_md_blocks(const aead_md_desc *d, unsigned impl,
                           uint8_t *st, const uint8_t *data, size_t nblocks)
{
    if (nblocks == 0u) {
        return;
    }
#if defined(AEAD_ARCH_X86_64)
    if (impl == AEAD_DIGEST_IMPL_SHANI && d->family == AEAD_MD_FAM_SHA1) {
        aead_sha1_shani_blocks(st, data, nblocks);
        return;
    }
    if (impl == AEAD_DIGEST_IMPL_SHANI && d->family == AEAD_MD_FAM_SHA256) {
        aead_sha256_shani_blocks(st, data, nblocks);
        return;
    }
    if (impl == AEAD_DIGEST_IMPL_AVX2 && d->family == AEAD_MD_FAM_SHA512) {
        aead_sha512_avx2_blocks(st, data, nblocks);
        return;
    }
#endif
#if defined(AEAD_ARCH_ARM64)
    if (impl == AEAD_DIGEST_IMPL_ARMCE && d->family == AEAD_MD_FAM_SHA1) {
        uint32_t s[5];
        unsigned i;

        for (i = 0u; i < 5u; i++) {
            s[i] = aead_load_be32(st + 4u * i);
        }
        aead_sha1_ce_blocks(s, data, nblocks);
        for (i = 0u; i < 5u; i++) {
            aead_store_be32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
        return;
    }
    if (impl == AEAD_DIGEST_IMPL_ARMCE && d->family == AEAD_MD_FAM_SHA256) {
        uint32_t s[8];
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            s[i] = aead_load_be32(st + 4u * i);
        }
        aead_sha256_ce_blocks(s, data, nblocks);
        for (i = 0u; i < 8u; i++) {
            aead_store_be32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
        return;
    }
    if (impl == AEAD_DIGEST_IMPL_ARMCE && d->family == AEAD_MD_FAM_SHA512) {
        uint64_t s[8];
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            s[i] = aead_load_be64(st + 8u * i);
        }
        aead_sha512_ce_blocks(s, data, nblocks);
        for (i = 0u; i < 8u; i++) {
            aead_store_be64(st + 8u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
        return;
    }
#endif
    if (d->family == AEAD_MD_FAM_SHA512) {
        uint64_t s[8];
        unsigned i;

#if defined(AEAD_ARCH_S390X)
        /* The bulk path is the one that matters: hashing a large buffer never
         * reaches aead_sha512_compress_impl().  Wiring only the single-block
         * entry point would leave every large input portable. */
        if (impl == AEAD_DIGEST_IMPL_S390X_KIMD) {
            aead_s390x_sha512_blocks(st, data, nblocks);
            return;
        }
#endif
#if defined(AEAD_ARCH_RISCV64)
        if (impl == AEAD_DIGEST_IMPL_RISCV_ZKN) {
            for (i = 0u; i < 8u; i++) {
                s[i] = aead_load_be64(st + 8u * i);
            }
            aead_riscv_zkn_sha512_blocks(s, data, nblocks);
            for (i = 0u; i < 8u; i++) {
                aead_store_be64(st + 8u * i, s[i]);
            }
            aead_secure_zero(s, sizeof(s));
            return;
        }
#endif
        for (i = 0u; i < 8u; i++) {
            s[i] = aead_load_be64(st + 8u * i);
        }
        aead_sha512_compress_bulk(s, data, nblocks);
        for (i = 0u; i < 8u; i++) {
            aead_store_be64(st + 8u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
    } else if (d->family == AEAD_MD_FAM_SHA256) {
        /*
         * The bulk path is the one that matters: hashing a large buffer goes
         * through here, not through aead_sha256_compress_impl().  Wiring only
         * the single-block entry point would leave every large input on the
         * portable kernel.
         */
#if defined(AEAD_ARCH_PPC64LE)
        if (impl == AEAD_DIGEST_IMPL_PPC_SHA) {
            uint32_t s[8];
            unsigned i;

            for (i = 0u; i < 8u; i++) {
                s[i] = aead_load_be32(st + 4u * i);
            }
            aead_ppc_sha256_blocks(s, data, nblocks);
            for (i = 0u; i < 8u; i++) {
                aead_store_be32(st + 4u * i, s[i]);
            }
            aead_secure_zero(s, sizeof(s));
            return;
        }
#endif
#if defined(AEAD_ARCH_S390X)
        if (impl == AEAD_DIGEST_IMPL_S390X_KIMD) {
            aead_s390x_sha256_blocks(st, data, nblocks);
            return;
        }
#endif
#if defined(AEAD_ARCH_RISCV64)
        if (impl == AEAD_DIGEST_IMPL_RISCV_ZKN) {
            uint32_t s[8];
            unsigned i;

            for (i = 0u; i < 8u; i++) {
                s[i] = aead_load_be32(st + 4u * i);
            }
            aead_riscv_zkn_sha256_blocks(s, data, nblocks);
            for (i = 0u; i < 8u; i++) {
                aead_store_be32(st + 4u * i, s[i]);
            }
            aead_secure_zero(s, sizeof(s));
            return;
        }
#endif
        {
            uint32_t s[8];
            unsigned i;

            for (i = 0u; i < 8u; i++) {
                s[i] = aead_load_be32(st + 4u * i);
            }
            aead_sha256_compress_bulk(s, data, nblocks);
            for (i = 0u; i < 8u; i++) {
                aead_store_be32(st + 4u * i, s[i]);
            }
            aead_secure_zero(s, sizeof(s));
        }
    } else if (d->family == AEAD_MD_FAM_SM3) {
#if defined(AEAD_ARCH_X86_64)
        if (aead_sm3_stream_ok() != 0) {
            aead_sm3_avx2_stream_blocks(st, data, nblocks);
            return;
        }
#endif
        uint32_t s[8];
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            s[i] = aead_load_be32(st + 4u * i);
        }
        aead_sm3_compress_bulk(s, data, nblocks);
        for (i = 0u; i < 8u; i++) {
            aead_store_be32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
    } else if (d->family == AEAD_MD_FAM_SHA1) {
        uint32_t s[5];
        unsigned i;

        for (i = 0u; i < 5u; i++) {
            s[i] = aead_load_be32(st + 4u * i);
        }
        aead_sha1_compress_bulk(s, data, nblocks);
        for (i = 0u; i < 5u; i++) {
            aead_store_be32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
    } else {
        uint32_t s[4];
        unsigned i;

        for (i = 0u; i < 4u; i++) {
            s[i] = aead_load_le32(st + 4u * i);
        }
#if defined(AEAD_ARCH_X86_64)
        /*
         * MD5: the bulk path is the one that matters.  Hashing a large buffer
         * goes through here, not through aead_md5_compress_impl(), so wiring
         * only the single-block entry point would leave every large input on
         * the portable kernel.
         */
        if (impl == AEAD_DIGEST_IMPL_MD5_AVX2) {
            aead_md5_blocks_stream_avx2(s, data, nblocks);
        } else {
            aead_md5_compress_bulk(s, data, nblocks);
        }
#else
        (void)impl;
        aead_md5_compress_bulk(s, data, nblocks);
#endif
        for (i = 0u; i < 4u; i++) {
            aead_store_le32(st + 4u * i, s[i]);
        }
        aead_secure_zero(s, sizeof(s));
    }
}

/* ------------------------------------------------------------------ */
/* Tier-selecting compression for internal hash streams (SLH-DSA)      */
/* ------------------------------------------------------------------ */

/*
 * SLH-DSA builds its own absorb loops (FIPS-205 hashes an address block in
 * front of the data), so it cannot call aead_digest_update() and used to call
 * the portable kernels directly -- leaving all six SHA-2 parameter sets with
 * no ISA kernel at all (discover D-270).  These entry points run the same
 * selection as aead_digest_init(), through aead_md_blocks() so the S390X
 * byte-view path and the ARM CE/PPC/RISC-V bulk kernels are all covered, and
 * cache the resolved tier once per process.
 */
#define AEAD_HW_IMPL_UNSET 0xFFFFFFFFu

static uint32_t g_sha256_hw_impl = AEAD_HW_IMPL_UNSET;
static uint32_t g_sha512_hw_impl = AEAD_HW_IMPL_UNSET;

static const aead_md_desc aead_sha256_hw_desc = {
    64u, 32u, 0u, 0u, 0u, 8u, 0, 0, AEAD_MD_FAM_SHA256,
    aead_sha256_compress_impl
};

static const aead_md_desc aead_sha512_hw_desc = {
    128u, 64u, 0u, 0u, 0u, 16u, 0, 0, AEAD_MD_FAM_SHA512,
    aead_sha512_compress_impl
};

static unsigned aead_sha256_hw_tier(void)
{
    uint32_t v = aead_atomic_load_u32(&g_sha256_hw_impl);

    if (v == AEAD_HW_IMPL_UNSET) {
        /* Two threads may resolve concurrently; aead_digest_pick_impl() is
         * deterministic for process-start settings, so both publish the same
         * value and the store below is the atomic release publish. */
        v = (uint32_t)aead_digest_pick_impl(AEAD_DIGEST_SHA256);
        aead_atomic_store_u32(&g_sha256_hw_impl, v);
    }
    return (unsigned)v;
}

static unsigned aead_sha512_hw_tier(void)
{
    uint32_t v = aead_atomic_load_u32(&g_sha512_hw_impl);

    if (v == AEAD_HW_IMPL_UNSET) {
        v = (uint32_t)aead_digest_pick_impl(AEAD_DIGEST_SHA512);
        aead_atomic_store_u32(&g_sha512_hw_impl, v);
    }
    return (unsigned)v;
}

void aead_sha256_compress_bulk_hw(uint32_t state[8], const uint8_t *data,
                                  size_t nblocks)
{
    uint8_t st[32];
    unsigned i;

    if (nblocks == 0u) {
        return;
    }
    for (i = 0u; i < 8u; i++) {
        aead_store_be32(st + 4u * i, state[i]);
    }
    aead_md_blocks(&aead_sha256_hw_desc, aead_sha256_hw_tier(), st, data,
                   nblocks);
    for (i = 0u; i < 8u; i++) {
        state[i] = aead_load_be32(st + 4u * i);
    }
}

void aead_sha256_compress_hw(uint32_t state[8], const uint8_t block[64])
{
    aead_sha256_compress_bulk_hw(state, block, 1u);
}

void aead_sha512_compress_bulk_hw(uint64_t state[8], const uint8_t *data,
                                  size_t nblocks)
{
    uint8_t st[64];
    unsigned i;

    if (nblocks == 0u) {
        return;
    }
    for (i = 0u; i < 8u; i++) {
        aead_store_be64(st + 8u * i, state[i]);
    }
    aead_md_blocks(&aead_sha512_hw_desc, aead_sha512_hw_tier(), st, data,
                   nblocks);
    for (i = 0u; i < 8u; i++) {
        state[i] = aead_load_be64(st + 8u * i);
    }




























static void aead_md_write_length(const aead_md_desc *d, uint8_t *p,
                                 uint64_t bits)
{
    if (d->count_bytes == 16u) {
        aead_store_be64(p, 0u);
        aead_store_be64(p + 8u, bits);
    } else if (d->count_le != 0) {
        aead_store_le64(p, bits);
    } else {
        aead_store_be64(p, bits);
    }
}

static aead_status aead_md_update(aead_digest_hdr *h, uint8_t *p,
                                  const aead_md_desc *d, const uint8_t *data,
                                  size_t len)
{
    uint64_t bits;
    size_t buffered;
    size_t off = 0u;

    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    bits = aead_md_count_get(d, p);
    buffered = (size_t)((bits >> 3) % (uint64_t)d->block);

    if (buffered == 0u && len >= d->block) {
        size_t nblocks = len / d->block;

        aead_md_blocks(d, h->impl, p + d->off_state, data, nblocks);
        off = nblocks * d->block;
        bits += (uint64_t)off * 8u;
    }
    while (off < len) {
        size_t n = d->block - buffered;

        if (n > len - off) {
            n = len - off;
        }












}

static void aead_md_final(aead_digest_hdr *h, uint8_t *p,
                          const aead_md_desc *d, uint8_t *out)
{
    uint64_t bits = aead_md_count_get(d, p);
    size_t buffered = (size_t)((bits >> 3) % (uint64_t)d->block);
    size_t len_bytes = (d->count_bytes == 16u) ? 16u : 8u;
    uint8_t *buf = p + d->off_buf;
    size_t i;

    buf[buffered] = 0x80u;
    buffered++;
    if (buffered > d->block - len_bytes) {
        while (buffered < d->block) {
            buf[buffered] = 0u;
            buffered++;
        }
        d->compress(h->impl, p + d->off_state, buf);
        buffered = 0u;
    }
    while (buffered < d->block - len_bytes) {
        buf[buffered] = 0u;
        buffered++;
    }
    aead_md_write_length(d, buf + d->block - len_bytes, bits);
    d->compress(h->impl, p + d->off_state, buf);

    if (d->state_le != 0) {
        for (i = 0u; i < d->out_bytes / 4u; i++) {
            aead_store_le32(out + 4u * i,
                            aead_load_le32(p + d->off_state + 4u * i));
        }
    } else if (d->block == 128u) {
        uint8_t full[64];

        for (i = 0u; i < 8u; i++) {
            aead_store_be64(full + 8u * i,
                            aead_load_be64(p + d->off_state + 8u * i));
        }
        memcpy(out, full, d->out_bytes);
        aead_secure_zero(full, sizeof(full));
    } else {
        for (i = 0u; i < d->out_bytes / 4u; i++) {
            aead_store_be32(out + 4u * i,
                            aead_load_be32(p + d->off_state + 4u * i));
        }
    }
}

/* ------------------------------------------------------------------ */
/* Initial values                                                      */
/* ------------------------------------------------------------------ */

static void aead_md5_init_payload(uint8_t *p)
{
    aead_store_le32(p + AEAD_MD5_OFF_STATE + 0u, 0x67452301u);
    aead_store_le32(p + AEAD_MD5_OFF_STATE + 4u, 0xefcdab89u);
    aead_store_le32(p + AEAD_MD5_OFF_STATE + 8u, 0x98badcfeu);
    aead_store_le32(p + AEAD_MD5_OFF_STATE + 12u, 0x10325476u);
}

static void aead_sha1_init_payload(uint8_t *p)
{
    aead_store_be32(p + AEAD_SHA1_OFF_STATE + 0u, 0x67452301u);
    aead_store_be32(p + AEAD_SHA1_OFF_STATE + 4u, 0xefcdab89u);
    aead_store_be32(p + AEAD_SHA1_OFF_STATE + 8u, 0x98badcfeu);
    aead_store_be32(p + AEAD_SHA1_OFF_STATE + 12u, 0x10325476u);
    aead_store_be32(p + AEAD_SHA1_OFF_STATE + 16u, 0xc3d2e1f0u);
}

static void aead_sha256_init_payload(uint8_t *p, aead_digest_alg alg)
{
    static const uint32_t iv256[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    static const uint32_t iv224[8] = {
        0xc1059ed8u, 0x367cd507u, 0x3070dd17u, 0xf70e5939u,
        0xffc00b31u, 0x68581511u, 0x64f98fa7u, 0xbefa4fa4u
    };
    const uint32_t *iv = (alg == AEAD_DIGEST_SHA224) ? iv224 : iv256;
    unsigned i;

    for (i = 0u; i < 8u; i++) {























































}

/* ------------------------------------------------------------------ */
/* Keccak sponge                                                       */
/* ------------------------------------------------------------------ */

static uint64_t aead_keccak_state_get(const uint8_t *p, unsigned i)
{
    return aead_load_le64(p + AEAD_KECCAK_OFF_STATE + 8u * i);
}

static void aead_keccak_state_set(uint8_t *p, unsigned i, uint64_t v)
{
    aead_store_le64(p + AEAD_KECCAK_OFF_STATE + 8u * i, v);
}

static void aead_keccak_permute_st(uint64_t st[25], unsigned impl)
{
#if defined(AEAD_ARCH_X86_64)
    if (impl == AEAD_DIGEST_IMPL_AVX512) {
        aead_sha3_avx512_f1600(st);
    } else if (impl == AEAD_DIGEST_IMPL_BMI) {
        aead_sha3_bmi_f1600(st);
    } else {
        aead_keccak_f1600(st);
    }
#elif defined(AEAD_ARCH_ARM64)
    /* FEAT_SHA3 (eor3/rax1/xar/bcax).  The kernel has to be reached from here
     * or it is a kernel with no caller: it was compiled with +sha3+sm4 since
     * the file was written, but nothing named it, so every AArch64 CPU ran the
     * portable permutation (discover D-283).  Gated on HWCAP_SHA3, which is
     * the same bit the compiler used to enable the instructions. */
    if (impl == AEAD_DIGEST_IMPL_ARMCE && aead_arm_sha3_available() != 0) {
        aead_arm_sha3_keccakf(st);
    } else {
        aead_keccak_f1600(st);
    }
#else
    (void)impl;
    aead_keccak_f1600(st);
#endif
}

static void aead_keccak_permute(uint8_t *p, unsigned impl)
{
    uint64_t st[25];
    unsigned i;

    for (i = 0u; i < 25u; i++) {
        st[i] = aead_keccak_state_get(p, i);
    }
    aead_keccak_permute_st(st, impl);
    for (i = 0u; i < 25u; i++) {
        aead_keccak_state_set(p, i, st[i]);
    }
    aead_secure_zero(st, sizeof(st));
}

static size_t aead_keccak_pos_get(const uint8_t *p)
{
    return (size_t)aead_load_le64(p + AEAD_KECCAK_OFF_POS);
}

static void aead_keccak_pos_set(uint8_t *p, size_t pos)
{
    aead_store_le64(p + AEAD_KECCAK_OFF_POS, (uint64_t)pos);
}

static aead_status aead_keccak_update(aead_digest_hdr *h, uint8_t *p,
                                      const uint8_t *data, size_t len)
{
    uint64_t st[25];
    size_t rate = aead_digest_block_bytes((aead_digest_alg)h->alg);
    size_t pos = aead_keccak_pos_get(p);
    unsigned i;

    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    for (i = 0u; i < 25u; i++) {
