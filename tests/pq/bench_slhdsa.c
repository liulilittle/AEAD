/*
 * bench_slhdsa.c -- SLH-DSA cycle counts (median of 9) per parameter set.
 *
 * Not part of the CTest suite; a manual probe.  Uses the harness TSC/CNTVCT
 * helper (aead_cycles_now), so the numbers are cycle counts on x86-64 and
 * AArch64 and unavailable elsewhere.
 *
 * SLH-DSA is deliberately expensive: the s parameter sets trade signature size
 * for a large number of hash calls, so a signing operation can cost on the
 * order of 10^8 cycles on a portable C implementation.  The figures below are
 * reported as measured, not normalised.
 *
 * Build (from the repository root, after scripts/build-wsl.sh):
 *   gcc -std=c99 -O3 -DNDEBUG -Iinclude -Itests/harness \
 *       -o bench_slhdsa tests/pq/bench_slhdsa.c tests/harness/hexio.c \
 *       build/wsl-release-native/libaead.a
 */
#include "aead/aead_pq_slhdsa.h"
#include "hexio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BENCH_RUNS 9
#define MAX_PK     64u
#define MAX_SK     128u
#define MAX_SIG    49856u

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a;
    uint64_t y = *(const uint64_t *)b;

    return x < y ? -1 : (x > y ? 1 : 0);
}

static uint64_t median(uint64_t t[BENCH_RUNS])
{
    qsort(t, BENCH_RUNS, sizeof(t[0]), cmp_u64);
    return t[BENCH_RUNS / 2];
}

static void bench(aead_pq_slhdsa_alg alg, const char *tag)
{
    static uint8_t pk[MAX_PK];
    static uint8_t sk[MAX_SK];
    static uint8_t sig[MAX_SIG];
    static uint8_t msg[64];
    uint8_t sk_seed[32];
    uint8_t sk_prf[32];
    uint8_t pk_seed[32];
    uint8_t opt[32];
    size_t n = aead_pq_slhdsa_secret_key_bytes(alg) / 4u;
    size_t sig_len = 0u;
    uint64_t kg[BENCH_RUNS];
    uint64_t sg[BENCH_RUNS];
    uint64_t vf[BENCH_RUNS];
    int i;
    size_t j;

    for (j = 0; j < n; j++) {
        sk_seed[j] = (uint8_t)(0x11u * (j + 1u));
        sk_prf[j] = (uint8_t)(0x22u * (j + 1u));
        pk_seed[j] = (uint8_t)(0x33u * (j + 1u));
        opt[j] = (uint8_t)(0x44u * (j + 1u));
    }
    memset(msg, 0x5a, sizeof(msg));

    for (i = 0; i < BENCH_RUNS; i++) {
        uint64_t t0, t1;

        t0 = aead_cycles_now();
        (void)aead_pq_slhdsa_keygen_derand(alg, sk_seed, sk_prf, pk_seed,
                                           pk, sizeof(pk), sk, sizeof(sk));
        t1 = aead_cycles_now();
        kg[i] = t1 - t0;

        t0 = aead_cycles_now();
        (void)aead_pq_slhdsa_sign_derand(alg, sk,
                                         aead_pq_slhdsa_secret_key_bytes(alg),
                                         msg, sizeof(msg), NULL, 0u, opt,
                                         sig, sizeof(sig), &sig_len);
        t1 = aead_cycles_now();
        sg[i] = t1 - t0;

        t0 = aead_cycles_now();
        (void)aead_pq_slhdsa_verify(alg, pk,
                                    aead_pq_slhdsa_public_key_bytes(alg),
                                    msg, sizeof(msg), NULL, 0u, sig, sig_len);
        t1 = aead_cycles_now();
        vf[i] = t1 - t0;
    }

    printf("%-20s keygen %12llu  sign %12llu  verify %12llu  (sig %zu B)\n",
           tag,
           (unsigned long long)median(kg),
           (unsigned long long)median(sg),
           (unsigned long long)median(vf),
           sig_len);
}

int main(void)
{
    static const aead_pq_slhdsa_alg ALGS[12] = {
        AEAD_PQ_SLHDSA_SHA2_128S,  AEAD_PQ_SLHDSA_SHA2_128F,
        AEAD_PQ_SLHDSA_SHA2_192S,  AEAD_PQ_SLHDSA_SHA2_192F,
        AEAD_PQ_SLHDSA_SHA2_256S,  AEAD_PQ_SLHDSA_SHA2_256F,
        AEAD_PQ_SLHDSA_SHAKE_128S, AEAD_PQ_SLHDSA_SHAKE_128F,
        AEAD_PQ_SLHDSA_SHAKE_192S, AEAD_PQ_SLHDSA_SHAKE_192F,
        AEAD_PQ_SLHDSA_SHAKE_256S, AEAD_PQ_SLHDSA_SHAKE_256F
    };
    int i;

    if (!aead_cycles_available()) {
        printf("bench_slhdsa: no cycle counter on this target\n");
        return 0;
    }
    printf("median of %d runs, cycles\n", BENCH_RUNS);
    for (i = 0; i < 12; i++) {
        bench(ALGS[i], aead_pq_slhdsa_name(ALGS[i]));
    }
    return 0;
}
