/*
 * aead_cpu.h -- merged contract: CPU detection, backend selection, test hooks.
 *
 * Dispatch rules (normative; see DISPATCH_CONTRACT_B.md):
 *   D1  Every backend is a compile-time-initialised read-only vtable.
 *   D2  A context latches a concrete backend at init; never AEAD_BACKEND_AUTO.
 *   D3  The hot path is one load from the context header plus one indexed
 *       load from a read-only table plus one indirect call.  No feature test,
 *       no atomics, no lock.
 *   D4  Detection runs once per process and is published with a
 *       release-store / acquire-load pair.
 *   D5  Changing the preference affects only contexts created afterwards.
 *   D6  There is NO silent fallback: forcing an unusable backend is an error.
 *   D7  Every backend must pass the same KAT and parity suite as SOFT.
 *   D8  Tests can prove a backend's KERNEL ran: per-kernel counters, a poison
 *       backend, and a disassembly audit of the soft object (shared defect S1).
 *   D9  No ifunc, no constructor-order dependence, no dlopen probing.
 *   D10 The environment is never read in a default build; an attacker-settable
 *       env var that downgrades crypto is a vulnerability, not a feature.
 */

#ifndef AEAD_CPU_H
#define AEAD_CPU_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Feature bits                                                        */
/* ------------------------------------------------------------------ */

#define AEAD_CPU_AESNI      0x00000001u  /* x86 AES-NI                       */
#define AEAD_CPU_PCLMUL     0x00000002u  /* x86 PCLMULQDQ                    */
#define AEAD_CPU_SSSE3      0x00000004u  /* x86 SSSE3                        */
#define AEAD_CPU_SSE41      0x00000008u  /* x86 SSE4.1                       */
#define AEAD_CPU_AVX        0x00000010u  /* x86 AVX + OSXSAVE + XCR0.YMM     */
#define AEAD_CPU_AVX2       0x00000020u  /* x86 AVX2 (implies AVX usable)    */
#define AEAD_CPU_VAES       0x00000040u  /* x86 VAES                         */
#define AEAD_CPU_VPCLMUL    0x00000080u  /* x86 VPCLMULQDQ                   */
#define AEAD_CPU_GFNI       0x00000100u  /* x86 GFNI                         */
#define AEAD_CPU_AVX512F    0x00000200u  /* x86 AVX-512F + XCR0 opmask/ZMM   */
#define AEAD_CPU_AVX512VL   0x00000400u  /* x86 AVX-512VL                    */
#define AEAD_CPU_AVX512BW   0x00000800u  /* x86 AVX-512BW                    */
#define AEAD_CPU_SHA        0x00001000u  /* x86 SHA-NI                       */
#define AEAD_CPU_BMI        0x00020000u  /* x86 BMI1 (ANDN)                  */
#define AEAD_CPU_BMI2       0x00040000u  /* x86 BMI2 (RORX, SHLX, ...)       */
#define AEAD_CPU_NEON       0x00002000u  /* AArch64 Advanced SIMD            */
#define AEAD_CPU_ARM_AES    0x00004000u  /* AArch64 FEAT_AES                 */
#define AEAD_CPU_ARM_PMULL  0x00008000u  /* AArch64 FEAT_PMULL               */
#define AEAD_CPU_ARM_SHA2   0x00010000u  /* AArch64 FEAT_SHA256              */
/* SP4 new-ISA feature bits (append-only; 0x00020000/0x00040000 are x86 BMI). */
#define AEAD_CPU_RISCV_RVV  0x00080000u  /* RISC-V V extension usable         */
#define AEAD_CPU_PPC_VSX    0x00200000u  /* PowerPC64LE VSX (implies Altivec) */
#define AEAD_CPU_PPC_CRYPTO 0x00400000u  /* PowerPC64LE vec crypto (vcipher)  */
#define AEAD_CPU_S390X_VX   0x00800000u  /* s390x vector facility (KVX)       */
#define AEAD_CPU_S390X_KDSA 0x01000000u  /* s390x KDSA crypto (km/kmc/kmac)   */
#define AEAD_CPU_MIPS_MSA   0x02000000u  /* MIPS64 MSA                        */
#define AEAD_CPU_LOONG_LSX  0x04000000u  /* LoongArch64 LSX                   */
#define AEAD_CPU_LOONG_LASX 0x08000000u  /* LoongArch64 LASX                  */
/* x86 big-integer acceleration (append-only; consumed by src/soft/bn_soft.c
 * and src/soft/ecc_nist.c, not by the AEAD backend tables). */
#define AEAD_CPU_ADX        0x10000000u  /* x86 ADX (ADCX/ADOX)               */
#define AEAD_CPU_AVX512IFMA 0x20000000u  /* x86 AVX-512 IFMA (VPMADD52)       */

/*
 * Idempotent, thread-safe.  On C11 and on compilers with __atomic builtins or
 * MSVC interlocked intrinsics this is lock-free (CAS + release/acquire).  On a
 * strict C99 compiler with no atomics the build requires AEAD_SINGLE_THREADED_INIT
 * and aead_cpu_init() must be called before any thread is created; the header
 * says so rather than pretending otherwise.
 */
AEAD_API aead_status aead_cpu_init(void);

/* Raw feature bits, immutable after the first init. */
AEAD_API uint32_t aead_cpu_features(void);

/* Non-zero when every bit in `mask` is present.  mask == 0 returns 1. */
AEAD_API int aead_cpu_has(uint32_t mask);

/* Best backend for this CPU.  Never returns AEAD_BACKEND_AUTO. */
AEAD_API aead_backend aead_backend_best(void);

/* 1 when the CPU can run `backend` (AEAD_BACKEND_SOFT always). */
AEAD_API int aead_backend_available(aead_backend backend);

/* 1 when this build contains the code for `backend`. */
AEAD_API int aead_backend_compiled(aead_backend backend);

/*
 * 1 when `backend` publishes a real GHASH kernel, 0 when it does not.
 *
 * A backend can accelerate AES and still have no GHASH: RISC-V, MIPS and
 * LoongArch have no carry-less multiply, so their tables leave the slot NULL
 * and GHASH falls back to the portable kernel.  Naming a backend therefore
 * says nothing about a given primitive; ask this before assuming that forcing
 * a backend accelerates GHASH.  AEAD_BACKEND_SOFT and AEAD_BACKEND_AUTO return
 * 0 (the portable kernel is the fallback, not something a backend provides).
 */
AEAD_API int aead_backend_provides_ghash(aead_backend backend);


/* Stable short name: "auto", "soft", "aesni", "avx2", ...  Never NULL. */
AEAD_API const char *aead_backend_name(aead_backend backend);

/* Case-insensitive parse of a name from aead_backend_name(). */
AEAD_API aead_status aead_backend_from_name(const char *name, aead_backend *out);

/* ------------------------------------------------------------------ */
/* Global forcing (test hook)                                          */
/* ------------------------------------------------------------------ */

/*
 * Forces every context created afterwards to use `backend`.
 *   AEAD_BACKEND_AUTO  clears the override.
 *   AEAD_BACKEND_SOFT  always allowed.
 *   anything else      only when compiled in AND available, otherwise
 *                      AEAD_ERR_BACKEND_UNAVAILABLE (never a silent fallback).
 *
 * Thread-safe: one atomic word, read once at context init.  A context created
 * concurrently with a change observes either the old or the new value; both
 * are valid and neither is torn.
 */
AEAD_API aead_status aead_backend_force(aead_backend backend);

/* Backend currently forced, or AEAD_BACKEND_AUTO. */
AEAD_API aead_backend aead_backend_forced(void);

/* ------------------------------------------------------------------ */
/* Test hooks                                                          */
/* ------------------------------------------------------------------ */

/*
 * Test hooks are OPT-IN.  Define AEAD_ENABLE_TEST_HOOKS before including this
 * header to get them; the default build contains none of this code, so the
 * poison backend and the counters cannot reach a shipped binary by accident.
 *
 * A negative switch (AEAD_NO_TEST_HOOKS) was rejected deliberately: a
 * forgotten `-DAEAD_NO_TEST_HOOKS` leaves the poison backend and the counter
 * table in production, adding both attack surface and size, and the mistake
 * fails silently.  A forgotten opt-in fails loudly at link time instead.
 *
 * AEAD_BACKEND_POISON is only defined when the hooks are enabled, so code that
 * mentions it does not compile in a default build.
 */

/*
 * Per-KERNEL-INVOCATION counters, indexed by aead_backend (AEAD_BACKEND_COUNT
 * entries).  Incremented inside each kernel body, not at context creation, so
 * a dispatcher that latches VAES and calls the portable kernel does NOT
 * increment the VAES entry (shared defect S1).  Library-owned, read-only to
 * the caller, never freed.
 *
 * DECLARED UNCONDITIONALLY (API_FREEZE amendment A1).  The definition in
 * src/core/aead_backend_hooks.c is unconditional, so the symbol is present in
 * every build; leaving the declaration inside the hooks guard made a shipped
 * caller fall back to a C99 implicit declaration, whose assumed `int` return
 * truncates the returned pointer to 32 bits and sign-extends it.  Measured
 * before the fix: the returned address printed as 0xffffffffd8465060.  A
 * declaration that exists wherever the definition does is the invariant; the
 * guards now cover only the *behaviour* (see below).
 *
 * In a build without AEAD_ENABLE_TEST_HOOKS no instrumentation is compiled in,
 * so every entry stays zero.  That is correct rather than a defect: the
 * counters are a test observation channel, and keeping them live in production
 * would cost an atomic RMW on every block call purely for a question only tests
 * ask.
 */
AEAD_API const uint64_t *aead_backend_use_counts(void);

#ifdef AEAD_ENABLE_TEST_HOOKS
/*
 * The poison backend: a backend id outside the normal range whose every kernel
 * increments its counter and returns AEAD_ERR_INTERNAL.  A test that forces it
 * must observe AEAD_ERR_INTERNAL on the first call, which proves the dispatch
 * path is live and not bypassed.
 */
#define AEAD_BACKEND_POISON         0xFFu

AEAD_API aead_status aead_backend_force_poison(void);
#endif /* AEAD_ENABLE_TEST_HOOKS */

/*
 * Runs `backend`'s built-in known-answer self-test.  Returns AEAD_OK when every
 * vector matches, AEAD_ERR_INTERNAL on a mismatch (broken CPU or miscompiled
 * backend), AEAD_ERR_BACKEND_UNAVAILABLE when the CPU cannot run it, and
 * AEAD_ERR_NOT_SUPPORTED when it is not compiled in.
 *
 * This is the only mechanism in either plan that lets a FIELD deployment prove
 * at startup that the accelerated path executes correctly, which is the exact
 * failure mode a microcode or hypervisor bug produces (audit finding A-B6).
 */
AEAD_API aead_status aead_backend_selftest(aead_backend backend);

/* ------------------------------------------------------------------ */
/* CPU information (diagnostics only; never used for dispatch)         */
/* ------------------------------------------------------------------ */

typedef struct aead_cpu_info {
    char     vendor[13];
    char     brand[49];
    uint32_t family;
    uint32_t model;
    uint32_t stepping;
    uint32_t feature_bits;      /* the USABLE bits, after the XGETBV check */
    uint32_t reserved;
} aead_cpu_info;

AEAD_API aead_status aead_cpu_get_info(aead_cpu_info *out);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_CPU_H */
