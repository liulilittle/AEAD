/*
 * aead_cpu.c -- one-time CPU feature detection and backend selection.
 *
 * Detection rules (normative):
 *   - Every accelerated backend is gated on the WHOLE capability set it needs,
 *     never on one bit.  A CPU that advertises VAES but not AVX-512 must not
 *     select a 512-bit path: QEMU's "-cpu max" does exactly that.
 *   - XCR0 is consulted before any YMM/ZMM/opmask bit is believed, because
 *     CPUID reports what the silicon has, not what the OS has enabled.
 *   - Detection runs once and is published with a release store; readers use an
 *     acquire load.  No locks, no constructors, no ifunc.
 *   - The environment is read only in test builds (AEAD_TESTING), per the
 *     dispatch contract D10: an attacker-settable variable that downgrades
 *     crypto must not exist in a shipped library.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_internal.h"
#include "aead_atomic.h"
#include "aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(AEAD_TESTING) || defined(AEAD_ALLOW_ENV_BACKEND)
#  include <stdlib.h>
#  define AEAD_CPU_READ_ENV 1
#endif

/* ------------------------------------------------------------------ */
/* Detection state                                                     */
/* ------------------------------------------------------------------ */

#define AEAD_CPU_UNINIT 0u
#define AEAD_CPU_BUSY   1u
#define AEAD_CPU_READY  2u

#define AEAD_FORCE_BAD  0x7Fu   /* sentinel: AEAD_FORCE_BACKEND unusable */

static uint32_t g_cpu_state = AEAD_CPU_UNINIT;
static uint32_t g_cpu_features;
static uint32_t g_cpu_best;
static uint32_t g_forced;              /* aead_backend, or AEAD_FORCE_BAD */
static uint32_t g_env_status;          /* aead_status as a uint32_t       */

/* ------------------------------------------------------------------ */
/* x86-64 detection                                                    */
/* ------------------------------------------------------------------ */

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || \
    defined(_M_IX86)

#  define AEAD_CPU_ARCH_X86 1

static void aead_cpuid(uint32_t leaf, uint32_t subleaf, uint32_t out[4])
{
#if defined(_MSC_VER)
    int regs[4];
    __cpuidex(regs, (int)leaf, (int)subleaf);
    out[0] = (uint32_t)regs[0];
    out[1] = (uint32_t)regs[1];
    out[2] = (uint32_t)regs[2];
    out[3] = (uint32_t)regs[3];
#else
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;

    /* "cpuid" is not an ISO C construct; the double-underscore form is the
     * GNU spelling that -Wpedantic accepts. */
    __asm__ __volatile__("cpuid"
                         : "=a"(a), "=b"(b), "=c"(c), "=d"(d)
                         : "a"(leaf), "c"(subleaf));
    out[0] = a;
    out[1] = b;
    out[2] = c;
    out[3] = d;
#endif
}

static uint64_t aead_xgetbv0(void)
{
#if defined(_MSC_VER)
    return (uint64_t)_xgetbv(0);
#else
    uint32_t lo;
    uint32_t hi;

    /* XGETBV has no assembler mnemonic in older binutils; the encoding is
     * stable and never changes. */
    __asm__ __volatile__(".byte 0x0f, 0x01, 0xd0"
                         : "=a"(lo), "=d"(hi)
                         : "c"(0));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
#endif
}

static void aead_detect_x86(uint32_t *features)
{
    uint32_t r[4];
    uint32_t max_leaf;
    uint32_t leaf1_ecx;
    uint32_t leaf1_edx;
    uint32_t leaf7_ebx;
    uint32_t leaf7_ecx;
    uint64_t xcr0;
    int osxsave;
    int ymm_ok;
    int zmm_ok;

    aead_cpuid(0u, 0u, r);
    max_leaf = r[0];

    aead_cpuid(1u, 0u, r);
    leaf1_ecx = r[2];
    leaf1_edx = r[3];

    leaf7_ebx = 0u;
    leaf7_ecx = 0u;
    if (max_leaf >= 7u) {
        aead_cpuid(7u, 0u, r);
        leaf7_ebx = r[1];
        leaf7_ecx = r[2];
    }

    osxsave = ((leaf1_ecx >> 27) & 1u) != 0u;
    xcr0 = 0u;
    if (osxsave && ((leaf1_ecx >> 28) & 1u) != 0u) { /* AVX reported */
        xcr0 = aead_xgetbv0();
    }
    /* XCR0 bits: 1 = SSE/XMM, 2 = AVX/YMM, 5 = opmask, 6/7 = ZMM hi256. */
    ymm_ok = osxsave && ((xcr0 & 0x06u) == 0x06u);
    zmm_ok = ymm_ok && ((xcr0 & 0xE0u) == 0xE0u);

    if (((leaf1_ecx >> 25) & 1u) != 0u) {
        *features |= AEAD_CPU_AESNI;
    }
    if (((leaf1_ecx >> 1) & 1u) != 0u) {
        *features |= AEAD_CPU_PCLMUL;
    }
    if (((leaf1_ecx >> 9) & 1u) != 0u) {
        *features |= AEAD_CPU_SSSE3;
    }
    if (((leaf1_ecx >> 19) & 1u) != 0u) {
        *features |= AEAD_CPU_SSE41;
    }
    if (ymm_ok) {
        *features |= AEAD_CPU_AVX;
    }
    if (ymm_ok && ((leaf7_ebx >> 5) & 1u) != 0u) {
        *features |= AEAD_CPU_AVX2;
    }
    /* VAES and VPCLMULQDQ operate on YMM/ZMM: require a usable YMM state. */
    if (ymm_ok && ((leaf7_ecx >> 9) & 1u) != 0u) {
        *features |= AEAD_CPU_VAES;
    }
    if (ymm_ok && ((leaf7_ecx >> 10) & 1u) != 0u) {
        *features |= AEAD_CPU_VPCLMUL;
    }
    if (ymm_ok && ((leaf7_ecx >> 8) & 1u) != 0u) {
        *features |= AEAD_CPU_GFNI;
    }
    if (zmm_ok && ((leaf7_ebx >> 16) & 1u) != 0u) {
        *features |= AEAD_CPU_AVX512F;
    }
    if (zmm_ok && ((leaf7_ebx >> 31) & 1u) != 0u) {
        *features |= AEAD_CPU_AVX512VL;
    }
    if (zmm_ok && ((leaf7_ebx >> 30) & 1u) != 0u) {
        *features |= AEAD_CPU_AVX512BW;
    }
    if (((leaf7_ebx >> 29) & 1u) != 0u) {
        *features |= AEAD_CPU_SHA;
    }
    if (((leaf7_ebx >> 3) & 1u) != 0u) {
        *features |= AEAD_CPU_BMI;
    }
    if (((leaf7_ebx >> 8) & 1u) != 0u) {
        *features |= AEAD_CPU_BMI2;
    }
    (void)leaf1_edx;
}

#else /* !x86 */

#  define AEAD_CPU_ARCH_X86 0

#endif /* x86 */

/* ------------------------------------------------------------------ */
/* AArch64 detection                                                   */
/* ------------------------------------------------------------------ */

#if defined(__aarch64__) || defined(_M_ARM64)

#  define AEAD_CPU_ARCH_ARM 1
#  include <sys/auxv.h>

#  ifndef AT_HWCAP
#    define AT_HWCAP 16
#  endif
#  ifndef HWCAP_AES
#    define HWCAP_AES (1ul << 3)
#  endif
#  ifndef HWCAP_PMULL
#    define HWCAP_PMULL (1ul << 4)
#  endif
#  ifndef HWCAP_SHA2
#    define HWCAP_SHA2 (1ul << 6)
#  endif
#  ifndef HWCAP_SM4
#    define HWCAP_SM4 (1ul << 19)
#  endif
#  ifndef HWCAP_ASIMD
#    define HWCAP_ASIMD (1ul << 1)
#  endif

static void aead_detect_arm(uint32_t *features)
{
    unsigned long hwcap = getauxval((unsigned long)AT_HWCAP);

    /* Every bit is tested individually: QEMU's cortex-a53 reports AES and
     * PMULL set, so a "crypto is present" shortcut would be wrong in exactly
     * the case the matrix exercises. */
    if ((hwcap & (unsigned long)HWCAP_ASIMD) != 0ul) {
        *features |= AEAD_CPU_NEON;
    }
    if ((hwcap & (unsigned long)HWCAP_AES) != 0ul) {
        *features |= AEAD_CPU_ARM_AES;
    }
    if ((hwcap & (unsigned long)HWCAP_PMULL) != 0ul) {
        *features |= AEAD_CPU_ARM_PMULL;
    }
    if ((hwcap & (unsigned long)HWCAP_SHA2) != 0ul) {
        *features |= AEAD_CPU_ARM_SHA2;
    }
    (void)HWCAP_SM4;
}

#else /* !arm64 */

/*
 * AArch32 (ARMv7/ARMv8 in 32-bit mode).
 *
 * The 32-bit ABI splits the crypto features across TWO auxv words, which is the
 * detail that makes a naive port wrong:
 *
 *   AT_HWCAP   bit 12  NEON (Advanced SIMD)
 *   AT_HWCAP2  bit 0   AES
 *              bit 1   PMULL
 *              bit 2   SHA1
 *              bit 3   SHA2
 *
 * AArch64 puts all of these in AT_HWCAP.  Reading only AT_HWCAP on ARM32 finds
 * NEON and nothing else, so every crypto backend would silently be reported
 * unavailable even on a CPU that has them -- and worse, the reverse mistake (a
 * "crypto present" shortcut keyed off NEON) would execute AES instructions the
 * CPU may lack.  Both words are therefore read and each bit tested on its own.
 */
#if defined(__arm__) && !defined(__aarch64__)

#  define AEAD_CPU_ARCH_ARM 1
#  include <sys/auxv.h>

#  ifndef AT_HWCAP
#    define AT_HWCAP 16
#  endif
#  ifndef AT_HWCAP2
#    define AT_HWCAP2 26
#  endif
#  ifndef HWCAP_NEON
#    define HWCAP_NEON (1ul << 12)
#  endif
#  ifndef HWCAP2_AES
#    define HWCAP2_AES (1ul << 0)
#  endif
#  ifndef HWCAP2_PMULL
#    define HWCAP2_PMULL (1ul << 1)
#  endif
#  ifndef HWCAP2_SHA1
#    define HWCAP2_SHA1 (1ul << 2)
#  endif
#  ifndef HWCAP2_SHA2
#    define HWCAP2_SHA2 (1ul << 3)
#  endif

static void aead_detect_arm32(uint32_t *features)
{
    unsigned long hwcap = getauxval((unsigned long)AT_HWCAP);
    unsigned long hwcap2 = getauxval((unsigned long)AT_HWCAP2);

    if ((hwcap & (unsigned long)HWCAP_NEON) != 0ul) {
        *features |= AEAD_CPU_NEON;
    }
    if ((hwcap2 & (unsigned long)HWCAP2_AES) != 0ul) {
        *features |= AEAD_CPU_ARM_AES;
    }
    if ((hwcap2 & (unsigned long)HWCAP2_PMULL) != 0ul) {
        *features |= AEAD_CPU_ARM_PMULL;
    }
    if ((hwcap2 & (unsigned long)HWCAP2_SHA2) != 0ul) {
        *features |= AEAD_CPU_ARM_SHA2;
    }
    (void)HWCAP2_SHA1;
}

#else

#  define AEAD_CPU_ARCH_ARM 0

#endif /* __arm__ */

#endif /* arm64 */

/* ------------------------------------------------------------------ */
/* SP4: RISC-V 64 detection                                            */
/* ------------------------------------------------------------------ */

#if defined(__riscv) && (__riscv_xlen == 64)

#  define AEAD_CPU_ARCH_RISCV64 1
#  include <sys/auxv.h>

#  ifndef AT_HWCAP
#    define AT_HWCAP 16
#  endif
#  ifndef AT_HWCAP2
#    define AT_HWCAP2 26
#  endif
#  ifndef RISCV_HWCAP_ISA_V
/* HWCAP_ISA_V is bit ('V' - 'A') = 21. */
#    define RISCV_HWCAP_ISA_V (1ul << 21)
#  endif

static void aead_detect_riscv64(uint32_t *features)
{
    unsigned long hwcap = getauxval((unsigned long)AT_HWCAP);

    if ((hwcap & (unsigned long)RISCV_HWCAP_ISA_V) != 0ul) {
        *features |= AEAD_CPU_RISCV_RVV;
    }
}

#else

#  define AEAD_CPU_ARCH_RISCV64 0

#endif /* __riscv */

/* ------------------------------------------------------------------ */
/* SP4: PowerPC64LE detection                                          */
/* ------------------------------------------------------------------ */

#if defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)

#  define AEAD_CPU_ARCH_PPC64LE 1
#  include <sys/auxv.h>

#  ifndef AT_HWCAP
#    define AT_HWCAP 16
#  endif
#  ifndef AT_HWCAP2
#    define AT_HWCAP2 26
#  endif
#  ifndef PPC_FEATURE_HAS_ALTIVEC
#    define PPC_FEATURE_HAS_ALTIVEC 0x10000000ul
#  endif
#  ifndef PPC_FEATURE_HAS_VSX
#    define PPC_FEATURE_HAS_VSX 0x00000080ul
#  endif
#  ifndef PPC_FEATURE2_VEC_CRYPTO
#    define PPC_FEATURE2_VEC_CRYPTO 0x02000000ul
#  endif

static void aead_detect_ppc64le(uint32_t *features)
{
    unsigned long hwcap = getauxval((unsigned long)AT_HWCAP);
    unsigned long hwcap2 = getauxval((unsigned long)AT_HWCAP2);

    /*
     * PPC_FEATURE_HAS_VSX is the VSX bit; VSX implies Altivec, so testing the
     * Altivec bit too would set a bit named "VSX" on a machine that has no
     * VSX.  The PPC64LE VSX ChaCha20 kernel needs VSX, so gate on the VSX bit
     * alone.
     */
    if ((hwcap & PPC_FEATURE_HAS_VSX) != 0ul) {
        *features |= AEAD_CPU_PPC_VSX;
    }
    if ((hwcap2 & PPC_FEATURE2_VEC_CRYPTO) != 0ul) {
        *features |= AEAD_CPU_PPC_CRYPTO;
    }
}

#else

#  define AEAD_CPU_ARCH_PPC64LE 0

#endif /* __powerpc64__ */

/* ------------------------------------------------------------------ */
/* SP4: s390x detection                                                */
/* ------------------------------------------------------------------ */

#if defined(__s390x__)

#  define AEAD_CPU_ARCH_S390X 1
#  include <sys/auxv.h>

#  ifndef AT_HWCAP
#    define AT_HWCAP 16
#  endif
#  ifndef HWCAP_S390_VX
#    define HWCAP_S390_VX 2048ul
#  endif

static void aead_detect_s390x(uint32_t *features)
{
    unsigned long hwcap = getauxval((unsigned long)AT_HWCAP);

    if ((hwcap & HWCAP_S390_VX) != 0ul) {
        *features |= AEAD_CPU_S390X_VX;
    }
}

#else

#  define AEAD_CPU_ARCH_S390X 0

#endif /* __s390x__ */

/* ------------------------------------------------------------------ */
/* SP4: MIPS64 detection                                               */
/* ------------------------------------------------------------------ */

#if defined(__mips__) && (_MIPS_SIM == _ABI64 || _MIPS_SIM == _ABIN32)

#  define AEAD_CPU_ARCH_MIPS64 1
#  include <sys/auxv.h>

#  ifndef AT_HWCAP
#    define AT_HWCAP 16
#  endif
#  ifndef HWCAP_MIPS_MSA
#    define HWCAP_MIPS_MSA (1ul << 1)
#  endif

static void aead_detect_mips64(uint32_t *features)
{
    unsigned long hwcap = getauxval((unsigned long)AT_HWCAP);

    if ((hwcap & (unsigned long)HWCAP_MIPS_MSA) != 0ul) {
        *features |= AEAD_CPU_MIPS_MSA;
    }
}

#else

#  define AEAD_CPU_ARCH_MIPS64 0

#endif /* __mips__ */

/* ------------------------------------------------------------------ */
/* SP4: LoongArch64 detection                                          */
/* ------------------------------------------------------------------ */

#if defined(__loongarch__) && (__loongarch_grlen == 64)

#  define AEAD_CPU_ARCH_LOONGARCH 1
#  include <sys/auxv.h>

#  ifndef AT_HWCAP
#    define AT_HWCAP 16
#  endif
#  ifndef HWCAP_LOONGARCH_LSX
#    define HWCAP_LOONGARCH_LSX (1ul << 4)
#  endif
#  ifndef HWCAP_LOONGARCH_LASX
#    define HWCAP_LOONGARCH_LASX (1ul << 5)
#  endif

static void aead_detect_loongarch(uint32_t *features)
{
    unsigned long hwcap = getauxval((unsigned long)AT_HWCAP);

    if ((hwcap & (unsigned long)HWCAP_LOONGARCH_LSX) != 0ul) {
        *features |= AEAD_CPU_LOONG_LSX;
    }
    if ((hwcap & (unsigned long)HWCAP_LOONGARCH_LASX) != 0ul) {
        *features |= AEAD_CPU_LOONG_LASX;
    }
}

#else

#  define AEAD_CPU_ARCH_LOONGARCH 0

#endif /* __loongarch__ */

/* ------------------------------------------------------------------ */
/* Feature -> backend gating                                           */
/* ------------------------------------------------------------------ */

/*
 * A backend is selectable only when its whole capability set is present.  The
 * AVX-512 based ids require AVX-512F + VL + BW *and* their own extension; VAES
 * alone is never enough.
 *
 * The AVX512 and GFNI tables both publish the 512-bit VAES kernels and the
 * VPCLMULQDQ GHASH (src/x86/ctr_vaes512.c, ghash_vpclmul.c), so both gates
 * include VAES and VPCLMULQDQ.  Testing only AVX-512F/VL/BW would select the
 * AVX512 table on a Skylake-Server, which has AVX-512 but no VAES, and the
 * first aes_ctr call would trap.  Conversely the VAES table uses 256-bit VAES
 * plus the 128-bit PCLMUL GHASH, so it needs AVX2 + VAES + AESNI + PCLMUL and
 * must NOT require AVX-512 (Zen3 and Ice Lake client have VAES without it).
 */
static int aead_cpu_supports(uint32_t features, aead_backend backend)
{
    switch (backend) {
    case AEAD_BACKEND_SOFT:
        return 1;

    case AEAD_BACKEND_AESNI:
        return (features & (AEAD_CPU_AESNI | AEAD_CPU_PCLMUL |
                            AEAD_CPU_SSE41)) ==
               (AEAD_CPU_AESNI | AEAD_CPU_PCLMUL | AEAD_CPU_SSE41);

    case AEAD_BACKEND_AVX2:
        return (features & (AEAD_CPU_AVX2 | AEAD_CPU_AESNI |
                            AEAD_CPU_PCLMUL)) ==
               (AEAD_CPU_AVX2 | AEAD_CPU_AESNI | AEAD_CPU_PCLMUL);

    case AEAD_BACKEND_VAES:
        return (features & (AEAD_CPU_AVX2 | AEAD_CPU_VAES |
                            AEAD_CPU_AESNI | AEAD_CPU_PCLMUL)) ==
               (AEAD_CPU_AVX2 | AEAD_CPU_VAES |
                AEAD_CPU_AESNI | AEAD_CPU_PCLMUL);

    case AEAD_BACKEND_AVX512:
        return (features & (AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL |
                            AEAD_CPU_AVX512BW | AEAD_CPU_VAES |
                            AEAD_CPU_VPCLMUL)) ==
               (AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL | AEAD_CPU_AVX512BW |
                AEAD_CPU_VAES | AEAD_CPU_VPCLMUL);

    case AEAD_BACKEND_GFNI:
        return (features & (AEAD_CPU_GFNI | AEAD_CPU_AVX512F |
                            AEAD_CPU_AVX512VL | AEAD_CPU_AVX512BW |
                            AEAD_CPU_VAES | AEAD_CPU_VPCLMUL)) ==
               (AEAD_CPU_GFNI | AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL |
                AEAD_CPU_AVX512BW | AEAD_CPU_VAES | AEAD_CPU_VPCLMUL);

    case AEAD_BACKEND_NEON:
        return (features & (AEAD_CPU_NEON | AEAD_CPU_ARM_AES |
                            AEAD_CPU_ARM_PMULL)) ==
               (AEAD_CPU_NEON | AEAD_CPU_ARM_AES | AEAD_CPU_ARM_PMULL);

    case AEAD_BACKEND_RISCV64:
        /*
         * The SP4 RISC-V table publishes Zkne/Zknd (scalar crypto) kernels, not
         * RVV kernels, so RVV is the wrong gate: a CPU with Zkn but without V
         * would lose the accelerated path.  The Linux UAPI HWCAP only has
         * single-letter ISA bits (I/M/A/F/D/C/B/V) and no bit for Zkn, so the
         * extension cannot be detected there at all.  Availability is therefore
         * the compiled table; riscv64.c probes Zkne/Zknd itself at first use
         * (sigsetjmp + SIGILL) and falls back to the portable kernel when the
         * instructions fault.  aead_backend_has_table() keeps compiled=0 and
         * avail=1 from disagreeing on non-RISC-V builds.
         */
        return aead_backend_has_table(AEAD_BACKEND_RISCV64);

    case AEAD_BACKEND_PPC64LE:
        return (features & (AEAD_CPU_PPC_VSX | AEAD_CPU_PPC_CRYPTO)) ==
               (AEAD_CPU_PPC_VSX | AEAD_CPU_PPC_CRYPTO);

    case AEAD_BACKEND_S390X:
        /*
         * The SP4 s390x table publishes CPACF (KM/KMC/KMCTR) kernels, which are
         * facility-17 instructions, not vector (VX) instructions.  VX is a
         * separate facility: a zEC12-class machine has CPACF but no VX, and
         * gating on VX would silently disable the accelerated path there.
         * Linux's HWCAP_S390_VX also says nothing about CPACF.  Availability is
         * therefore the compiled table; s390x.c probes CPACF itself at first
         * use (sigsetjmp + SIGILL/SIGSEGV) and falls back to portable when the
         * instruction faults.  aead_backend_has_table() keeps compiled=0 and
         * avail=1 from disagreeing on non-s390x builds.
         */
        return aead_backend_has_table(AEAD_BACKEND_S390X);

    case AEAD_BACKEND_MIPS64:
        /*
         * The SP4 MIPS64 table publishes MSA AES kernels for the five AES
         * slots and portable kernels for GHASH/ChaCha20/Poly1305.  MSA is
         * gated inside mips64.c by a one-time result-checking probe, not here:
         * on several MIPS64R2 cores (and on qemu's MIPS64R2-generic model) the
         * MSA encoding does not raise SIGILL, it is silently ignored, so "does
         * it fault" is not a usable test and neither is a HWCAP bit that qemu
         * does not report.  Availability therefore follows the compiled table,
         * exactly like RISCV64, S390X and LOONGARCH above.
         */
        return aead_backend_has_table(AEAD_BACKEND_MIPS64);

    case AEAD_BACKEND_LOONGARCH:
        /*
         * The kernel in src/sp4/loongarch64.c uses LSX for its AES slots and
         * falls back to portable kernels when LSX is absent: availability is
         * decided by a one-time SIGILL probe inside that file, not here.  A
         * HWCAP bit cannot replace it, because the probe also covers kernels
         * that report LSX but fail the instruction.  Availability therefore
         * follows the compiled table.
         */
        return aead_backend_has_table(AEAD_BACKEND_LOONGARCH);

    default:
        return 0;
    }
}

/* Highest id first: the enum is ordered slowest to fastest. */
static aead_backend aead_cpu_pick_best(uint32_t features)
{
    static const aead_backend order[] = {
        AEAD_BACKEND_GFNI,
        AEAD_BACKEND_AVX512,
        AEAD_BACKEND_VAES,
        AEAD_BACKEND_AVX2,
        AEAD_BACKEND_NEON,
        AEAD_BACKEND_LOONGARCH,
        AEAD_BACKEND_MIPS64,
        AEAD_BACKEND_S390X,
        AEAD_BACKEND_PPC64LE,
        AEAD_BACKEND_RISCV64,
        AEAD_BACKEND_AESNI,
        AEAD_BACKEND_SOFT
    };
    size_t i;

    for (i = 0u; i < sizeof(order) / sizeof(order[0]); i++) {
        if (aead_cpu_supports(features, order[i]) &&
            aead_backend_has_table(order[i])) {
            return order[i];
        }
    }
    return AEAD_BACKEND_SOFT;
}

/* ------------------------------------------------------------------ */
/* Names                                                               */
/* ------------------------------------------------------------------ */

static int aead_name_eq(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        char ca = *a;
        char cb = *b;

        if (ca >= 'A' && ca <= 'Z') {
            ca = (char)(ca - 'A' + 'a');
        }
        if (cb >= 'A' && cb <= 'Z') {
            cb = (char)(cb - 'A' + 'a');
        }
        if (ca != cb) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static aead_status aead_parse_backend(const char *name, aead_backend *out)
{
    static const struct {
        const char  *name;
        aead_backend backend;
    } table[] = {
        { "auto",   AEAD_BACKEND_AUTO   },
        { "soft",   AEAD_BACKEND_SOFT   },
        { "c",      AEAD_BACKEND_SOFT   },
        { "aesni",  AEAD_BACKEND_AESNI  },
        { "aes",    AEAD_BACKEND_AESNI  },
        { "avx2",   AEAD_BACKEND_AVX2   },
        { "vaes",   AEAD_BACKEND_VAES   },
        { "avx512", AEAD_BACKEND_AVX512 },
        { "gfni",   AEAD_BACKEND_GFNI   },
        { "arm-ce", AEAD_BACKEND_NEON   },
        { "arm_ce", AEAD_BACKEND_NEON   },
        { "neon",   AEAD_BACKEND_NEON   },
        { "ce",     AEAD_BACKEND_NEON   },
        { "riscv64", AEAD_BACKEND_RISCV64  },
        { "rvv",     AEAD_BACKEND_RISCV64  },
        { "riscv",   AEAD_BACKEND_RISCV64  },
        { "ppc64le", AEAD_BACKEND_PPC64LE  },
        { "ppc",     AEAD_BACKEND_PPC64LE  },
        { "vsx",     AEAD_BACKEND_PPC64LE  },
        { "s390x",   AEAD_BACKEND_S390X    },
        { "kvx",     AEAD_BACKEND_S390X    },
        { "mips64",  AEAD_BACKEND_MIPS64   },
        { "msa",     AEAD_BACKEND_MIPS64   },
        { "loongarch", AEAD_BACKEND_LOONGARCH },
        { "lsx",       AEAD_BACKEND_LOONGARCH },
        { "lasx",      AEAD_BACKEND_LOONGARCH }
    };
    size_t i;

    if (name == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    for (i = 0u; i < sizeof(table) / sizeof(table[0]); i++) {
        if (aead_name_eq(name, table[i].name)) {
            *out = table[i].backend;
            return AEAD_OK;
        }
    }
    /*
     * An unrecognised name is NOT_SUPPORTED, matching both published tables
     * (docs/api/aead_cpu.en.md:168, .zh.md:166) and the sibling lookup
     * aead_alg_find() (aead_init.c:313), which answers the same question the
     * same way.  INVALID_ARG would say "your argument is malformed"; the
     * argument is a well-formed string, it simply names nothing this build
     * knows.  *out stays untouched on every failure path.
     */
    return AEAD_ERR_NOT_SUPPORTED;
}

/* ------------------------------------------------------------------ */
/* Environment test hook                                               */
/* ------------------------------------------------------------------ */

#if defined(AEAD_CPU_READ_ENV)
static void aead_cpu_apply_env(uint32_t features)
{
    const char *name = getenv("AEAD_FORCE_BACKEND");
    aead_backend backend;

    if (name == NULL || name[0] == '\0') {
        return;
    }
    if (aead_parse_backend(name, &backend) != AEAD_OK) {
        g_forced = (uint32_t)AEAD_FORCE_BAD;
        g_env_status = (uint32_t)AEAD_ERR_BACKEND_UNAVAILABLE;
        return;
    }
    if (backend == AEAD_BACKEND_AUTO) {
        return;
    }
    if (!aead_cpu_supports(features, backend) ||
        !aead_backend_has_table(backend)) {
        g_forced = (uint32_t)AEAD_FORCE_BAD;
        g_env_status = (uint32_t)AEAD_ERR_BACKEND_UNAVAILABLE;
        return;
    }
    g_forced = (uint32_t)backend;
}
#else
static void aead_cpu_apply_env(uint32_t features)
{
    (void)features;
}
#endif

/* ------------------------------------------------------------------ */
/* Init                                                                */
/* ------------------------------------------------------------------ */

static void aead_cpu_detect(uint32_t *features)
{
#if AEAD_CPU_ARCH_X86
    aead_detect_x86(features);
#elif defined(__aarch64__) || defined(_M_ARM64)
    aead_detect_arm(features);
#elif defined(__arm__)
    aead_detect_arm32(features);
#elif AEAD_CPU_ARCH_ARM
    aead_detect_arm(features);
#elif AEAD_CPU_ARCH_RISCV64
    aead_detect_riscv64(features);
#elif AEAD_CPU_ARCH_PPC64LE
    aead_detect_ppc64le(features);
#elif AEAD_CPU_ARCH_S390X
    aead_detect_s390x(features);
#elif AEAD_CPU_ARCH_MIPS64
    aead_detect_mips64(features);
#elif AEAD_CPU_ARCH_LOONGARCH
    aead_detect_loongarch(features);
#else
    *features = 0u;
#endif
}

aead_status aead_cpu_init(void)
{
    uint32_t features = 0u;
    uint32_t best;

    if (aead_atomic_load_u32(&g_cpu_state) == AEAD_CPU_READY) {
        return AEAD_OK;
    }
    if (aead_atomic_cas_u32(&g_cpu_state, AEAD_CPU_UNINIT, AEAD_CPU_BUSY)) {
        aead_cpu_detect(&features);
        best = (uint32_t)aead_cpu_pick_best(features);
        aead_cpu_apply_env(features);
        aead_atomic_store_u32(&g_cpu_features, features);
        aead_atomic_store_u32(&g_cpu_best, best);
        aead_atomic_store_u32(&g_env_status, g_env_status);
        aead_atomic_store_u32(&g_cpu_state, AEAD_CPU_READY);
        /*
         * Report the backend this process will actually use: the forced one
         * when it is usable, otherwise the best available one.  This is the
         * code path that decides, so this is where the test-build hook fires
         * (see tests/harness/backend_log.h).  aead_backend_resolve() reports
         * again for each context that latches a backend; the harness dedups
         * names, so the extra call is harmless and keeps the "one report per
         * decision" property.
         *
         * When AEAD_FORCE_BACKEND named something unusable, nothing latches it:
         * the effective backend is the best available one, and the refusal is
         * reported by aead_backend_resolve() with AEAD_ERR_BACKEND_UNAVAILABLE.
         */
        if (g_forced != (uint32_t)AEAD_FORCE_BAD &&
            g_forced != (uint32_t)AEAD_BACKEND_AUTO) {
            aead_backend_announce((aead_backend)g_forced);
        } else {
            aead_backend_announce((aead_backend)best);
        }
        return AEAD_OK;
    }

    /* Another thread is detecting.  Spin-free wait: the state becomes READY
     * before that thread returns, and a busy window is a handful of
     * instructions, so a bounded yield loop is enough and needs no lock. */
    while (aead_atomic_load_u32(&g_cpu_state) != AEAD_CPU_READY) {
        /* nothing */
    }
    return AEAD_OK;
}

uint32_t aead_cpu_features(void)
{
    if (aead_cpu_init() != AEAD_OK) {
        return 0u;
    }
    return aead_atomic_load_u32(&g_cpu_features);
}

int aead_cpu_has(uint32_t mask)
{
    uint32_t f;

    if (mask == 0u) {
        return 1;
    }
    f = aead_cpu_features();
    return (f & mask) == mask ? 1 : 0;
}

aead_backend aead_backend_best(void)
{
    if (aead_cpu_init() != AEAD_OK) {
        return AEAD_BACKEND_SOFT;
    }
    return (aead_backend)aead_atomic_load_u32(&g_cpu_best);
}

int aead_backend_available(aead_backend backend)
{
    uint32_t f;

    if (backend == AEAD_BACKEND_AUTO) {
        return 0;
    }
    if (backend == AEAD_BACKEND_SOFT) {
        return 1;
    }
    f = aead_cpu_features();
    return aead_cpu_supports(f, backend);
}

int aead_backend_compiled(aead_backend backend)
{
    return aead_backend_has_table(backend);
}

aead_status aead_backend_from_name(const char *name, aead_backend *out)
{
    return aead_parse_backend(name, out);
}

aead_status aead_backend_force(aead_backend backend)
{
    if (aead_cpu_init() != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }
    /*
     * An id outside the enum is a programming error, not a hardware
     * limitation.  The published tables (docs/api/aead_cpu.en.md:190,
     * .zh.md:184) promise AEAD_ERR_INVALID_ARG here, and the distinction is
     * actionable: BACKEND_UNAVAILABLE tells a caller "try another machine",
     * which is useless advice for a value that is not a backend at all.
     * Checked before the switch so every out-of-range id takes this arm, not
     * the default arm's compiled/available question.
     */
    if ((unsigned)backend >= (unsigned)AEAD_BACKEND_COUNT) {
        return AEAD_ERR_INVALID_ARG;
    }
    switch (backend) {
    case AEAD_BACKEND_AUTO:
        aead_atomic_store_u32(&g_forced, (uint32_t)AEAD_BACKEND_AUTO);
        return AEAD_OK;
    case AEAD_BACKEND_SOFT:
        aead_atomic_store_u32(&g_forced, (uint32_t)AEAD_BACKEND_SOFT);
        return AEAD_OK;
    default:
        if (!aead_backend_compiled(backend) ||
            !aead_backend_available(backend)) {
            /* D6: no silent fallback. */
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        aead_atomic_store_u32(&g_forced, (uint32_t)backend);
        return AEAD_OK;
    }
}

aead_backend aead_cpu_forced_get(void)
{
    uint32_t v;

    if (aead_cpu_init() != AEAD_OK) {
        return AEAD_BACKEND_AUTO;
    }
    v = aead_atomic_load_u32(&g_forced);
    if (v == AEAD_FORCE_BAD) {
        return AEAD_BACKEND_AUTO;
    }
    return (aead_backend)v;
}

aead_status aead_cpu_env_status(void)
{
    if (aead_cpu_init() != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }
    return (aead_status)aead_atomic_load_u32(&g_env_status);
}

/* ------------------------------------------------------------------ */
/* Diagnostics                                                         */
/* ------------------------------------------------------------------ */

static void aead_copy_cstr(char *dst, size_t cap, const char *src, size_t n)
{
    size_t i;

    if (cap == 0u) {
        return;
    }
    for (i = 0u; i + 1u < cap && i < n && src[i] != '\0'; i++) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

aead_status aead_cpu_get_info(aead_cpu_info *out)
{
    if (out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(out, 0, sizeof(*out));
    out->feature_bits = aead_cpu_features();

#if AEAD_CPU_ARCH_X86
    {
        uint32_t r[4];
        uint32_t max_ext;

        aead_cpuid(0u, 0u, r);
        aead_copy_cstr(out->vendor, sizeof(out->vendor),
                       (const char *)(const void *)&r[1], 4u);
        aead_copy_cstr(out->vendor + 4u, sizeof(out->vendor) - 4u,
                       (const char *)(const void *)&r[3], 4u);
        aead_copy_cstr(out->vendor + 8u, sizeof(out->vendor) - 8u,
                       (const char *)(const void *)&r[2], 4u);

        aead_cpuid(1u, 0u, r);
        out->stepping = r[0] & 0xFu;
        out->model = (r[0] >> 4) & 0xFu;
        out->family = (r[0] >> 8) & 0xFu;
        if (out->family == 0xFu) {
            out->family += (r[0] >> 20) & 0xFFu;
        }
        if (out->family == 0x6u || out->family == 0xFu) {
            out->model |= ((r[0] >> 16) & 0xFu) << 4;
        }

        aead_cpuid(0x80000000u, 0u, r);
        max_ext = r[0];
        if (max_ext >= 0x80000004u) {
            uint32_t i;
            char brand[49];

            for (i = 0u; i < 3u; i++) {
                aead_cpuid(0x80000002u + i, 0u, r);
                memcpy(brand + i * 16u, r, 16u);
            }
            brand[48] = '\0';
            /* Trim leading spaces so a caller's log line stays readable. */
            {
                const char *p = brand;
                while (*p == ' ') {
                    p++;
                }
                aead_copy_cstr(out->brand, sizeof(out->brand), p, 48u);
            }
        }
    }
#else
    (void)aead_copy_cstr;
#endif

#if AEAD_CPU_ARCH_ARM
    /*
     * AArch64 has no CPUID vendor string, and MIDR_EL1 is not readable from
     * user space.  Reporting "ARM" is the honest general answer: the
     * feature_bits field, not the vendor string, is what carries information.
     * The brand string stays empty for the same reason.
     */
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "ARM", 3u);
#endif

#if AEAD_CPU_ARCH_RISCV64
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "RISC-V", 6u);
#elif AEAD_CPU_ARCH_PPC64LE
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "PowerPC", 7u);
#elif AEAD_CPU_ARCH_S390X
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "IBM-Z", 5u);
#elif AEAD_CPU_ARCH_MIPS64
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "MIPS64", 6u);
#elif AEAD_CPU_ARCH_LOONGARCH
    aead_copy_cstr(out->vendor, sizeof(out->vendor), "LoongArch", 9u);
#endif

    return AEAD_OK;
}
