/*
 * bench_mlkem.c -- ML-KEM cycle counts (median of 9), keygen/encaps/decaps.
 *
 * Not part of the CTest suite; a manual probe.  Uses the harness TSC/CNTVCT
 * helper (aead_cycles_now), so the numbers are cycle counts on x86-64 and
 * AArch64 and unavailable elsewhere.
 *
 * Build (from the repository root, after scripts/build-wsl.sh):
 *   gcc -std=c99 -O3 -DNDEBUG -Iinclude -Itests/harness \
 *       -o bench_mlkem tests/pq/bench_mlkem.c tests/harness/hexio.c \
 *       build/wsl-release-native/libaead.a
 */
#include "aead/aead_pq.h"
#include "hexio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BENCH_RUNS 9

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

static void bench(aead_pq_kem k, const char *tag)
{
    static uint8_t pk[1568], sk[3168], ct[1568];
    uint8_t ss[32];
    uint8_t d[32], z[32], m[32];
    size_t pklen = aead_pq_kem_public_key_bytes(k);
    size_t sklen = aead_pq_kem_secret_key_bytes(k);
    size_t ctlen = aead_pq_kem_ciphertext_bytes(k);
    uint64_t t[BENCH_RUNS];
    unsigned i;
    uint64_t c;

    memset(d, 1, sizeof(d));
    memset(z, 2, sizeof(z));
    memset(m, 3, sizeof(m));

    for (i = 0; i < BENCH_RUNS; i++) {
        c = aead_cycles_now();
        (void)aead_pq_mlkem_keygen_derand(k, d, z, pk, sizeof(pk), sk,
                                         sizeof(sk));
        t[i] = aead_cycles_now() - c;
    }
    printf("%-12s keygen  %8llu cycles\n", tag,
           (unsigned long long)median(t));

    for (i = 0; i < BENCH_RUNS; i++) {
        c = aead_cycles_now();
        (void)aead_pq_mlkem_encaps_derand(k, pk, pklen, m, ct, sizeof(ct), ss);
        t[i] = aead_cycles_now() - c;
    }
    printf("%-12s encaps  %8llu cycles\n", tag,
           (unsigned long long)median(t));

    for (i = 0; i < BENCH_RUNS; i++) {
        c = aead_cycles_now();
        (void)aead_pq_mlkem_decaps(k, ct, ctlen, sk, sklen, ss);
        t[i] = aead_cycles_now() - c;
    }
    printf("%-12s decaps  %8llu cycles\n", tag,
           (unsigned long long)median(t));
}

int main(void)
{
    if (!aead_cycles_available()) {
        printf("no cycle counter on this target\n");
        return 0;
    }
    bench(AEAD_PQ_KEM_MLKEM_512, "ML-KEM-512");
    bench(AEAD_PQ_KEM_MLKEM_768, "ML-KEM-768");
    bench(AEAD_PQ_KEM_MLKEM_1024, "ML-KEM-1024");
    return 0;
}
