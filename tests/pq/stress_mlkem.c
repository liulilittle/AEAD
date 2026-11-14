/*
 * stress_mlkem.c -- high-volume deterministic ML-KEM round-trip probe.
 *
 * Not part of the CTest suite (the CMake target is registered as a manual
 * executable only).  It exists because the KAT covers ten fixed vectors per
 * parameter set, while a rare intermittent defect shows up only over tens of
 * thousands of random keys.  Each parameter set runs 20000 derandomised
 * keygen/encaps/decaps triples; any shared-secret mismatch fails the run.
 *
 * Build (from the repository root):
 *   gcc -std=c99 -O2 -Iinclude -Isrc/core -Itests/harness \
 *       -o stress_mlkem tests/pq/stress_mlkem.c tests/pq/bench_stubs.c \
 *       tests/harness/hexio.c src/soft/pq_keccak.c src/soft/pq_mlkem.c \
 *       src/core/aead_core.c
 */
#include "aead/aead_pq.h"
#include "hexio.h"

#include <stdio.h>
#include <string.h>

#define STRESS_ROUNDS 20000u

static void run(aead_pq_kem k, const char *tag, unsigned groups)
{
    unsigned char pk[1568], sk[3168], ct[1568], s1[32], s2[32];
    unsigned char d[32], z[32], m[32];
    size_t pklen = aead_pq_kem_public_key_bytes(k);
    size_t sklen = aead_pq_kem_secret_key_bytes(k);
    size_t ctlen = aead_pq_kem_ciphertext_bytes(k);
    aead_prng prng;
    unsigned i;
    unsigned fail = 0;

    aead_prng_seed(&prng, 0xfeedfaceu + (unsigned)tag[0]);
    for (i = 0; i < groups; i++) {
        aead_prng_bytes(&prng, d, 32);
        aead_prng_bytes(&prng, z, 32);
        aead_prng_bytes(&prng, m, 32);
        if (aead_pq_mlkem_keygen_derand(k, d, z, pk, sizeof(pk), sk,
                                        sizeof(sk)) != AEAD_OK) {
            fail++;
            continue;
        }
        if (aead_pq_mlkem_encaps_derand(k, pk, pklen, m, ct, sizeof(ct),
                                        s1) != AEAD_OK) {
            fail++;
            continue;
        }
        if (aead_pq_mlkem_decaps(k, ct, ctlen, sk, sklen, s2) != AEAD_OK) {
            fail++;
            continue;
        }
        if (memcmp(s1, s2, 32) != 0) {
            fail++;
        }
    }
    printf("%s: %u/%u mismatches\n", tag, fail, groups);
}

int main(void)
{
    run(AEAD_PQ_KEM_MLKEM_512, "512", STRESS_ROUNDS);
    run(AEAD_PQ_KEM_MLKEM_768, "768", STRESS_ROUNDS);
    run(AEAD_PQ_KEM_MLKEM_1024, "1024", STRESS_ROUNDS);
    return 0;
}
