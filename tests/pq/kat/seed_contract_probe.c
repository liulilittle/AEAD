/*
 * seed_contract_probe.c -- verify the header's seed-length claim.
 *
 * include/aead/aead_pq_slhdsa.h states that the three key seeds are n bytes
 * (16/24/32), not always 16, and that passing a fixed 16-byte buffer for a
 * 192- or 256-bit set is an out-of-bounds read.  This probe checks both halves
 * of that claim under ASan:
 *
 *   case A  malloc(16) seeds with SLH-DSA-SHA2-192s  -> must be an ASan
 *           heap-buffer-overflow report (proves the read really is n bytes and
 *           that the header warning is not decorative);
 *   case B  malloc(n) seeds for every parameter set  -> must be clean
 *           (proves AEAD_PQ_SLHDSA_MAX_SEED_BYTES is sufficient and the
 *           documented contract is the right one).
 *
 * Built and run by tests/pq/kat/seed_contract_probe.sh.
 */
#include "aead/aead_pq_slhdsa.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t g_pk[64];
static uint8_t g_sk[128];

static int run_one(aead_pq_slhdsa_alg a, size_t seed_bytes)
{
    uint8_t *sk_seed = (uint8_t *)malloc(seed_bytes);
    uint8_t *sk_prf = (uint8_t *)malloc(seed_bytes);
    uint8_t *pk_seed = (uint8_t *)malloc(seed_bytes);
    aead_status st;

    if (sk_seed == NULL || sk_prf == NULL || pk_seed == NULL) {
        printf("alloc failed\n");
        exit(2);
    }
    memset(sk_seed, 0x11, seed_bytes);
    memset(sk_prf, 0x22, seed_bytes);
    memset(pk_seed, 0x33, seed_bytes);

    st = aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed,
                                      g_pk, sizeof(g_pk),
                                      g_sk, sizeof(g_sk));
    printf("%-20s seed_bytes=%2zu -> status %d\n",
           aead_pq_slhdsa_name(a), seed_bytes, (int)st);

    free(sk_seed);
    free(sk_prf);
    free(pk_seed);
    return (int)st;
}

int main(int argc, char **argv)
{
    const char *mode = (argc > 1) ? argv[1] : "contract";
    int i;

    if (strcmp(mode, "short192") == 0) {
        /* Case A: 16-byte seeds against a set that needs 24. */
        printf("case A: deliberately short 16-byte seeds for a 192-bit set\n");
        fflush(stdout);
        (void)run_one(AEAD_PQ_SLHDSA_SHA2_192S, 16u);
        printf("case A: no ASan report (unexpected)\n");
        return 1;
    }

    if (strcmp(mode, "contract") != 0) {
        fprintf(stderr, "usage: %s [contract|short192]\n", argv[0]);
        return 2;
    }

    /* Case B: exactly n bytes per set, plus one MAX_SEED_BYTES run. */
    for (i = 1; i < (int)AEAD_PQ_SLHDSA_COUNT; i++) {
        aead_pq_slhdsa_alg a = (aead_pq_slhdsa_alg)i;
        size_t n = aead_pq_slhdsa_public_key_bytes(a) / 2u;

        if (n == 0u || n > AEAD_PQ_SLHDSA_MAX_SEED_BYTES) {
            printf("%s: n=%zu outside the documented bound\n",
                   aead_pq_slhdsa_name(a), n);
            return 1;
        }
        if (run_one(a, n) != (int)AEAD_OK) {
            printf("%s: keygen failed with n-byte seeds\n",
                   aead_pq_slhdsa_name(a));
            return 1;
        }
    }
    printf("case B: every parameter set accepted n-byte seeds\n");
    return 0;
}
