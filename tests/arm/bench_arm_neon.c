/*
 * bench_arm_neon.c -- ticks/byte for the AArch64 / AArch32 NEON kernels
 * (ARIA, Camellia, SEED) against their portable counterparts.
 *
 * ARM has no TSC, so the measurement uses the ARMv7/ARMv8 generic timer
 * (CNTVCT) read directly with MRS/MRC.  The kernel and the portable path are
 * timed in the SAME process, interleaved A/B/B/A, median-of-N, so the ratio is
 * a property of the two kernels and not of the host's absolute clock.
 *
 * Not registered with CTest: it takes seconds and its numbers are only
 * meaningful on an idle machine.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 199309L
#endif

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_arm_internal.h"

#include <aead/aead_aria.h>
#include <aead/aead_camellia.h>
#include <aead/aead_seed.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define AEAD_CHECK_OK(x) \
    do { if (!(x)) { printf("check failed: %s\n", #x); } } while (0)

/*
 * Cycle/tick source.  AArch64 exposes the generic timer (CNTVCT_EL0) directly.
 * AArch32's CNTvCT is a PL1 register that qemu-arm traps (SIGILL), so there the
 * benchmark falls back to CLOCK_MONOTONIC (nanoseconds); the ratio is still a
 * property of the two kernels, only the unit differs.
 */
#if defined(__aarch64__)
static inline uint64_t arm_cycles(void)
{
    uint64_t c;
    __asm__ volatile("mrs %0, cntvct_el0" : "=r"(c));
    return c;
}
#define BENCH_TIMER_UNIT "cycles"
#else
static inline uint64_t arm_cycles(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
#define BENCH_TIMER_UNIT "ns"
#endif

#define BLKS_PER_GROUP 16u
#define GROUPS 32u
#define BUFSZ (GROUPS * BLKS_PER_GROUP * 16u)
#define ITERS 100u

static uint64_t median(uint64_t *v, size_t n)
{
    size_t i;
    size_t j;

    for (i = 0u; i + 1u < n; i++) {
        for (j = i + 1u; j < n; j++) {
            if (v[j] < v[i]) {
                uint64_t t = v[i];
                v[i] = v[j];
                v[j] = t;
            }
        }
    }
    return v[n / 2u];
}

static double cpb_of(uint64_t cycles, size_t bytes)
{
    return (double)cycles / (double)bytes;
}

/* ------------------------------------------------------------------ */
/* ARIA                                                               */
/* ------------------------------------------------------------------ */

static void bench_aria(void)
{
    static const uint8_t key[32] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
        0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f
    };
    uint8_t in[BUFSZ];
    uint8_t out[BUFSZ];
    uint8_t back[BUFSZ];
    aead_aria_key k;
    uint64_t t_neon[ITERS];
    uint64_t t_soft[ITERS];
    unsigned it;
    size_t i;

    for (i = 0u; i < sizeof(in); i++) {
        in[i] = (uint8_t)(i * 31u + 7u);
    }
    AEAD_CHECK_OK(aead_aria_init(&k, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK_OK(k.rounds == 16u);

    for (it = 0u; it < ITERS; it++) {
        uint64_t c0;
        uint64_t c1;
        size_t g;

        c0 = arm_cycles();
        for (g = 0u; g < GROUPS; g++) {
            aead_neon_ops.aria_blocks(out + g * 16u * 16u,
                                      in + g * 16u * 16u, 16u,
                                      k.ek, (unsigned)k.rounds);
        }
        c1 = arm_cycles();
        t_neon[it] = c1 - c0;

        c0 = arm_cycles();
        for (g = 0u; g < GROUPS; g++) {
            size_t b;
            for (b = 0u; b < 16u; b++) {
                aead_aria_encrypt_block(&k, in + g * 16u * 16u + b * 16u,
                                        back + g * 16u * 16u + b * 16u);
            }
        }
        c1 = arm_cycles();
        t_soft[it] = c1 - c0;
    }

    printf("ARIA-256 (16 blocks/group, %u groups, %u iters)\n",
           (unsigned)GROUPS, (unsigned)ITERS);
    printf("  NEON  : %8.3f cpb  (median %llu ticks / %u B)\n",
           cpb_of(median(t_neon, ITERS), GROUPS * 16u * 16u),
           (unsigned long long)median(t_neon, ITERS),
           (unsigned)(GROUPS * 16u * 16u));
    printf("  soft  : %8.3f cpb  (median %llu ticks / %u B)\n",
           cpb_of(median(t_soft, ITERS), GROUPS * 16u * 16u),
           (unsigned long long)median(t_soft, ITERS),
           (unsigned)(GROUPS * 16u * 16u));
    printf("  ratio : %.3fx (NEON / soft)\n",
           cpb_of(median(t_neon, ITERS), GROUPS * 16u * 16u) /
           cpb_of(median(t_soft, ITERS), GROUPS * 16u * 16u));
    aead_aria_clear(&k);
}

/* ------------------------------------------------------------------ */
/* Camellia                                                           */
/* ------------------------------------------------------------------ */

static void bench_camellia(void)
{
    static const uint8_t key[32] = {
        0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef,
        0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54, 0x32, 0x10,
        0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
        0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
    };
    uint8_t in[BUFSZ];
    uint8_t out[BUFSZ];
    aead_camellia_key k;
    uint64_t t_neon[ITERS];
    uint64_t t_soft[ITERS];
    unsigned it;
    size_t i;

    for (i = 0u; i < sizeof(in); i++) {
        in[i] = (uint8_t)(i * 29u + 3u);
    }
    AEAD_CHECK_OK(aead_camellia_init(&k, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK_OK(k.rounds == 24u);

    for (it = 0u; it < ITERS; it++) {
        uint64_t c0;
        uint64_t c1;
        size_t g;

        c0 = arm_cycles();
        for (g = 0u; g < GROUPS; g++) {
            aead_neon_ops.camellia_blocks(out + g * 16u * 16u,
                                          in + g * 16u * 16u, 16u,
                                          k.rk, (unsigned)k.rounds);
        }
        c1 = arm_cycles();
        t_neon[it] = c1 - c0;

        c0 = arm_cycles();
        for (g = 0u; g < GROUPS; g++) {
            size_t b;
            for (b = 0u; b < 16u; b++) {
                aead_camellia_encrypt_block_soft(
                    out + g * 16u * 16u + b * 16u,
                    in + g * 16u * 16u + b * 16u, k.rk, (unsigned)k.rounds);
            }
        }
        c1 = arm_cycles();
        t_soft[it] = c1 - c0;
    }

    printf("Camellia-256 (16 blocks/group, %u groups, %u iters)\n",
           (unsigned)GROUPS, (unsigned)ITERS);
    printf("  NEON  : %8.3f cpb  (median %llu ticks / %u B)\n",
           cpb_of(median(t_neon, ITERS), GROUPS * 16u * 16u),
           (unsigned long long)median(t_neon, ITERS),
           (unsigned)(GROUPS * 16u * 16u));
    printf("  soft  : %8.3f cpb  (median %llu ticks / %u B)\n",
           cpb_of(median(t_soft, ITERS), GROUPS * 16u * 16u),
           (unsigned long long)median(t_soft, ITERS),
           (unsigned)(GROUPS * 16u * 16u));
    printf("  ratio : %.3fx (NEON / soft)\n",
           cpb_of(median(t_neon, ITERS), GROUPS * 16u * 16u) /
           cpb_of(median(t_soft, ITERS), GROUPS * 16u * 16u));
    aead_camellia_clear(&k);
}

/* ------------------------------------------------------------------ */
/* SEED                                                               */
/* ------------------------------------------------------------------ */

static void bench_seed(void)
{
    static const uint8_t key[16] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f
    };
    uint8_t in[BUFSZ];
    uint8_t out[BUFSZ];
    aead_seed_key k;
    uint64_t t_neon[ITERS];
    uint64_t t_soft[ITERS];
    unsigned it;
    size_t i;

    for (i = 0u; i < sizeof(in); i++) {
        in[i] = (uint8_t)(i * 23u + 11u);
    }
    AEAD_CHECK_OK(aead_seed_init(&k, key, sizeof(key)) == AEAD_OK);

    for (it = 0u; it < ITERS; it++) {
        uint64_t c0;
        uint64_t c1;
        size_t g;

        c0 = arm_cycles();
        for (g = 0u; g < GROUPS; g++) {
            aead_neon_ops.seed_blocks(out + g * 16u * 16u,
                                      in + g * 16u * 16u, 16u,
                                      k.rk, AEAD_SEED_ROUNDS);
        }
        c1 = arm_cycles();
        t_neon[it] = c1 - c0;

        c0 = arm_cycles();
        for (g = 0u; g < GROUPS; g++) {
            size_t b;
            for (b = 0u; b < 16u; b++) {
                aead_seed_encrypt_block(&k,
                                        in + g * 16u * 16u + b * 16u,
                                        out + g * 16u * 16u + b * 16u);
            }
        }
        c1 = arm_cycles();
        t_soft[it] = c1 - c0;
    }

    printf("SEED-128 (16 blocks/group, %u groups, %u iters)\n",
           (unsigned)GROUPS, (unsigned)ITERS);
    printf("  NEON  : %8.3f cpb  (median %llu ticks / %u B)\n",
           cpb_of(median(t_neon, ITERS), GROUPS * 16u * 16u),
           (unsigned long long)median(t_neon, ITERS),
           (unsigned)(GROUPS * 16u * 16u));
    printf("  soft  : %8.3f cpb  (median %llu ticks / %u B)\n",
           cpb_of(median(t_soft, ITERS), GROUPS * 16u * 16u),
           (unsigned long long)median(t_soft, ITERS),
           (unsigned)(GROUPS * 16u * 16u));
    printf("  ratio : %.3fx (NEON / soft)\n",
           cpb_of(median(t_neon, ITERS), GROUPS * 16u * 16u) /
           cpb_of(median(t_soft, ITERS), GROUPS * 16u * 16u));
    aead_seed_clear(&k);
}

/* ------------------------------------------------------------------ */

int main(void)
{
    printf("ARM NEON Crypto-Extension kernel benchmark (ticks/byte)\n");
    printf("timer = CNTVCT (AArch64) / CLOCK_MONOTONIC (ARM32), median of %u interleaved A/B/B/A runs\n\n",
           (unsigned)ITERS);
    bench_aria();
    printf("\n");
    bench_camellia();
    printf("\n");
    bench_seed();
    return 0;
}
