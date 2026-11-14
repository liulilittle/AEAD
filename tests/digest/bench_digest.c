/*
 * bench_digest.c -- TSC cycles/byte for every digest, interleaved with OpenSSL.
 *
 * Measurement rules (.opencode/measurement.md):
 *   - TSC cpb only; the TSC on this host is constant-rate.
 *   - Same process, alternating A/B/B/A, median of N (N >= 9).
 *   - 64 KiB buffer, so per-call setup is amortised.
 *   - 3 s busy-wait warm-up before the first timed repetition, so the core is
 *     out of its idle clock state.
 *
 * FAIRNESS RULE (this is the one that is easy to get wrong): the OpenSSL
 * baseline's EVP_MD object, EVP_MD_CTX allocation and EVP_DigestInit_ex() all
 * happen OUTSIDE the timed region.  Inside the timed region only
 * EVP_DigestUpdate() runs; EVP_DigestFinal_ex()/EVP_DigestFinalXOF() run after
 * the timer stops.  The library side is measured the same way: aead_digest_init
 * outside, aead_digest_update inside, final/squeeze outside.  Charging context
 * creation to the timed region inflates the OpenSSL ratio by ~20% and is not a
 * real speedup.
 *
 * Usage: bench_digest [size_bytes] [reps]
 */
#include <aead/aead_digest.h>

#include <openssl/evp.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#  include <intrin.h>
static uint64_t tsc_now(void) { return (uint64_t)__rdtsc(); }
#else
static uint64_t tsc_now(void)
{
    uint32_t lo;
    uint32_t hi;

    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}
#endif

/* ~3 s of dependent-add work; the result is consumed so it cannot be removed. */
static void warm_up(void)
{
    uint64_t acc = 1u;
    uint64_t n = 900000000u;
    uint64_t i;

    for (i = 0u; i < n; i++) {
        acc = acc * 6364136223846793005ull + 1442695040888963407ull;
    }
    if (acc == 0u) {
        fputs("unreachable\n", stderr);
    }
}

typedef struct bench_row {
    aead_digest_alg alg;
    const char *ossl;
} bench_row;

static const bench_row g_rows[] = {
    { AEAD_DIGEST_MD5,        "MD5" },
    { AEAD_DIGEST_SHA1,       "SHA1" },
    { AEAD_DIGEST_SHA224,     "SHA224" },
    { AEAD_DIGEST_SHA256,     "SHA256" },
    { AEAD_DIGEST_SHA384,     "SHA384" },
    { AEAD_DIGEST_SHA512,     "SHA512" },
    { AEAD_DIGEST_SHA512_224, "SHA512-224" },
    { AEAD_DIGEST_SHA512_256, "SHA512-256" },
    { AEAD_DIGEST_SHA3_224,   "SHA3-224" },
    { AEAD_DIGEST_SHA3_256,   "SHA3-256" },
    { AEAD_DIGEST_SHA3_384,   "SHA3-384" },
    { AEAD_DIGEST_SHA3_512,   "SHA3-512" },
    { AEAD_DIGEST_SHAKE128,   "SHAKE128" },
    { AEAD_DIGEST_SHAKE256,   "SHAKE256" },
    { AEAD_DIGEST_BLAKE2B,    "BLAKE2b512" },
    { AEAD_DIGEST_BLAKE2S,    "BLAKE2s256" }
};

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;

    if (x < y) {
        return -1;
    }
    if (x > y) {
        return 1;
    }
    return 0;
}

static double median(double *v, unsigned n)
{
    double *copy = (double *)malloc(sizeof(double) * n);
    double m;

    if (copy == NULL) {
        return -1.0;
    }
    memcpy(copy, v, sizeof(double) * n);
    qsort(copy, n, sizeof(copy[0]), cmp_double);
    m = copy[n / 2u];
    free(copy);
    return m;
}

/* Per-algorithm OpenSSL state, all prepared once, outside any timed region. */
typedef struct ossl_ctx {
    EVP_MD *md;
    EVP_MD_CTX *ctx;
    int is_xof;
    size_t out_cap;
} ossl_ctx;

static int ossl_prepare(ossl_ctx *o, const char *name, size_t out_cap)
{
    o->is_xof = (out_cap > 64u);
    o->out_cap = out_cap;
    o->md = EVP_MD_fetch(NULL, name, NULL);
    if (o->md == NULL) {
        return -1;
    }
    o->ctx = EVP_MD_CTX_new();
    if (o->ctx == NULL) {
        EVP_MD_free(o->md);
        return -1;
    }
    return 0;
}

static void ossl_release(ossl_ctx *o)
{
    EVP_MD_CTX_free(o->ctx);
    EVP_MD_free(o->md);
}

/* Timed region: EVP_DigestUpdate only. */
static double bench_ossl(ossl_ctx *o, const uint8_t *buf, size_t len,
                         uint8_t *out)
{
    uint64_t t0;
    uint64_t t1;
    unsigned int got = 0u;

    if (EVP_DigestInit_ex(o->ctx, o->md, NULL) != 1) {
        return -1.0;
    }
    t0 = tsc_now();
    if (EVP_DigestUpdate(o->ctx, buf, len) != 1) {
        return -1.0;
    }
    t1 = tsc_now();
    if (o->is_xof != 0) {
        (void)EVP_DigestFinalXOF(o->ctx, out, o->out_cap);
    } else {
        (void)EVP_DigestFinal_ex(o->ctx, out, &got);
    }
    return (double)(t1 - t0) / (double)len;
}

/* Timed region: aead_digest_update only. */
static double bench_ours(aead_digest_alg alg, const uint8_t *buf, size_t len,
                         uint8_t *out, size_t out_cap)
{
    aead_digest_ctx ctx;
    uint64_t t0;
    uint64_t t1;
    size_t out_len = 0u;
    int is_xof = aead_digest_out_bytes(alg) == 0u;

    if (is_xof != 0) {
        if (aead_xof_init(&ctx, alg) != AEAD_OK) {
            return -1.0;
        }
    } else if (aead_digest_init(&ctx, alg) != AEAD_OK) {
        return -1.0;
    }

    t0 = tsc_now();
    if (aead_digest_update(&ctx, buf, len) != AEAD_OK) {
        return -1.0;
    }
    t1 = tsc_now();

    if (is_xof != 0) {
        (void)aead_xof_squeeze(&ctx, out, out_cap);
    } else {
        (void)aead_digest_final(&ctx, out, out_cap, &out_len);
    }
    aead_digest_clear(&ctx);
    return (double)(t1 - t0) / (double)len;
}

int main(int argc, char **argv)
{
    size_t len = 65536u;
    unsigned reps = 9u;
    uint8_t *buf;
    uint8_t out[1024];
    size_t i;
    unsigned r;

    if (argc > 1) {
        len = (size_t)strtoul(argv[1], NULL, 10);
    }
    if (argc > 2) {
        reps = (unsigned)strtoul(argv[2], NULL, 10);
    }
    if (reps < 9u) {
        reps = 9u;
    }
    if (len < 1024u) {
        len = 1024u;
    }
    buf = (uint8_t *)malloc(len);
    if (buf == NULL) {
        fputs("out of memory\n", stderr);
        return 1;
    }
    for (i = 0u; i < len; i++) {
        buf[i] = (uint8_t)((i * 131u + 17u) & 0xFFu);
    }

    warm_up();

    printf("buffer=%zu bytes, median of %u, TSC cpb (lower is better)\n",
           len, reps);
    printf("timed region = update only on both sides; EVP ctx + init outside\n");
    printf("%-12s %10s %10s %8s\n", "algorithm", "ours", "openssl", "ratio");

    for (i = 0u; i < sizeof(g_rows) / sizeof(g_rows[0]); i++) {
        aead_digest_alg alg = g_rows[i].alg;
        size_t out_cap = aead_digest_out_bytes(alg);
        ossl_ctx oc;
        double *ours;
        double *theirs;
        double mo;
        double mt;

        if (out_cap == 0u) {
            out_cap = 512u;
        }
        if (ossl_prepare(&oc, g_rows[i].ossl, out_cap) != 0) {
            printf("%-12s (OpenSSL digest '%s' unavailable)\n",
                   aead_digest_name(alg), g_rows[i].ossl);
            continue;
        }
        ours = (double *)malloc(sizeof(double) * reps);
        theirs = (double *)malloc(sizeof(double) * reps);
        if (ours == NULL || theirs == NULL) {
            free(ours);
            free(theirs);
            ossl_release(&oc);
            continue;
        }

        for (r = 0u; r < reps; r++) {
            /* A/B/B/A: any slow drift hits both sides equally. */
            if ((r & 1u) == 0u) {
                ours[r] = bench_ours(alg, buf, len, out, out_cap);
                theirs[r] = bench_ossl(&oc, buf, len, out);
                theirs[r] = bench_ossl(&oc, buf, len, out);
                ours[r] = bench_ours(alg, buf, len, out, out_cap);
            } else {
                theirs[r] = bench_ossl(&oc, buf, len, out);
                ours[r] = bench_ours(alg, buf, len, out, out_cap);
                ours[r] = bench_ours(alg, buf, len, out, out_cap);
                theirs[r] = bench_ossl(&oc, buf, len, out);
            }
        }

        mo = median(ours, reps);
        mt = median(theirs, reps);
        printf("%-12s %10.4f %10.4f %8.2fx\n", aead_digest_name(alg), mo, mt,
               (mo > 0.0) ? (mt / mo) : 0.0);

        free(ours);
        free(theirs);
        ossl_release(&oc);
    }

    free(buf);
    return 0;
}
