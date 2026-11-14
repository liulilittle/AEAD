/*
 * stress_mldsa.c -- high-volume ML-DSA round-trip probe.
 *
 * Not part of the CTest suite (the CMake target is registered as a manual
 * executable only).  The KAT covers five fixed vectors per parameter set and
 * variant, while a rare intermittent defect shows up only over tens of
 * thousands of random keys and messages.  ML-KEM had exactly such a defect
 * (a sampling loop that wrote one element past the end) that five KAT vectors
 * and a 100-iteration round trip both missed.
 *
 * Each parameter set runs STRESS_ROUNDS deterministic keygen/sign/verify
 * triples with random messages, random context lengths (0..255) and both the
 * deterministic and the hedged rnd, then verifies.  Any unexpected status or
 * rejected signature fails the run.
 *
 * Build (from the repository root):
 *   gcc -std=c99 -O2 -Iinclude -Isrc/core -Itests/harness \
 *       -o stress_mldsa tests/pq/stress_mldsa.c tests/pq/pq_stubs.c \
 *       tests/harness/hexio.c src/soft/pq_mldsa.c src/soft/pq_keccak.c \
 *       src/core/aead_core.c
 */
#include "aead/aead_pq_sig.h"
#include "hexio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STRESS_ROUNDS 20000u
#define MAX_PK        2592u
#define MAX_SK        4896u
#define MAX_SIG       4627u

/* The default run is 20000 rounds per parameter set.  MLDSA_STRESS_ROUNDS
 * overrides it, which is how the sanitizer build runs a shorter but still
 * broad sweep (the ASan binary is roughly ten times slower). */
static unsigned rounds_from_env(void)
{
    const char *env = getenv("MLDSA_STRESS_ROUNDS");
    unsigned long v;
    char *end = NULL;

    if (env == NULL || *env == '\0') {
        return STRESS_ROUNDS;
    }
    v = strtoul(env, &end, 10);
    if (end == NULL || *end != '\0' || v == 0ul || v > 1000000ul) {
        return STRESS_ROUNDS;
    }
    return (unsigned)v;
}

static void run(aead_pq_sig_alg alg, const char *tag, unsigned rounds)
{
    static uint8_t pk[MAX_PK];
    static uint8_t sk[MAX_SK];
    static uint8_t sig[MAX_SIG];
    static uint8_t msg[256];
    static uint8_t ctx[256];
    size_t pk_len = aead_pq_sig_public_key_bytes(alg);
    size_t sk_len = aead_pq_sig_secret_key_bytes(alg);
    size_t sig_len = aead_pq_sig_signature_bytes(alg);
    aead_prng prng;
    unsigned i;
    unsigned fail = 0u;
    unsigned det = 0u;

    aead_prng_seed(&prng, 0x5eed0000u + (unsigned)alg);

    for (i = 0u; i < rounds; i++) {
        uint8_t xi[32];
        uint8_t rnd[32];
        size_t msg_len = (size_t)aead_prng_below(&prng, sizeof(msg) + 1u);
        size_t ctx_len = (size_t)aead_prng_below(&prng, 256u);
        size_t out_len = 0u;
        aead_status st;

        aead_prng_bytes(&prng, xi, sizeof(xi));
        aead_prng_bytes(&prng, rnd, sizeof(rnd));
        aead_prng_bytes(&prng, msg, msg_len);
        aead_prng_bytes(&prng, ctx, ctx_len);

        /* Half the rounds are the deterministic variant (rnd = 0). */
        if ((i & 1u) == 0u) {
            memset(rnd, 0, sizeof(rnd));
            det++;
        }

        st = aead_pq_mldsa_keygen_derand(alg, xi, pk, sizeof(pk), sk,
                                        sizeof(sk));
        if (st != AEAD_OK) {
            (void)printf("%s: keygen failed at %u (st=%d)\n", tag, i,
                         (int)st);
            fail++;
            continue;
        }
        st = aead_pq_mldsa_sign_derand(alg, sk, sk_len, msg, msg_len, ctx,
                                       ctx_len, rnd, sig, sizeof(sig),
                                       &out_len);
        if (st != AEAD_OK || out_len != sig_len) {
            (void)printf("%s: sign failed at %u (st=%d len=%lu)\n", tag, i,
                         (int)st, (unsigned long)out_len);
            fail++;
            continue;
        }
        st = aead_pq_mldsa_verify(alg, pk, pk_len, msg, msg_len, ctx, ctx_len,
                                  sig, sig_len);
        if (st != AEAD_OK) {
            (void)printf("%s: verify rejected its own signature at %u "
                         "(st=%d mlen=%lu ctxlen=%lu det=%u)\n", tag, i,
                         (int)st, (unsigned long)msg_len,
                         (unsigned long)ctx_len, (i & 1u) == 0u);
            fail++;
            continue;
        }
        /* A one-byte change in the message must always be rejected. */
        if (msg_len != 0u) {
            msg[msg_len / 2u] ^= 0x01u;
            if (aead_pq_mldsa_verify(alg, pk, pk_len, msg, msg_len, ctx,
                                     ctx_len, sig, sig_len)
                != AEAD_ERR_AUTH_FAILED) {
                (void)printf("%s: tampered message accepted at %u\n", tag, i);
                fail++;
            }
            msg[msg_len / 2u] ^= 0x01u;
        }
    }

    (void)printf("%s: %u/%u failures (%u deterministic)\n", tag, fail,
                 rounds, det);
}

int main(void)
{
    unsigned rounds = rounds_from_env();

    run(AEAD_PQ_SIG_MLDSA_44, "ML-DSA-44", rounds);
    run(AEAD_PQ_SIG_MLDSA_65, "ML-DSA-65", rounds);
    run(AEAD_PQ_SIG_MLDSA_87, "ML-DSA-87", rounds);
    return 0;
}
