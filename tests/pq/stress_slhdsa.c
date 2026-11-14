/*
 * stress_slhdsa.c -- high-volume SLH-DSA round-trip probe.
 *
 * Not part of the CTest suite (registered as a manual target only).  The KAT
 * pins a handful of fixed vectors; a rare intermittent defect (a stack buffer
 * overrun, an index that only leaves its range for unusual message or context
 * lengths) shows up only over many random keys and messages.
 *
 * SLH-DSA signing is expensive -- the s parameter sets spend on the order of
 * 10^8 to 10^9 cycles per signature -- so the probe is shaped around that:
 * one key pair per parameter set, then SLH_STRESS_ROUNDS sign/verify round
 * trips with random message lengths, random context lengths, both the
 * deterministic and the hedged entry point, and a tamper check every round.
 * A second key pair is generated halfway through so key generation is covered
 * more than once without doubling the (dominant) signing cost.
 *
 * Usage: stress_slhdsa [rounds] [alg-index ...]
 *   rounds      overrides SLH_STRESS_ROUNDS (default 200)
 *   alg-index   restricts the run to the given 1-based parameter-set indexes,
 *               which lets the 12 sets be spread over several invocations.
 *   SLH_STRESS_ROUNDS also works when no positional argument is given.
 *
 * Build (from the repository root):
 *   gcc -std=c99 -O2 -Iinclude -Isrc/core -Itests/harness \
 *       -o stress_slhdsa tests/pq/stress_slhdsa.c tests/pq/pq_stubs.c \
 *       tests/harness/hexio.c src/soft/pq_slhdsa.c src/soft/pq_keccak.c \
 *       src/soft/sha256_soft.c src/soft/sha512_soft.c src/core/aead_core.c
 */
#include "aead/aead_pq_slhdsa.h"
#include "hexio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SLH_STRESS_ROUNDS 200u
#define MAX_PK            64u
#define MAX_SK            128u
#define MAX_SIG           49856u
#define MAX_MSG           1024u
#define MAX_CTX           255u

static const aead_pq_slhdsa_alg ALGS[12] = {
    AEAD_PQ_SLHDSA_SHA2_128S,  AEAD_PQ_SLHDSA_SHA2_128F,
    AEAD_PQ_SLHDSA_SHA2_192S,  AEAD_PQ_SLHDSA_SHA2_192F,
    AEAD_PQ_SLHDSA_SHA2_256S,  AEAD_PQ_SLHDSA_SHA2_256F,
    AEAD_PQ_SLHDSA_SHAKE_128S, AEAD_PQ_SLHDSA_SHAKE_128F,
    AEAD_PQ_SLHDSA_SHAKE_192S, AEAD_PQ_SLHDSA_SHAKE_192F,
    AEAD_PQ_SLHDSA_SHAKE_256S, AEAD_PQ_SLHDSA_SHAKE_256F
};

static uint8_t g_pk[MAX_PK];
static uint8_t g_sk[MAX_SK];
static uint8_t g_sig[MAX_SIG];
static uint8_t g_msg[MAX_MSG];
static uint8_t g_ctx[MAX_CTX];

static unsigned rounds_from_env(void)
{
    const char *env = getenv("SLH_STRESS_ROUNDS");
    unsigned long v;
    char *end = NULL;

    if (env == NULL || *env == '\0') {
        return SLH_STRESS_ROUNDS;
    }
    v = strtoul(env, &end, 10);
    if (end == NULL || *end != '\0' || v == 0ul || v > 100000ul) {
        return SLH_STRESS_ROUNDS;
    }
    return (unsigned)v;
}

/* Generate a fresh key pair for `alg` from the PRNG. */
static aead_status fresh_key(aead_pq_slhdsa_alg alg, aead_prng *rng)
{
    uint8_t sk_seed[32];
    uint8_t sk_prf[32];
    uint8_t pk_seed[32];
    size_t n = aead_pq_slhdsa_secret_key_bytes(alg) / 4u;

    aead_prng_bytes(rng, sk_seed, n);
    aead_prng_bytes(rng, sk_prf, n);
    aead_prng_bytes(rng, pk_seed, n);
    return aead_pq_slhdsa_keygen_derand(alg, sk_seed, sk_prf, pk_seed,
                                        g_pk, sizeof(g_pk),
                                        g_sk, sizeof(g_sk));
}

static int run(aead_pq_slhdsa_alg alg, unsigned rounds, aead_prng *rng)
{
    const char *tag = aead_pq_slhdsa_name(alg);
    size_t sk_len = aead_pq_slhdsa_secret_key_bytes(alg);
    size_t pk_len = aead_pq_slhdsa_public_key_bytes(alg);
    size_t sig_bytes = aead_pq_slhdsa_signature_bytes(alg);
    unsigned r;
    unsigned failures = 0;
    aead_status st;

    st = fresh_key(alg, rng);
    if (st != AEAD_OK) {
        printf("%s: keygen %d\n", tag, (int)st);
        return 1;
    }

    for (r = 0u; r < rounds; r++) {
        size_t msg_len = (size_t)aead_prng_below(rng, MAX_MSG + 1u);
        size_t ctx_len = (size_t)aead_prng_below(rng, MAX_CTX + 1u);
        uint8_t opt[32];
        size_t sig_len = 0u;
        size_t i;

        if (r == rounds / 2u) {
            /* Second key pair: key generation must also be stable. */
            st = fresh_key(alg, rng);
            if (st != AEAD_OK) {
                printf("%s round %u: re-keygen %d\n", tag, r, (int)st);
                failures++;
                continue;
            }
        }

        aead_prng_bytes(rng, opt, aead_pq_slhdsa_secret_key_bytes(alg) / 4u);
        aead_prng_bytes(rng, g_msg, msg_len);
        aead_prng_bytes(rng, g_ctx, ctx_len);

        st = aead_pq_slhdsa_sign_derand(alg, g_sk, sk_len, g_msg, msg_len,
                                        ctx_len ? g_ctx : NULL, ctx_len, opt,
                                        g_sig, sizeof(g_sig), &sig_len);
        if (st != AEAD_OK || sig_len != sig_bytes) {
            printf("%s round %u: sign %d len %zu\n", tag, r, (int)st, sig_len);
            failures++;
            continue;
        }
        st = aead_pq_slhdsa_verify(alg, g_pk, pk_len, g_msg, msg_len,
                                   ctx_len ? g_ctx : NULL, ctx_len, g_sig,
                                   sig_len);
        if (st != AEAD_OK) {
            printf("%s round %u: verify %d\n", tag, r, (int)st);
            failures++;
            continue;
        }

        /* One flipped bit anywhere in the signature must be rejected. */
        i = (size_t)aead_prng_below(rng, (uint64_t)sig_len);
        g_sig[i] ^= (uint8_t)(1u << (unsigned)aead_prng_below(rng, 8u));
        st = aead_pq_slhdsa_verify(alg, g_pk, pk_len, g_msg, msg_len,
                                   ctx_len ? g_ctx : NULL, ctx_len, g_sig,
                                   sig_len);
        if (st != AEAD_ERR_AUTH_FAILED) {
            printf("%s round %u: tampered signature returned %d\n",
                   tag, r, (int)st);
            failures++;
            continue;
        }

        /* Hedged signing must also verify. */
        st = aead_pq_slhdsa_sign(alg, g_sk, sk_len, g_msg, msg_len,
                                 ctx_len ? g_ctx : NULL, ctx_len, g_sig,
                                 sizeof(g_sig), &sig_len);
        if (st != AEAD_OK) {
            printf("%s round %u: hedged sign %d\n", tag, r, (int)st);
            failures++;
            continue;
        }
        st = aead_pq_slhdsa_verify(alg, g_pk, pk_len, g_msg, msg_len,
                                   ctx_len ? g_ctx : NULL, ctx_len, g_sig,
                                   sig_len);
        if (st != AEAD_OK) {
            printf("%s round %u: hedged verify %d\n", tag, r, (int)st);
            failures++;
            continue;
        }

        if ((r + 1u) % 25u == 0u) {
            printf("%-20s %u/%u rounds\n", tag, r + 1u, rounds);
            fflush(stdout);
        }
    }

    printf("%-20s %5u rounds, %u failures\n", tag, rounds, failures);
    fflush(stdout);
    return failures != 0u;
}

int main(int argc, char **argv)
{
    aead_prng rng;
    unsigned rounds = rounds_from_env();
    int selected[12];
    int i;
    int failures = 0;

    for (i = 0; i < 12; i++) {
        selected[i] = 0;
    }
    if (argc > 1) {
        char *end = NULL;
        unsigned long v = strtoul(argv[1], &end, 10);

        if (end == NULL || *end != '\0' || v == 0ul || v > 100000ul) {
            fprintf(stderr, "usage: %s [rounds] [alg-index ...]\n", argv[0]);
            return 2;
        }
        rounds = (unsigned)v;
    }
    if (argc > 2) {
        for (i = 2; i < argc; i++) {
            char *end = NULL;
            unsigned long v = strtoul(argv[i], &end, 10);

            if (end == NULL || *end != '\0' || v < 1ul || v > 12ul) {
                fprintf(stderr, "bad alg index '%s' (1..12)\n", argv[i]);
                return 2;
            }
            selected[v - 1ul] = 1;
        }
    } else {
        for (i = 0; i < 12; i++) {
            selected[i] = 1;
        }
    }

    aead_prng_seed(&rng, UINT64_C(0x534c482d44534131));
    for (i = 0; i < 12; i++) {
        if (selected[i] != 0) {
            failures += run(ALGS[i], rounds, &rng);
        }
    }
    if (failures != 0) {
        printf("stress_slhdsa: %d parameter set(s) FAILED\n", failures);
        return 1;
    }
    printf("stress_slhdsa: all selected parameter sets passed\n");
    return 0;
}
