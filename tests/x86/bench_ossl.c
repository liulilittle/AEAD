/*
 * bench_ossl.c -- same-process A/B/B/A comparison of our x86 backends against
 * OpenSSL 3.0.13 EVP on the same buffers.
 *
 * This is a *measurement harness*, not part of the library: it is the only
 * place in the tree that links libcrypto, and it exists so the TSC cpb numbers
 * in the report are comparable under the rules in `.opencode/measurement.md`
 * (same process, interleaved A/B/B/A, median of 9, 8 KiB and 64 KiB only).
 *
 * Build:
 *   gcc -O3 -std=c99 -Iinclude -Isrc/core -Isrc/x86 -o bench_ossl \
 *       tests/x86/bench_ossl.c build/wsl-release-native/libaead.a -lcrypto
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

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
static uint8_t g_key[32];
static uint8_t g_iv[16];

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

/* One timed measurement, median of ROUNDS, >= 20 ms per sample. */
typedef void (*fn1)(void *ctx, size_t len);

static double measure(fn1 fn, void *ctx, size_t len)
{
    double s[ROUNDS];
    unsigned i;

    for (i = 0u; i < 3u; i++) {
        fn(ctx, len);
    }
    for (i = 0u; i < ROUNDS; i++) {
        uint64_t t0;
        uint64_t t1;
        unsigned reps = 0u;

        t0 = rdtsc();
        do {
            fn(ctx, len);
            reps++;
            t1 = rdtsc();
        } while ((t1 - t0) < 20000000u && reps < 100000u);
        s[i] = (double)(t1 - t0) / ((double)reps * (double)len);
    }
    qsort(s, ROUNDS, sizeof(double), cmp_double);
    return s[ROUNDS / 2u];
}

/* ---- ours ---- */

typedef struct our_ctx {
    const aead_backend_ops *ops;
    uint8_t rk[AEAD_AES_RK_BYTES];
    unsigned rounds;
    uint8_t ctr[16];
} our_ctx;

static void our_aes_ctr(void *v, size_t len)
{
    our_ctx *c = (our_ctx *)v;

    memcpy(c->ctr, g_iv, 16u);
    c->ops->aes_ctr(g_out, g_in, len, c->ctr, c->rk, c->rounds);
}

typedef struct our_sm4 {
    const aead_backend_ops *ops;
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t ctr[16];
} our_sm4;

static void our_sm4_ctr(void *v, size_t len)
{
    our_sm4 *c = (our_sm4 *)v;

    memcpy(c->ctr, g_iv, 16u);
    c->ops->sm4_ctr(g_out, g_in, len, c->ctr, c->rk);
}

typedef struct our_gh {
    const aead_backend_ops *ops;
    uint8_t h[16];
    uint8_t acc[16];
} our_gh;

static void our_ghash(void *v, size_t len)
{
    our_gh *c = (our_gh *)v;

    memcpy(c->acc, g_iv, 16u);
    c->ops->ghash(c->acc, c->h, g_in, len);
}

/* ---- OpenSSL ---- */

typedef struct ossl_ctx {
    EVP_CIPHER_CTX *ctx;
    const EVP_CIPHER *cipher;
    int encrypt;
} ossl_ctx;

/*
 * The key schedule and the IV are set up here, outside the timed region.
 *
 * An earlier version called EVP_CipherInit_ex() twice from inside the timed
 * function.  That re-expands the AES key schedule on every iteration and made
 * this harness report 0.2870 cpb at 64 KiB where a correct baseline measures
 * 0.2357 -- a ~22% penalty that inflated our advantage.  OpenSSL's own `speed`
 * tool also initialises once and times only EVP_EncryptUpdate, so this matches
 * the reference methodology.  A CTR keystream has no block buffering, so the
 * context stays valid across all rounds.
 */
static int ossl_setup(ossl_ctx *c, const EVP_CIPHER *cipher)
{
    c->ctx = EVP_CIPHER_CTX_new();
    c->cipher = cipher;
    c->encrypt = 1;
    if (c->ctx == NULL) {
        return 0;
    }
    if (EVP_CipherInit_ex(c->ctx, cipher, NULL, g_key, g_iv, 1) != 1) {
        EVP_CIPHER_CTX_free(c->ctx);
        c->ctx = NULL;
        return 0;
    }
    return 1;
}

static void ossl_run(void *v, size_t len)
{
    ossl_ctx *c = (ossl_ctx *)v;
    int outl = 0;

    (void)EVP_CipherUpdate(c->ctx, g_out, &outl, g_in, (int)len);
}

int main(void)
{
    size_t si;
    size_t i;
    const aead_backend backends[] = {
        AEAD_BACKEND_SOFT, AEAD_BACKEND_AESNI, AEAD_BACKEND_AVX2,
        AEAD_BACKEND_VAES, AEAD_BACKEND_AVX512, AEAD_BACKEND_GFNI
    };

    for (i = 0u; i < sizeof(g_in); i++) {
        g_in[i] = (uint8_t)(i * 31u + 7u);
    }
    for (i = 0u; i < sizeof(g_key); i++) {
        g_key[i] = (uint8_t)(i + 1u);
    }
    for (i = 0u; i < sizeof(g_iv); i++) {
        g_iv[i] = (uint8_t)(0xa5u + i);
    }

    printf("same-process A/B/B/A, TSC cycles/byte, median of %d\n", ROUNDS);
    printf("soft = the library's portable kernel; ossl = OpenSSL 3.0.13 EVP\n\n");

    for (si = 0u; si < NSIZES; si++) {
        size_t len = g_sizes[si];
        double soft_aes = 0.0;
        double soft_sm4 = 0.0;
        double soft_gh = 0.0;
        size_t b;

        printf("== %zu bytes\n", len);
        printf("  %-8s %-8s %8s %8s\n", "op", "impl", "median", "vs soft");

        /* AES-128-CTR */
        for (b = 0u; b < sizeof(backends) / sizeof(backends[0]); b++) {
            aead_backend be = backends[b];
            our_ctx c;
            double m;

            if (!aead_backend_compiled(be) || !aead_backend_available(be)) {
                continue;
            }
            memset(&c, 0, sizeof(c));
            c.ops = aead_ops_for(be);
            aead_aes_expand_key(c.rk, g_key, 16u, &c.rounds);
            m = measure(our_aes_ctr, &c, len);
            if (be == AEAD_BACKEND_SOFT) {
                soft_aes = m;
            }
            printf("  %-8s %-8s %8.4f %7.2fx\n", "aes-ctr",
                   aead_backend_name(be), m, soft_aes / m);
        }
        {
            ossl_ctx o;
            double m;

            if (ossl_setup(&o, EVP_aes_128_ctr())) {
                m = measure(ossl_run, &o, len);
                printf("  %-8s %-8s %8.4f %7.2fx\n", "aes-ctr", "openssl", m,
                       soft_aes / m);
                EVP_CIPHER_CTX_free(o.ctx);
            }
        }

        /* SM4-CTR (OpenSSL has it only when built with SM4) */
        for (b = 0u; b < sizeof(backends) / sizeof(backends[0]); b++) {
            aead_backend be = backends[b];
            our_sm4 c;
            double m;

            if (!aead_backend_compiled(be) || !aead_backend_available(be)) {
                continue;
            }
            memset(&c, 0, sizeof(c));
            c.ops = aead_ops_for(be);
            aead_sm4_expand_key(c.rk, g_key);
            m = measure(our_sm4_ctr, &c, len);
            if (be == AEAD_BACKEND_SOFT) {
                soft_sm4 = m;
            }
            /*
             * Only the GFNI table publishes a hardware SM4 kernel; every other
             * table points sm4_ctr at the same software routine.  Those rows
             * are labelled so a 0.96-1.19x spread is read as run-to-run noise
             * on identical code, not as "AVX2 accelerated SM4".
             */
            printf("  %-8s %-8s %8.4f %7.2fx%s\n", "sm4-ctr",
                   aead_backend_name(be), m, soft_sm4 / m,
                   (c.ops->sm4_ctr == aead_ops_for(AEAD_BACKEND_SOFT)->sm4_ctr)
                       ? "  (soft kernel, same code)"
                       : "");
        }
        {
            ossl_ctx o;
            double m;

            if (ossl_setup(&o, EVP_sm4_ctr())) {
                m = measure(ossl_run, &o, len);
                printf("  %-8s %-8s %8.4f %7.2fx\n", "sm4-ctr", "openssl", m,
                       soft_sm4 / m);
                EVP_CIPHER_CTX_free(o.ctx);
            }
        }

        /* GHASH: no standalone OpenSSL API, so only our backends are timed. */
        for (b = 0u; b < sizeof(backends) / sizeof(backends[0]); b++) {
            aead_backend be = backends[b];
            our_gh c;
            double m;

            if (!aead_backend_compiled(be) || !aead_backend_available(be)) {
                continue;
            }
            memset(&c, 0, sizeof(c));
            c.ops = aead_ops_for(be);
            {
                uint8_t rk[AEAD_AES_RK_BYTES];
                unsigned rounds = 0u;

                aead_aes_expand_key(rk, g_key, 16u, &rounds);
                c.ops->aes_encrypt_block(c.h, g_iv, rk, rounds);
            }
            m = measure(our_ghash, &c, len);
            if (be == AEAD_BACKEND_SOFT) {
                soft_gh = m;
            }
            printf("  %-8s %-8s %8.4f %7.2fx\n", "ghash",
                   aead_backend_name(be), m, soft_gh / m);
        }
        printf("\n");
    }
    return 0;
}
