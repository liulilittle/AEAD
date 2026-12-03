/*
 * bench_sp4.c -- same-process A/B/B/A comparison of the SP4 backend against
 * the portable kernel, for one ISA.
 *
 * Under QEMU there is no TSC and no cycle counter, so the number printed is
 * wall-clock nanoseconds per byte, not cycles per byte.  The *ratio* between
 * the backend and the portable kernel is still meaningful: both pay the same
 * emulation overhead, so the difference reflects the kernel.  The absolute
 * value is an emulator artifact and must not be reported as hardware cpb.
 *
 * The measurement interleaves A/B/B/A and takes the median of N runs, which is
 * what docs/performance.md asks for.
 *
 * Copyright waived (CC0-1.0).
 */
/* clock_gettime() and struct timespec need POSIX.1b under -std=c99. */
#define _POSIX_C_SOURCE 199309L

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_sp4_internal.h"

#include <aead/aead.h>

#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__riscv) && (__riscv_xlen == 64)
#  define SP4_BE AEAD_BACKEND_RISCV64
#  define SP4_HAVE 1
#elif defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)
#  define SP4_BE AEAD_BACKEND_PPC64LE
#  define SP4_HAVE 1
#elif defined(__s390x__)
#  define SP4_BE AEAD_BACKEND_S390X
#  define SP4_HAVE 1
#elif defined(__mips__) && (_MIPS_SIM == _ABI64 || _MIPS_SIM == _ABIN32)
#  define SP4_BE AEAD_BACKEND_MIPS64
#  define SP4_HAVE 1
#elif defined(__loongarch__) && (__loongarch_grlen == 64)
#  define SP4_BE AEAD_BACKEND_LOONGARCH
#  define SP4_HAVE 1
#else
#  define SP4_HAVE 0
#endif

#define BUF_BYTES (64u * 1024u)
#define RUNS 9u
#define REPEAT 8u

static uint64_t now_ns(void)
{
    struct timespec ts;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0u;
    }
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a;
    uint64_t y = *(const uint64_t *)b;

    if (x < y) {
        return -1;
    }
    if (x > y) {
        return 1;
    }
    return 0;
}

static uint64_t median_u64(uint64_t v[RUNS])
{
    uint64_t s[RUNS];

    memcpy(s, v, sizeof(s));
    qsort(s, RUNS, sizeof(s[0]), cmp_u64);
    return s[RUNS / 2u];
}

static uint64_t bench_ctr(aead_backend be, const uint8_t *rk, unsigned rounds,
                          const uint8_t *in, uint8_t *out, size_t len)
{
    uint64_t t0;
    uint64_t t1;
    uint8_t ctr[16];
    unsigned r;

    aead_backend_force(be);
    t0 = now_ns();
    for (r = 0u; r < REPEAT; r++) {
        memset(ctr, 0, sizeof(ctr));
        aead_ops_for(be)->aes_ctr(out, in, len, ctr, rk, rounds);
    }
    t1 = now_ns();
    aead_backend_force(AEAD_BACKEND_AUTO);
    return (t1 - t0) / (uint64_t)(REPEAT * (unsigned)len);
}

static uint64_t bench_cbc_dec(aead_backend be, const uint8_t *rk,
                              unsigned rounds, const uint8_t *in,
                              uint8_t *out, size_t len)
{
    uint64_t t0;
    uint64_t t1;
    uint8_t iv[16];
    unsigned r;

    aead_backend_force(be);
    t0 = now_ns();
    for (r = 0u; r < REPEAT; r++) {
        memset(iv, 0, sizeof(iv));
        aead_ops_for(be)->aes_cbc_decrypt(out, in, len, iv, rk, rounds);
    }
    t1 = now_ns();
    aead_backend_force(AEAD_BACKEND_AUTO);
    return (t1 - t0) / (uint64_t)(REPEAT * (unsigned)len);
}

static uint64_t bench_chacha(aead_backend be, const uint8_t *key,
                             const uint8_t *in, uint8_t *out, size_t len)
{
    static const uint8_t nonce[12] = {
        0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x4a, 0x00, 0x00, 0x00, 0x00
    };
    uint64_t t0;
    uint64_t t1;
    unsigned r;

    aead_backend_force(be);
    t0 = now_ns();
    for (r = 0u; r < REPEAT; r++) {
        aead_ops_for(be)->chacha20_xor(out, in, len, key, nonce, 1u);
    }
    t1 = now_ns();
    aead_backend_force(AEAD_BACKEND_AUTO);
    return (t1 - t0) / (uint64_t)(REPEAT * (unsigned)len);
}

static void report(const char *what, uint64_t med_a, uint64_t med_b)
{
    printf("%-10s backend %8llu ns/B   soft %8llu ns/B   ratio %6.2fx\n",
           what, (unsigned long long)med_a, (unsigned long long)med_b,
           med_b != 0u ? (double)med_b / (double)med_a : 0.0);
}

/*
 * docs/performance.md:29-37 requires interleaved A/B/B/A sampling in one
 * process, so a clock or load change hits both sides and no number measured in
 * run X is compared against a number measured in run Y.
 *
 * The previous version ran all RUNS samples of A and only then all RUNS samples
 * of B -- exactly the pattern the document forbids -- while the file header
 * claimed A/B/B/A.  The loops below alternate the pair order every other
 * iteration, which is what makes a monotonic drift cancel within each pair.
 *
 * `order` records which side ran first in each pair so main() can verify the
 * alternation instead of trusting the code to look right.  A bench with no
 * assertion cannot show that its own sampling is wrong; that is why the check
 * exists.
 */
#define ABBA_CTR(aa, bb, order)                                              \
    do {                                                                     \
        for (i = 0u; i < RUNS; i++) {                                        \
            if ((i & 1u) == 0u) {                                            \
                order[i] = 0u;                                               \
                aa[i] = bench_ctr(SP4_BE, rk, rounds, in, out, sizeof(in));   \
                bb[i] = bench_ctr(AEAD_BACKEND_SOFT, rk, rounds, in, out,     \
                                  sizeof(in));                               \
            } else {                                                         \
                order[i] = 1u;                                               \
                bb[i] = bench_ctr(AEAD_BACKEND_SOFT, rk, rounds, in, out,     \
                                  sizeof(in));                               \
                aa[i] = bench_ctr(SP4_BE, rk, rounds, in, out, sizeof(in));   \
            }                                                                \
        }                                                                    \
    } while (0)

#define ABBA_CBC(aa, bb, order)                                              \
    do {                                                                     \
        for (i = 0u; i < RUNS; i++) {                                        \
            if ((i & 1u) == 0u) {                                            \
                order[i] = 0u;                                               \
                aa[i] = bench_cbc_dec(SP4_BE, rk, rounds, in, out,            \
                                      sizeof(in));                           \
                bb[i] = bench_cbc_dec(AEAD_BACKEND_SOFT, rk, rounds, in, out, \
                                      sizeof(in));                           \
            } else {                                                         \
                order[i] = 1u;                                               \
                bb[i] = bench_cbc_dec(AEAD_BACKEND_SOFT, rk, rounds, in, out, \
                                      sizeof(in));                           \
                aa[i] = bench_cbc_dec(SP4_BE, rk, rounds, in, out,            \
                                      sizeof(in));                           \
            }                                                                \
        }                                                                    \
    } while (0)

#define ABBA_CHACHA(aa, bb, order)                                           \
    do {                                                                     \
        for (i = 0u; i < RUNS; i++) {                                        \
            if ((i & 1u) == 0u) {                                            \
                order[i] = 0u;                                               \
                aa[i] = bench_chacha(SP4_BE, chacha_key, in, out,             \
                                     sizeof(in));                            \
                bb[i] = bench_chacha(AEAD_BACKEND_SOFT, chacha_key, in, out,  \
                                     sizeof(in));                            \
            } else {                                                         \
                order[i] = 1u;                                               \
                bb[i] = bench_chacha(AEAD_BACKEND_SOFT, chacha_key, in, out,  \
                                     sizeof(in));                            \
                aa[i] = bench_chacha(SP4_BE, chacha_key, in, out,             \
                                     sizeof(in));                            \
            }                                                                \
        }                                                                    \
    } while (0)

/* The sampling order must alternate.  A batched A-then-B run (the shape this
 * file used to have) fails here even though its numbers look plausible. */
static int order_alternates(const unsigned order[RUNS])
{
    unsigned i;

    for (i = 0u; i < RUNS; i++) {
        if (order[i] != (i & 1u)) {
            return 0;
        }
    }
    return 1;
}

#if !SP4_HAVE
int main(void)
{
    printf("sp4 bench: no SP4 backend compiled on this target\n");
    return 0;
}
#else
int main(void)
{
    static const uint8_t aes_key[16] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f
    };
    static const uint8_t chacha_key[32] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
        0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f
    };
    static uint8_t in[BUF_BYTES];
    static uint8_t out[BUF_BYTES];
    uint8_t rk[AEAD_AES_RK_BYTES];
    unsigned rounds = 0u;
    uint64_t a[RUNS];
    uint64_t b[RUNS];
    unsigned order[RUNS];
    unsigned i;
    int bad_order = 0;

    if (!aead_backend_compiled(SP4_BE) || !aead_backend_available(SP4_BE)) {
        printf("sp4 bench: backend %s not compiled/available\n",
               aead_backend_name(SP4_BE));
        return 0;
    }
    for (i = 0u; i < sizeof(in); i++) {
        in[i] = (uint8_t)(i * 31u + 7u);
    }
    aead_aes_expand_key(rk, aes_key, sizeof(aes_key), &rounds);

    printf("backend=%s  buf=%u KiB  runs=%u  repeat=%u\n",
           aead_backend_name(SP4_BE), (unsigned)(BUF_BYTES / 1024u), RUNS,
           REPEAT);

    ABBA_CTR(a, b, order);
    bad_order |= !order_alternates(order);
    report("AES-CTR", median_u64(a), median_u64(b));

    ABBA_CBC(a, b, order);
    bad_order |= !order_alternates(order);
    report("AES-CBCd", median_u64(a), median_u64(b));

    ABBA_CHACHA(a, b, order);
    bad_order |= !order_alternates(order);
    report("ChaCha20", median_u64(a), median_u64(b));

    if (bad_order != 0) {
        printf("FAIL: sampling order is not interleaved A/B/B/A"
               " (docs/performance.md:29-37)\n");
        return 1;
    }
    printf("sampling: interleaved A/B/B/A, median of %u (docs/performance.md"
           ":29-40)\n", (unsigned)RUNS);

    printf("NOTE: ns/B is QEMU host wall time, not cycles/byte.  The ratio is\n"
           "the meaningful quantity; the absolute value is an emulator artifact\n"
           "and real hardware must be measured separately.\n");
    return 0;
}
#endif
