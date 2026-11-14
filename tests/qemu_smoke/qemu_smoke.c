/*
 * QEMU link smoke test.
 *
 * This program is deliberately independent of the aead library: it validates
 * that the qemu-user + cross-toolchain chain itself works, before any crypto
 * code exists. It prints the detected CPU features, performs a 128-bit
 * multiplication chain, and does a buffer copy, then exits 0.
 *
 * It is compiled for the baseline ISA on purpose (no -maes, no -mavx2, no
 * -march=armv8-a+crypto beyond the toolchain default) so that it must run on
 * every CPU model in scripts/qemu-matrix.sh, including -cpu qemu64 and
 * -cpu cortex-a53.
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#if defined(__x86_64__) || defined(__i386__)
#  include <cpuid.h>
#  define QEMU_SMOKE_X86 1
#elif defined(__aarch64__)
#  include <sys/auxv.h>
#  include <asm/hwcap.h>
#  define QEMU_SMOKE_ARM 1
#endif

static void print_cpu_features(void)
{
#if defined(QEMU_SMOKE_X86)
    unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;
    unsigned int max_leaf = __get_cpuid_max(0, (unsigned int *)0);

    printf("arch        : x86\n");
    if (max_leaf >= 1u && __get_cpuid(1, &eax, &ebx, &ecx, &edx) != 0) {
        printf("cpuid.1.ecx : 0x%08x\n", ecx);
        printf("  sse4.1    : %u\n", (ecx >> 19) & 1u);
        printf("  aesni     : %u\n", (ecx >> 25) & 1u);
        printf("  pclmulqdq : %u\n", (ecx >> 1) & 1u);
        printf("  avx       : %u\n", (ecx >> 28) & 1u);
    }
    if (max_leaf >= 7u) {
        unsigned int eax7 = 0, ebx7 = 0, ecx7 = 0, edx7 = 0;
        if (__get_cpuid_count(7, 0, &eax7, &ebx7, &ecx7, &edx7) != 0) {
            printf("cpuid.7.ebx : 0x%08x\n", ebx7);
            printf("  avx2      : %u\n", (ebx7 >> 5) & 1u);
            printf("  avx512f   : %u\n", (ebx7 >> 16) & 1u);
            printf("  sha       : %u\n", (ebx7 >> 29) & 1u);
            printf("cpuid.7.ecx : 0x%08x\n", ecx7);
            printf("  vaes      : %u\n", (ecx7 >> 9) & 1u);
            printf("  vpclmulqdq: %u\n", (ecx7 >> 10) & 1u);
            printf("  gfni      : %u\n", (ecx7 >> 8) & 1u);
        }
    }
#elif defined(QEMU_SMOKE_ARM)
    unsigned long hwcap = getauxval(AT_HWCAP);
    printf("arch        : aarch64\n");
    printf("hwcap       : 0x%08lx\n", hwcap);
#  ifdef HWCAP_AES
    printf("  aes       : %u\n", (hwcap & (1UL << 3)) ? 1u : 0u);
#  endif
#  ifdef HWCAP_PMULL
    printf("  pmull     : %u\n", (hwcap & (1UL << 4)) ? 1u : 0u);
#  endif
#  ifdef HWCAP_SHA1
    printf("  sha1      : %u\n", (hwcap & (1UL << 5)) ? 1u : 0u);
#  endif
#  ifdef HWCAP_SHA2
    printf("  sha2      : %u\n", (hwcap & (1UL << 6)) ? 1u : 0u);
#  endif
#  ifdef HWCAP_ASIMD
    printf("  asimd     : %u\n", (hwcap & (1UL << 1)) ? 1u : 0u);
#  endif
#else
    printf("arch        : other\n");
#endif
}

/* 64x64 -> 128 multiply built from 32-bit halves, no __int128 needed. */
static void mul64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    uint64_t a0 = a & 0xffffffffu, a1 = a >> 32;
    uint64_t b0 = b & 0xffffffffu, b1 = b >> 32;
    uint64_t p00 = a0 * b0;
    uint64_t p01 = a0 * b1;
    uint64_t p10 = a1 * b0;
    uint64_t p11 = a1 * b1;
    uint64_t mid = (p00 >> 32) + (p01 & 0xffffffffu) + (p10 & 0xffffffffu);

    *lo = (p00 & 0xffffffffu) | (mid << 32);
    *hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}

static int check_arith(void)
{
    uint64_t hi = 0, lo = 0;
    int ok = 1;

    mul64(0xffffffffffffffffULL, 0xffffffffffffffffULL, &hi, &lo);
    printf("mul   : 2^64-1 squared -> hi=0x%016llx lo=0x%016llx\n",
           (unsigned long long)hi, (unsigned long long)lo);
    if (hi != 0xfffffffffffffffeULL || lo != 0x0000000000000001ULL) {
        ok = 0;
    }

    mul64(0x0123456789abcdefULL, 0xfedcba9876543210ULL, &hi, &lo);
    printf("mul   : 0x0123456789abcdef * 0xfedcba9876543210 -> hi=0x%016llx lo=0x%016llx\n",
           (unsigned long long)hi, (unsigned long long)lo);
    if (hi != 0x0121fa00ad77d742ULL || lo != 0x2236d88fe5618cf0ULL) {
        ok = 0;
    }
    return ok;
}

static int check_copy(void)
{
    unsigned char src[1024];
    unsigned char dst[1024];
    uint32_t h = 2166136261u;
    size_t i;

    for (i = 0; i < sizeof(src); i++) {
        src[i] = (unsigned char)((i * 167u + 13u) & 0xffu);
    }
    memset(dst, 0, sizeof(dst));
    memcpy(dst, src, sizeof(src));
    if (memcmp(dst, src, sizeof(src)) != 0) {
        printf("copy  : MISMATCH\n");
        return 0;
    }
    for (i = 0; i < sizeof(dst); i++) {
        h = (h ^ (uint32_t)dst[i]) * 16777619u;
    }
    printf("copy  : 1024 bytes, fnv1a=0x%08lx\n", (unsigned long)h);
    return h == 0xd38fa5c5u;
}

int main(void)
{
    int ok = 1;

    printf("qemu smoke: start\n");
    print_cpu_features();
    ok &= check_arith();
    ok &= check_copy();
    printf("qemu smoke: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
