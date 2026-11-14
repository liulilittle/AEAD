/*
 * kat_probe.c -- standalone ACVP KAT runner for SLH-DSA.
 *
 * Used by tests/pq/kat/mutate_slhdsa.sh as the discriminator for mutation
 * testing: it replays the keyGen, sigGen and sigVer vectors from
 * kat_slhdsa.h and exits non-zero on the first mismatch.  It deliberately
 * checks the KAT only (no round trip), because a round trip is self-consistent
 * under most algorithmic mutations and would not detect them.
 *
 * Usage: kat_probe [keygen|siggen|sigver|all|fast]
 */
#include "aead/aead_pq_slhdsa.h"
#include "hexio.h"

#include "kat_slhdsa.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PK   64u
#define MAX_SK   128u
#define MAX_SIG  49856u
#define MAX_MSG  8192u
#define MAX_CTX  256u
#define MAX_N    32u

static uint8_t g_pk[MAX_PK];
static uint8_t g_sk[MAX_SK];
static uint8_t g_sig[MAX_SIG];
static uint8_t g_exp[MAX_SIG];
static uint8_t g_msg[MAX_MSG];
static uint8_t g_ctx[MAX_CTX];

/* The big-endian gate runs under qemu-s390x, where an s-variant signature
 * costs tens of seconds of emulated time.  `fast` mode keeps the full keyGen
 * sweep (all twelve parameter sets, so every address layout and both hash
 * families are still covered byte for byte) and restricts sigGen/sigVer to the
 * six f parameter sets, whose signatures are the cheap ones. */
static int g_f_only;

static int is_f_variant(const char *param)
{
    size_t n = strlen(param);

    return (n != 0u && param[n - 1u] == 'f') ? 1 : 0;
}

static aead_pq_slhdsa_alg alg_by_name(const char *name)
{
    int i;

    for (i = 1; i < (int)AEAD_PQ_SLHDSA_COUNT; i++) {
        if (strcmp(aead_pq_slhdsa_name((aead_pq_slhdsa_alg)i), name) == 0) {
            return (aead_pq_slhdsa_alg)i;
        }
    }
    return AEAD_PQ_SLHDSA_NONE;
}

static int run_keygen(void)
{
    size_t i;

    for (i = 0; i < SLH_KAT_KEYGEN_COUNT; i++) {
        const slh_kat_keygen *k = &SLH_KAT_KEYGEN[i];
        aead_pq_slhdsa_alg a = alg_by_name(k->param);
        uint8_t seed[3][MAX_N];
        size_t lens[3];
        size_t sk_len = 0u;
        size_t pk_len = 0u;
        size_t n;
        int j;

        if (a == AEAD_PQ_SLHDSA_NONE) {
            printf("keygen %zu: unknown param %s\n", i, k->param);
            return 1;
        }
        n = aead_pq_slhdsa_secret_key_bytes(a) / 4u;
        if (aead_hex_decode(k->sk_seed, seed[0], MAX_N, &lens[0]) != 0 ||
            aead_hex_decode(k->sk_prf, seed[1], MAX_N, &lens[1]) != 0 ||
            aead_hex_decode(k->pk_seed, seed[2], MAX_N, &lens[2]) != 0) {
            printf("keygen %zu: seed decode failed\n", i);
            return 1;
        }
        for (j = 0; j < 3; j++) {
            if (lens[j] != n) {
                printf("keygen %zu: seed length %zu != %zu\n", i, lens[j], n);
                return 1;
            }
        }
        if (aead_pq_slhdsa_keygen_derand(a, seed[0], seed[1], seed[2],
                                         g_pk, sizeof(g_pk),
                                         g_sk, sizeof(g_sk)) != AEAD_OK) {
            printf("keygen %zu (%s tc%u): keygen failed\n", i, k->param, k->tc);
            return 1;
        }
        if (aead_hex_decode(k->pk, g_exp, sizeof(g_exp), &pk_len) != 0 ||
            memcmp(g_pk, g_exp, pk_len) != 0) {
            printf("MISMATCH keygen pk %s tc%u\n", k->param, k->tc);
            return 1;
        }
        if (aead_hex_decode(k->sk, g_exp, sizeof(g_exp), &sk_len) != 0 ||
            memcmp(g_sk, g_exp, sk_len) != 0) {
            printf("MISMATCH keygen sk %s tc%u\n", k->param, k->tc);
            return 1;
        }
    }
    printf("keygen KAT: %d vectors ok\n", (int)SLH_KAT_KEYGEN_COUNT);
    return 0;
}

static int run_siggen(void)
{
    size_t i;

    for (i = 0; i < SLH_KAT_SIGGEN_COUNT; i++) {
        const slh_kat_siggen *k = &SLH_KAT_SIGGEN[i];
        aead_pq_slhdsa_alg a = alg_by_name(k->param);
        size_t sk_len = 0u;
        size_t msg_len = 0u;
        size_t ctx_len = 0u;
        size_t sig_len = 0u;
        size_t exp_len = 0u;
        size_t n;

        if (a == AEAD_PQ_SLHDSA_NONE) {
            printf("siggen %zu: unknown param\n", i);
            return 1;
        }
        if (g_f_only != 0 && !is_f_variant(k->param)) {
            continue;
        }
        n = aead_pq_slhdsa_secret_key_bytes(a) / 4u;
        if (aead_hex_decode(k->sk, g_sk, sizeof(g_sk), &sk_len) != 0 ||
            aead_hex_decode(k->msg, g_msg, sizeof(g_msg), &msg_len) != 0 ||
            aead_hex_decode(k->ctx, g_ctx, sizeof(g_ctx), &ctx_len) != 0) {
            printf("siggen %zu: decode failed\n", i);
            return 1;
        }
        /* ACVP deterministic groups pass opt_rand = PK.seed. */
        if (aead_pq_slhdsa_sign_derand(a, g_sk, sk_len, g_msg, msg_len,
                                       g_ctx, ctx_len, &g_sk[2u * n],
                                       g_sig, sizeof(g_sig), &sig_len)
                != AEAD_OK) {
            printf("siggen %zu (%s tc%u): sign failed\n", i, k->param, k->tc);
            return 1;
        }
        if (aead_hex_decode(k->sig, g_exp, sizeof(g_exp), &exp_len) != 0) {
            printf("siggen %zu: signature decode failed\n", i);
            return 1;
        }
        if (sig_len != exp_len || memcmp(g_sig, g_exp, exp_len) != 0) {
            printf("MISMATCH siggen %s tc%u (len %zu vs %zu)\n",
                   k->param, k->tc, sig_len, exp_len);
            return 1;
        }
        if (aead_pq_slhdsa_verify(a, &g_sk[2u * n], 2u * n, g_msg, msg_len,
                                  g_ctx, ctx_len, g_sig, sig_len) != AEAD_OK) {
            printf("MISMATCH siggen verify %s tc%u\n", k->param, k->tc);
            return 1;
        }
    }
    printf("siggen KAT: %d vectors ok\n", (int)SLH_KAT_SIGGEN_COUNT);
    return 0;
}

static int run_sigver(void)
{
    size_t i;

    for (i = 0; i < SLH_KAT_SIGVER_COUNT; i++) {
        const slh_kat_sigver *k = &SLH_KAT_SIGVER[i];
        aead_pq_slhdsa_alg a = alg_by_name(k->param);
        size_t pk_len = 0u;
        size_t msg_len = 0u;
        size_t ctx_len = 0u;
        size_t sig_len = 0u;
        aead_status st;

        if (a == AEAD_PQ_SLHDSA_NONE) {
            printf("sigver %zu: unknown param\n", i);
            return 1;
        }
        if (g_f_only != 0 && !is_f_variant(k->param)) {
            continue;
        }
        if (aead_hex_decode(k->pk, g_pk, sizeof(g_pk), &pk_len) != 0 ||
            aead_hex_decode(k->msg, g_msg, sizeof(g_msg), &msg_len) != 0 ||
            aead_hex_decode(k->ctx, g_ctx, sizeof(g_ctx), &ctx_len) != 0 ||
            aead_hex_decode(k->sig, g_sig, sizeof(g_sig), &sig_len) != 0) {
            printf("sigver %zu: decode failed\n", i);
            return 1;
        }
        st = aead_pq_slhdsa_verify(a, g_pk, pk_len, g_msg, msg_len, g_ctx,
                                   ctx_len, g_sig, sig_len);
        if (k->expected_ok ? (st != AEAD_OK) : (st != AEAD_ERR_AUTH_FAILED)) {
            printf("MISMATCH sigver %s tc%u expected_ok=%d got %d\n",
                   k->param, k->tc, k->expected_ok, (int)st);
            return 1;
        }
    }
    printf("sigver KAT: %d vectors ok\n", (int)SLH_KAT_SIGVER_COUNT);
    return 0;
}

int main(int argc, char **argv)
{
    const char *what = (argc > 1) ? argv[1] : "all";

    if (strcmp(what, "fast") == 0) {
        g_f_only = 1;
        if (run_keygen() != 0 || run_siggen() != 0 || run_sigver() != 0) {
            return 1;
        }
        printf("all SLH-DSA KATs ok (fast mode: keygen all, sig f-sets only)\n");
        return 0;
    }

    if (strcmp(what, "keygen") == 0) {
        return run_keygen();
    }
    if (strcmp(what, "siggen") == 0) {
        return run_siggen();
    }
    if (strcmp(what, "sigver") == 0) {
        return run_sigver();
    }
    if (run_keygen() != 0 || run_siggen() != 0 || run_sigver() != 0) {
        return 1;
    }
    printf("all SLH-DSA KATs ok\n");
    return 0;
}
