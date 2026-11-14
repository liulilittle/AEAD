/*
 * bench_mldsa.c -- ML-DSA cycle counts (median of 9), keygen/sign/verify.
 *
 * Not part of the CTest suite; a manual probe.  Uses the harness TSC/CNTVCT
 * helper (aead_cycles_now), so the numbers are cycle counts on x86-64 and
 * AArch64 and unavailable elsewhere.
 *
 * Signing is a rejection loop, so its cost is a distribution rather than a
 * constant; the median of nine runs is reported, which is what the reference
 * figures for optimised C implementations quote.
 *
 * Build (from the repository root, after scripts/build-wsl.sh):
 *   gcc -std=c99 -O3 -DNDEBUG -Iinclude -Itests/harness \
 *       -o bench_mldsa tests/pq/bench_mldsa.c tests/harness/hexio.c \
 *       build/wsl-release-native/libaead.a
 */
#include "aead/aead_pq_sig.h"
#include "hexio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BENCH_RUNS 9
#define MAX_PK     2592u
#define MAX_SK     4896u
#define MAX_SIG    4627u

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

static void bench(aead_pq_sig_alg alg, const char *tag)
{
    static uint8_t pk[MAX_PK];
    static uint8_t sk[MAX_SK];
    static uint8_t sig[MAX_SIG];
    static uint8_t msg[64];
    uint8_t xi[32];
    uint8_t rnd[32];
    size_t pk_len = aead_pq_sig_public_key_bytes(alg);
    size_t sk_len = aead_pq_sig_secret_key_bytes(alg);
    size_t sig_len = 0u;
    uint64_t t[BENCH_RUNS];
    unsigned i;
    uint64_t c;

    memset(xi, 1, sizeof(xi));
    memset(rnd, 2, sizeof(rnd));
    memset(msg, 3, sizeof(msg));

    for (i = 0; i < BENCH_RUNS; i++) {
        c = aead_cycles_now();
        (void)aead_pq_mldsa_keygen_derand(alg, xi, pk, sizeof(pk), sk,
                                         sizeof(sk));
        t[i] = aead_cycles_now() - c;
    }
    printf("%-12s keygen  %8llu cycles\n", tag,
           (unsigned long long)median(t));

    (void)aead_pq_mldsa_sign_derand(alg, sk, sk_len, msg, sizeof(msg), NULL,
                                    0u, rnd, sig, sizeof(sig), &sig_len);
    for (i = 0; i < BENCH_RUNS; i++) {
        c = aead_cycles_now();
        (void)aead_pq_mldsa_sign_derand(alg, sk, sk_len, msg, sizeof(msg),
                                        NULL, 0u, rnd, sig, sizeof(sig),
                                        &sig_len);
        t[i] = aead_cycles_now() - c;
    }
    printf("%-12s sign    %8llu cycles\n", tag,
           (unsigned long long)median(t));

    for (i = 0; i < BENCH_RUNS; i++) {
        c = aead_cycles_now();
        (void)aead_pq_mldsa_verify(alg, pk, pk_len, msg, sizeof(msg), NULL,
                                   0u, sig, sig_len);
        t[i] = aead_cycles_now() - c;
    }
    printf("%-12s verify  %8llu cycles\n", tag,
           (unsigned long long)median(t));
}

int main(void)
{
    if (!aead_cycles_available()) {
        printf("no cycle counter on this target\n");
        return 0;
    }
    bench(AEAD_PQ_SIG_MLDSA_44, "ML-DSA-44");
    bench(AEAD_PQ_SIG_MLDSA_65, "ML-DSA-65");
    bench(AEAD_PQ_SIG_MLDSA_87, "ML-DSA-87");
    return 0;
}
