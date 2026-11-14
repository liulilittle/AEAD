/*
 * bench_des_ossl.c -- same-process, interleaved A/B/B/A DES-EDE3 comparison
 * against OpenSSL 3.0.13 EVP.
 *
 * Methodology (`.opencode/measurement.md`):
 *   - TSC only.  The core clock on this host drifts, so a cpb derived from a
 *     separately measured frequency ratio is not comparable.
 *   - Same process, interleaved A/B/B/A, median of 9 rounds, min/median/max.
 *   - 8 KiB and 64 KiB only.
 *   - Warm-up passes before the first timed round.
 *
 * A is our implementation and B is OpenSSL in the first pair; the second pair
 * swaps the roles (soft vs OpenSSL) so the two ratios are measured on the same
 * buffers and the same process.
 *
 * Build (from the repository root):
 *   gcc -O3 -std=c99 -Iinclude -Isrc/core -Isrc/x86 \
 *       -o bench_des_ossl tests/x86/bench_des_ossl.c \
 *       build/sp26-des/libaead.a -lcrypto
 * Run:
 *   taskset -c 2 ./bench_des_ossl
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <aead/aead_des.h>

#include <openssl/evp.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROUNDS 9
#define NSIZES 2

static const size_t g_sizes[NSIZES] = { 8192u, 65536u };

static uint8_t g_in[65536];
static uint8_t g_out[65536];
static uint8_t g_key[24];

static uint64_t rdtsc(void)
{
    uint32_t lo;
    uint32_t hi;

    __asm__ __volatile__("lfence\n\trdtsc" : "=a"(lo), "=d"(hi) :: "memory");
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;

    return (x < y) ? -1 : (x > y) ? 1 : 0;
}

typedef struct impl {
    const char *name;
    void (*run)(void *ctx, size_t len);
    void *ctx;
} impl;

typedef struct stats {
    double min_cpb;
    double med_cpb;
    double max_cpb;
} stats;

/*
 * Interleaved A/B/B/A measurement.  Both implementations see the same buffers
 * and the same process; each round produces one sample per implementation and
 * the reported value is the median over ROUNDS.
 */
static void measure_abba(const impl *a, const impl *b, size_t len, stats *sa,
                         stats *sb)
{
    double va[ROUNDS];
    double vb[ROUNDS];
    unsigned i;

    for (i = 0u; i < 3u; i++) {
        a->run(a->ctx, len);
        b->run(b->ctx, len);
    }
    for (i = 0u; i < ROUNDS; i++) {
        uint64_t ca = 0u;
        uint64_t cb = 0u;
        unsigned reps = 0u;

        while (ca + cb < 20000000u && reps < 100000u) {
            uint64_t t0 = rdtsc();
            uint64_t t1;
            uint64_t t2;
            uint64_t t3;
            uint64_t t4;

            a->run(a->ctx, len);
            t1 = rdtsc();
            b->run(b->ctx, len);
            t2 = rdtsc();
            b->run(b->ctx, len);
            t3 = rdtsc();
            a->run(a->ctx, len);
            t4 = rdtsc();
            ca += (t1 - t0) + (t4 - t3);
            cb += (t2 - t1) + (t3 - t2);
            reps++;
        }
        va[i] = (double)ca / (2.0 * (double)reps * (double)len);
        vb[i] = (double)cb / (2.0 * (double)reps * (double)len);
    }
    {
        double ta[ROUNDS];
        double tb[ROUNDS];

        memcpy(ta, va, sizeof(ta));
        memcpy(tb, vb, sizeof(tb));
        qsort(ta, ROUNDS, sizeof(double), cmp_double);
        qsort(tb, ROUNDS, sizeof(double), cmp_double);
        sa->min_cpb = ta[0];
        sa->med_cpb = ta[ROUNDS / 2u];
        sa->max_cpb = ta[ROUNDS - 1u];
        sb->min_cpb = tb[0];
        sb->med_cpb = tb[ROUNDS / 2u];
        sb->max_cpb = tb[ROUNDS - 1u];
    }
}

/* ---- our accelerated EDE3 through the public API ---- */

typedef struct our_ctx {
    aead_des_ede3_key k;
} our_ctx;

static void our_run(void *v, size_t len)
{
    our_ctx *c = (our_ctx *)v;

    (void)aead_des_ede3_ecb_encrypt(&c->k, g_in, len, g_out, len);
}

/* ---- the portable per-block path, for the soft row ---- */

static void soft_run(void *v, size_t len)
{
    our_ctx *c = (our_ctx *)v;
    size_t i;

    for (i = 0u; i < len / 8u; i++) {
        (void)aead_des_ede3_encrypt_block(&c->k, g_in + 8u * i,
                                          g_out + 8u * i);
    }
}

/* ---- OpenSSL ---- */

typedef struct ossl_ctx {
    EVP_CIPHER_CTX *ctx;
} ossl_ctx;

static void ossl_run(void *v, size_t len)
{
    ossl_ctx *c = (ossl_ctx *)v;
    int outl = 0;

    (void)EVP_EncryptUpdate(c->ctx, g_out, &outl, g_in, (int)len);
}

static int ossl_setup(ossl_ctx *c)
{
    c->ctx = EVP_CIPHER_CTX_new();
    if (c->ctx == NULL) {
        return 0;
    }
    if (EVP_EncryptInit_ex(c->ctx, EVP_des_ede3_ecb(), NULL, g_key, NULL) !=
        1) {
        EVP_CIPHER_CTX_free(c->ctx);
        c->ctx = NULL;
        return 0;
    }
    EVP_CIPHER_CTX_set_padding(c->ctx, 0);
    return 1;
}

static void report_pair(const char *label, const impl *a, const impl *b,
                        const stats *sa, const stats *sb)
{
    printf("  %-10s %-10s %8.4f %8.4f %8.4f\n", label, a->name, sa->min_cpb,
           sa->med_cpb, sa->max_cpb);
    printf("  %-10s %-10s %8.4f %8.4f %8.4f   %s/%-8s = %.3fx\n", label,
           b->name, sb->min_cpb, sb->med_cpb, sb->max_cpb, a->name, b->name,
           sa->med_cpb / sb->med_cpb);
}

int main(void)
{
    size_t i;
    size_t si;

    for (i = 0u; i < sizeof(g_in); i++) {
        g_in[i] = (uint8_t)(i * 31u + 7u);
    }
    for (i = 0u; i < sizeof(g_key); i++) {
        g_key[i] = (uint8_t)(i + 1u);
    }

    printf("same-process interleaved A/B/B/A, TSC cycles/byte, median of %d\n",
           ROUNDS);
    printf("des-ede3: ours = bitsliced kernel, soft = portable per-block, "
           "openssl = OpenSSL 3.0.13 EVP\n\n");

    for (si = 0u; si < NSIZES; si++) {
        size_t len = g_sizes[si];
        our_ctx ours;
        ossl_ctx ossl;
        impl a;
        impl b;
        stats sa;
        stats sb;

        memset(&ours, 0, sizeof(ours));
        if (aead_des_ede3_init(&ours.k, g_key, sizeof(g_key)) != AEAD_OK) {
            printf("key init failed\n");
            return 1;
        }
        if (!ossl_setup(&ossl)) {
            printf("OpenSSL setup failed\n");
            return 1;
        }

        printf("== %zu bytes\n", len);
        printf("  %-10s %-10s %8s %8s %8s\n", "pair", "impl", "min",
               "median", "max");

        a.name = "ours";
        a.run = our_run;
        a.ctx = &ours;
        b.name = "openssl";
        b.run = ossl_run;
        b.ctx = &ossl;
        measure_abba(&a, &b, len, &sa, &sb);
        report_pair("ours/ossl", &a, &b, &sa, &sb);

        a.name = "soft";
        a.run = soft_run;
        a.ctx = &ours;
        b.name = "openssl";
        b.run = ossl_run;
        b.ctx = &ossl;
        measure_abba(&a, &b, len, &sa, &sb);
        report_pair("soft/ossl", &a, &b, &sa, &sb);

        EVP_CIPHER_CTX_free(ossl.ctx);
        aead_des_ede3_clear(&ours.k);
        printf("\n");
    }
    return 0;
}
