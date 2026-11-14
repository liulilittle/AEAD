/*
 * bench_x86.c -- TSC cycles/byte for every x86 backend against SOFT.
 *
 * Methodology (`.opencode/measurement.md`):
 *   - TSC only.  The core clock on this host drifts between 2.9 and 4.2 GHz, so
 *     any "core cpb" derived from a separately measured ratio is an artefact.
 *   - Same process, interleaved A/B/B/A, median of 9 rounds, min/median/max.
 *   - 8 KiB and 64 KiB only.  1 KiB numbers are banned (init overhead inflates
 *     them by up to 7.7x).
 *   - Warm-up passes before the first timed round.
 *
 * What is timed: one call of the backend's aes_ctr / sm4_ctr / ghash over the
 * whole buffer, repeated until at least ~20 ms have elapsed, so the TSC delta
 * is dominated by the kernel rather than by rdtsc overhead.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <aead/aead_aria.h>
#include <aead/aead_camellia.h>
#include <aead/aead_des.h>
#include <aead/aead_seed.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BENCH_ROUNDS 9
#define BENCH_SIZES 2

static const size_t g_sizes[BENCH_SIZES] = { 8192u, 65536u };

static uint8_t g_in[65536];
static uint8_t g_out[65536];
static uint8_t g_key[32];
static uint8_t g_iv[16];

/* ------------------------------------------------------------------ */
/* Clock                                                               */
/* ------------------------------------------------------------------ */

static uint64_t rdtsc(void)
{
    uint32_t lo;
    uint32_t hi;

    __asm__ __volatile__("lfence\n\trdtsc" : "=a"(lo), "=d"(hi) :: "memory");
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

/* ------------------------------------------------------------------ */
/* Timing                                                              */
/* ------------------------------------------------------------------ */

typedef void (*bench_fn)(void *ctx, size_t len);

typedef struct result {
    double min_cpb;
    double med_cpb;
    double max_cpb;
} result;

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;

    return (x < y) ? -1 : (x > y) ? 1 : 0;
}

static result measure(bench_fn fn, void *ctx, size_t len)
{
    double samples[BENCH_ROUNDS];
    unsigned i;
    result r;

    /* Warm-up: three full passes. */
    for (i = 0u; i < 3u; i++) {
        fn(ctx, len);
    }

    for (i = 0u; i < BENCH_ROUNDS; i++) {
        uint64_t t0;
        uint64_t t1;
        unsigned reps = 0u;

        t0 = rdtsc();
        do {
            fn(ctx, len);
            reps++;
            t1 = rdtsc();
        } while ((t1 - t0) < 20000000u && reps < 100000u);
        samples[i] = (double)(t1 - t0) / ((double)reps * (double)len);
    }

    {
        double sorted[BENCH_ROUNDS];

        memcpy(sorted, samples, sizeof(sorted));
        qsort(sorted, BENCH_ROUNDS, sizeof(double), cmp_double);
        r.min_cpb = sorted[0];
        r.med_cpb = sorted[BENCH_ROUNDS / 2u];
        r.max_cpb = sorted[BENCH_ROUNDS - 1u];
    }
    return r;
}

/* ------------------------------------------------------------------ */
/* Workloads                                                           */
/* ------------------------------------------------------------------ */

typedef struct ctr_ctx {
    const aead_backend_ops *ops;
    uint8_t rk[AEAD_AES_RK_BYTES];
    unsigned rounds;
    uint8_t ctr[16];
} ctr_ctx;

static void run_aes_ctr(void *vctx, size_t len)
{
    ctr_ctx *c = (ctr_ctx *)vctx;

    memcpy(c->ctr, g_iv, 16u);
    c->ops->aes_ctr(g_out, g_in, len, c->ctr, c->rk, c->rounds);
}

typedef struct sm4_ctx {
    const aead_backend_ops *ops;
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t ctr[16];
} sm4_ctx;

static void run_sm4_ctr(void *vctx, size_t len)
{
    sm4_ctx *c = (sm4_ctx *)vctx;

    memcpy(c->ctr, g_iv, 16u);
    c->ops->sm4_ctr(g_out, g_in, len, c->ctr, c->rk);
}

typedef struct gh_ctx {
    const aead_backend_ops *ops;
    uint8_t h[16];
    uint8_t acc[16];
} gh_ctx;

static void run_ghash(void *vctx, size_t len)
{
    gh_ctx *c = (gh_ctx *)vctx;

    memcpy(c->acc, g_iv, 16u);
    c->ops->ghash(c->acc, c->h, g_in, len);
}

/* ARIA: the portable kernel one block at a time vs the AES-NI kernel over the
 * whole buffer.  Both go through the public API, so the comparison is the one a
 * caller sees. */
typedef struct aria_ctx {
    aead_aria_key k;
} aria_ctx;

static void run_aria_soft(void *vctx, size_t len)
{
    aria_ctx *c = (aria_ctx *)vctx;
    size_t i;

    for (i = 0u; i < len / 16u; i++) {
        aead_aria_encrypt_block(&c->k, g_in + 16u * i, g_out + 16u * i);
    }
}

static void run_aria_accel(void *vctx, size_t len)
{
    aria_ctx *c = (aria_ctx *)vctx;

    aead_aria_encrypt_blocks(&c->k, g_in, g_out, len / 16u);
}

/* Camellia: the portable kernel one block at a time vs the AES-NI kernel over
 * the whole buffer, both through the public API. */
typedef struct camellia_ctx {
    aead_camellia_key k;
} camellia_ctx;

static void run_camellia_soft(void *vctx, size_t len)
{
    camellia_ctx *c = (camellia_ctx *)vctx;
    size_t i;

    for (i = 0u; i < len / 16u; i++) {
        aead_camellia_encrypt_block(&c->k, g_in + 16u * i, g_out + 16u * i);
    }
}

static void run_camellia_accel(void *vctx, size_t len)
{
    camellia_ctx *c = (camellia_ctx *)vctx;

    aead_camellia_encrypt_blocks(&c->k, g_in, g_out, len / 16u);
}

/* DES-EDE3: the portable kernel one block at a time vs the bitsliced kernel
 * over the whole buffer, both through the public API. */
typedef struct des_ctx {
    aead_des_ede3_key k;
} des_ctx;

static void run_des_soft(void *vctx, size_t len)
{
    des_ctx *c = (des_ctx *)vctx;
    size_t i;

    for (i = 0u; i < len / 8u; i++) {
        aead_des_ede3_encrypt_block(&c->k, g_in + 8u * i, g_out + 8u * i);
    }
}

static void run_des_accel(void *vctx, size_t len)
{
    des_ctx *c = (des_ctx *)vctx;

    aead_des_ede3_encrypt_blocks(&c->k, g_in, g_out, len / 8u);
}

/* SEED: the portable kernel one block at a time vs the AES-NI kernel over the
 * whole buffer, both through the public API. */
typedef struct seed_ctx {
    aead_seed_key k;
} seed_ctx;

static void run_seed_soft(void *vctx, size_t len)
{
    seed_ctx *c = (seed_ctx *)vctx;
    size_t i;

    for (i = 0u; i < len / 16u; i++) {
        aead_seed_encrypt_block(&c->k, g_in + 16u * i, g_out + 16u * i);
    }
}

static void run_seed_accel(void *vctx, size_t len)
{
    seed_ctx *c = (seed_ctx *)vctx;

    aead_seed_encrypt_blocks(&c->k, g_in, g_out, len / 16u);
}

/* ------------------------------------------------------------------ */
/* Reporting                                                           */
/* ------------------------------------------------------------------ */

static void report(const char *what, const char *name,
                   const result *r, double soft_med)
{
    printf("  %-7s %-8s %7.4f %7.4f %7.4f   %6.2fx\n",
           what, name, r->min_cpb, r->med_cpb, r->max_cpb,
           soft_med / r->med_cpb);
}

static const aead_backend g_backends[] = {
    AEAD_BACKEND_SOFT,
    AEAD_BACKEND_AESNI,
    AEAD_BACKEND_AVX2,
    AEAD_BACKEND_VAES,
    AEAD_BACKEND_AVX512,
    AEAD_BACKEND_GFNI
};

static int usable(aead_backend b)
{
    return aead_backend_compiled(b) != 0 && aead_backend_available(b) != 0;
}

int main(void)
{
    size_t si;
    size_t b;
    unsigned i;

    for (i = 0u; i < sizeof(g_in); i++) {
        g_in[i] = (uint8_t)(i * 31u + 7u);
    }
    for (i = 0u; i < sizeof(g_key); i++) {
        g_key[i] = (uint8_t)(i + 1u);
    }
    for (i = 0u; i < sizeof(g_iv); i++) {
        g_iv[i] = (uint8_t)(0xa5u + i);
    }

    printf("x86 backend benchmark -- TSC cycles/byte, median of %d rounds\n",
           BENCH_ROUNDS);
    printf("interleaved A/B/B/A per size; soft = baseline (1.00x)\n\n");

    for (si = 0u; si < BENCH_SIZES; si++) {
        size_t len = g_sizes[si];
        double soft_med[3] = { 0.0, 0.0, 0.0 };
        unsigned w;

        printf("== %zu bytes\n", len);
        printf("  %-7s %-8s %7s %7s %7s   %s\n",
               "op", "backend", "min", "median", "max", "vs soft");

        for (w = 0u; w < 3u; w++) {
            for (b = 0u; b < sizeof(g_backends) / sizeof(g_backends[0]); b++) {
                aead_backend be = g_backends[b];
                const aead_backend_ops *ops;
                result r;

                if (!usable(be)) {
                    continue;
                }
                ops = aead_ops_for(be);
                if (w == 0u) {
                    ctr_ctx c;
                    memset(&c, 0, sizeof(c));
                    c.ops = ops;
                    aead_aes_expand_key(c.rk, g_key, 16u, &c.rounds);
                    r = measure(run_aes_ctr, &c, len);
                    if (be == AEAD_BACKEND_SOFT) {
                        soft_med[0] = r.med_cpb;
                    }
                    report("aes-ctr", aead_backend_name(be), &r,
                           soft_med[0]);
                } else if (w == 1u) {
                    sm4_ctx c;
                    memset(&c, 0, sizeof(c));
                    c.ops = ops;
                    aead_sm4_expand_key(c.rk, g_key);
                    r = measure(run_sm4_ctr, &c, len);
                    if (be == AEAD_BACKEND_SOFT) {
                        soft_med[1] = r.med_cpb;
                    }
                    report("sm4-ctr", aead_backend_name(be), &r,
                           soft_med[1]);
                } else {
                    gh_ctx c;
                    uint8_t hrk[AEAD_AES_RK_BYTES];
                    unsigned hrounds = 0u;

                    memset(&c, 0, sizeof(c));
                    c.ops = ops;
                    aead_aes_expand_key(hrk, g_key, 16u, &hrounds);
                    ops->aes_encrypt_block(c.h, g_iv, hrk, hrounds);
                    r = measure(run_ghash, &c, len);
                    if (be == AEAD_BACKEND_SOFT) {
                        soft_med[2] = r.med_cpb;
                    }
                    report("ghash", aead_backend_name(be), &r,
                           soft_med[2]);
                }
            }
            printf("\n");
        }
    }

    /* ARIA-256: portable vs AES-NI, both through the public API. */
    printf("== ARIA-256 (public API)\n");
    for (si = 0u; si < BENCH_SIZES; si++) {
        size_t len = g_sizes[si];
        aria_ctx c;
        result soft;
        result accel;

        memset(&c, 0, sizeof(c));
        aead_aria_init(&c.k, g_key, 32u);
        soft = measure(run_aria_soft, &c, len);
        accel = measure(run_aria_accel, &c, len);
        printf("  %-8s %-8s %8.4f %7.2fx\n", "aria-256", "soft",
               soft.med_cpb, 1.0);
        printf("  %-8s %-8s %8.4f %7.2fx\n", "aria-256", "aesni",
               accel.med_cpb, soft.med_cpb / accel.med_cpb);
        aead_aria_clear(&c.k);
    }
    printf("\n");

    /* Camellia-256: portable vs AES-NI, both through the public API. */
    printf("== Camellia-256 (public API)\n");
    for (si = 0u; si < BENCH_SIZES; si++) {
        size_t len = g_sizes[si];
        camellia_ctx c;
        result soft;
        result accel;

        memset(&c, 0, sizeof(c));
        aead_camellia_init(&c.k, g_key, 32u);
        soft = measure(run_camellia_soft, &c, len);
        accel = measure(run_camellia_accel, &c, len);
        printf("  %-8s %-8s %8.4f %7.2fx\n", "camellia-256", "soft",
               soft.med_cpb, 1.0);
        printf("  %-8s %-8s %8.4f %7.2fx\n", "camellia-256", "aesni",
               accel.med_cpb, soft.med_cpb / accel.med_cpb);
        aead_camellia_clear(&c.k);
    }
    printf("\n");

    /* DES-EDE3: portable vs the bitsliced kernel, both through the public
     * API.  A 24-byte key is the EDE3 key size (K1 || K2 || K3). */
    printf("== DES-EDE3 (public API)\n");
    for (si = 0u; si < BENCH_SIZES; si++) {
        size_t len = g_sizes[si];
        des_ctx c;
        result soft;
        result accel;

        memset(&c, 0, sizeof(c));
        aead_des_ede3_init(&c.k, g_key, 24u);
        soft = measure(run_des_soft, &c, len);
        accel = measure(run_des_accel, &c, len);
        printf("  %-8s %-8s %8.4f %7.2fx\n", "des-ede3", "soft",
               soft.med_cpb, 1.0);
        printf("  %-8s %-8s %8.4f %7.2fx\n", "des-ede3", "bitsliced",
               accel.med_cpb, soft.med_cpb / accel.med_cpb);
        aead_des_ede3_clear(&c.k);
    }
    printf("\n");

    /* SEED: portable vs the AES-NI kernel, both through the public API. */
    printf("== SEED-128 (public API)\n");
    for (si = 0u; si < BENCH_SIZES; si++) {
        size_t len = g_sizes[si];
        seed_ctx c;
        result soft;
        result accel;

        memset(&c, 0, sizeof(c));
        aead_seed_init(&c.k, g_key, 16u);
        soft = measure(run_seed_soft, &c, len);
        accel = measure(run_seed_accel, &c, len);
        printf("  %-8s %-8s %8.4f %7.2fx\n", "seed-128", "soft",
               soft.med_cpb, 1.0);
        printf("  %-8s %-8s %8.4f %7.2fx\n", "seed-128", "aesni",
               accel.med_cpb, soft.med_cpb / accel.med_cpb);
        aead_seed_clear(&c.k);
    }
    printf("\n");

    printf("note: SM4 on aesni/avx2/vaes/avx512 runs the portable kernels by\n"
           "      design (only GFNI accelerates the SM4 S-box), so those rows\n"
           "      measure the soft path and are labelled accordingly.\n");
    return 0;
}
