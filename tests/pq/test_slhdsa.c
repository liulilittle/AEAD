/*
 * test_slhdsa.c -- SLH-DSA (FIPS-205) conformance, contract and boundary
 * tests.
 *
 * Vectors come from the official NIST ACVP-Server gen-val files (FIPS-205
 * revision) and are embedded by tests/pq/kat/gen_slhdsa_kat.py, so the test is
 * offline and runs unchanged under the s390x cross gate:
 *
 *   keyGen  120 vectors, all twelve parameter sets, sk and pk byte for byte;
 *   sigGen   24 vectors (2 per parameter set), deterministic + pure +
 *            external, signature byte for byte;
 *   sigVer   24 vectors (2 per parameter set), one accepted and one rejected.
 *
 * The deterministic sigGen groups of the ACVP file use opt_rand = PK.seed, so
 * the derand entry point is exercised with that value rather than 0^16.
 *
 * The negative tests pin the error-code contract: a well-formed but invalid
 * signature is AEAD_ERR_AUTH_FAILED (never a structural code), while NULL
 * pointers, wrong key/signature lengths and an oversized context keep their
 * own codes.
 */
#include "hexio.h"
#include "runner.h"

#include "aead/aead_pq_slhdsa.h"

#include "kat_slhdsa.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SLH_MAX_PK   64u
#define SLH_MAX_SK   128u
#define SLH_MAX_SIG  49856u
#define SLH_MAX_N    32u

static const aead_pq_slhdsa_alg ALGS[12] = {
    AEAD_PQ_SLHDSA_SHA2_128S,  AEAD_PQ_SLHDSA_SHA2_128F,
    AEAD_PQ_SLHDSA_SHA2_192S,  AEAD_PQ_SLHDSA_SHA2_192F,
    AEAD_PQ_SLHDSA_SHA2_256S,  AEAD_PQ_SLHDSA_SHA2_256F,
    AEAD_PQ_SLHDSA_SHAKE_128S, AEAD_PQ_SLHDSA_SHAKE_128F,
    AEAD_PQ_SLHDSA_SHAKE_192S, AEAD_PQ_SLHDSA_SHAKE_192F,
    AEAD_PQ_SLHDSA_SHAKE_256S, AEAD_PQ_SLHDSA_SHAKE_256F
};

/* FIPS-205 Table 2, in the same order as ALGS. */
static const size_t PK_SZ[12] = {
    32u, 32u, 48u, 48u, 64u, 64u,
    32u, 32u, 48u, 48u, 64u, 64u
};
static const size_t SK_SZ[12] = {
    64u, 64u, 96u, 96u, 128u, 128u,
    64u, 64u, 96u, 96u, 128u, 128u
};
static const size_t SIG_SZ[12] = {
    7856u, 17088u, 16224u, 35664u, 29792u, 49856u,
    7856u, 17088u, 16224u, 35664u, 29792u, 49856u
};
static const char *const NAMES[12] = {
    "SLH-DSA-SHA2-128s",  "SLH-DSA-SHA2-128f",
    "SLH-DSA-SHA2-192s",  "SLH-DSA-SHA2-192f",
    "SLH-DSA-SHA2-256s",  "SLH-DSA-SHA2-256f",
    "SLH-DSA-SHAKE-128s", "SLH-DSA-SHAKE-128f",
    "SLH-DSA-SHAKE-192s", "SLH-DSA-SHAKE-192f",
    "SLH-DSA-SHAKE-256s", "SLH-DSA-SHAKE-256f"
};

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static aead_pq_slhdsa_alg alg_by_name(const char *name)
{
    int i;

    for (i = 0; i < 12; i++) {
        if (strcmp(NAMES[i], name) == 0) {
            return ALGS[i];
        }
    }
    return AEAD_PQ_SLHDSA_NONE;
}

static int alg_index(aead_pq_slhdsa_alg a)
{
    int i;

    for (i = 0; i < 12; i++) {
        if (ALGS[i] == a) {
            return i;
        }
    }
    return -1;
}

/* Fixed-size scratch buffers: the largest parameter set fits with room to
 * spare, and the test never allocates. */
static uint8_t g_pk[SLH_MAX_PK];
static uint8_t g_sk[SLH_MAX_SK];
static uint8_t g_sig[SLH_MAX_SIG];
/* ACVP sigGen messages go up to 8192 bytes. */
static uint8_t g_msg[8192];
static uint8_t g_ctx[256];
static uint8_t g_exp[SLH_MAX_SIG];

/* ------------------------------------------------------------------ */
/* Metadata                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(slhdsa_parameters_and_names)
{
    int i;

    for (i = 0; i < 12; i++) {
        AEAD_CHECK_EQ_U64(aead_pq_slhdsa_public_key_bytes(ALGS[i]), PK_SZ[i]);
        AEAD_CHECK_EQ_U64(aead_pq_slhdsa_secret_key_bytes(ALGS[i]), SK_SZ[i]);
        AEAD_CHECK_EQ_U64(aead_pq_slhdsa_signature_bytes(ALGS[i]), SIG_SZ[i]);
        AEAD_CHECK(strcmp(aead_pq_slhdsa_name(ALGS[i]), NAMES[i]) == 0);
    }

    AEAD_CHECK_EQ_U64(aead_pq_slhdsa_public_key_bytes(AEAD_PQ_SLHDSA_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_slhdsa_secret_key_bytes(AEAD_PQ_SLHDSA_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_slhdsa_signature_bytes(AEAD_PQ_SLHDSA_NONE), 0u);
    AEAD_CHECK(strcmp(aead_pq_slhdsa_name(AEAD_PQ_SLHDSA_NONE), "none") == 0);
    AEAD_CHECK(strcmp(aead_pq_slhdsa_name((aead_pq_slhdsa_alg)99), "none") == 0);
    AEAD_CHECK_EQ_U64(aead_pq_slhdsa_public_key_bytes((aead_pq_slhdsa_alg)99),
                      0u);
}

/* ------------------------------------------------------------------ */
/* keyGen KAT: all 120 official vectors                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(slhdsa_keygen_kat)
{
    size_t i;

    AEAD_CHECK_EQ_U64(SLH_KAT_KEYGEN_COUNT, 120u);

    for (i = 0; i < SLH_KAT_KEYGEN_COUNT; i++) {
        const slh_kat_keygen *k = &SLH_KAT_KEYGEN[i];
        aead_pq_slhdsa_alg a = alg_by_name(k->param);
        size_t sk_len = 0u;
        size_t pk_len = 0u;
        uint8_t sk_seed[SLH_MAX_N];
        uint8_t sk_prf[SLH_MAX_N];
        uint8_t pk_seed[SLH_MAX_N];
        size_t n;
        aead_status st;

        AEAD_CHECK(a != AEAD_PQ_SLHDSA_NONE);
        if (a == AEAD_PQ_SLHDSA_NONE) {
            continue;
        }
        n = SK_SZ[alg_index(a)] / 4u;   /* n = |sk| / 4 */

        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sk_seed, sk_seed, sizeof(sk_seed),
                                          &sk_len), 0u);
        AEAD_CHECK_EQ_U64(sk_len, n);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sk_prf, sk_prf, sizeof(sk_prf),
                                          &sk_len), 0u);
        AEAD_CHECK_EQ_U64(sk_len, n);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->pk_seed, pk_seed,
                                          sizeof(pk_seed), &pk_len), 0u);
        AEAD_CHECK_EQ_U64(pk_len, n);

        st = aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed,
                                          g_pk, sizeof(g_pk),
                                          g_sk, sizeof(g_sk));
        AEAD_CHECK_MSG(st == AEAD_OK, k->param);

        AEAD_CHECK_EQ_U64(aead_hex_decode(k->pk, g_exp, sizeof(g_exp),
                                          &pk_len), 0u);
        AEAD_CHECK_EQ_MEM(g_pk, g_exp, pk_len);

        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sk, g_exp, sizeof(g_exp),
                                          &sk_len), 0u);
        AEAD_CHECK_EQ_MEM(g_sk, g_exp, sk_len);
    }
}

/* ------------------------------------------------------------------ */
/* sigGen KAT: 2 deterministic vectors per parameter set               */
/* ------------------------------------------------------------------ */

AEAD_TEST(slhdsa_siggen_kat)
{
    size_t i;

    AEAD_CHECK_EQ_U64(SLH_KAT_SIGGEN_COUNT, 24u);

    for (i = 0; i < SLH_KAT_SIGGEN_COUNT; i++) {
        const slh_kat_siggen *k = &SLH_KAT_SIGGEN[i];
        aead_pq_slhdsa_alg a = alg_by_name(k->param);
        size_t sk_len = 0u;
        size_t msg_len = 0u;
        size_t ctx_len = 0u;
        size_t sig_len = 0u;
        size_t sig_expect = 0u;
        aead_status st;
        int idx = alg_index(a);

        AEAD_CHECK(a != AEAD_PQ_SLHDSA_NONE);
        if (idx < 0) {
            continue;
        }
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sk, g_sk, sizeof(g_sk),
                                          &sk_len), 0u);
        AEAD_CHECK_EQ_U64(sk_len, SK_SZ[idx]);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->msg, g_msg, sizeof(g_msg),
                                          &msg_len), 0u);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->ctx, g_ctx, sizeof(g_ctx),
                                          &ctx_len), 0u);
        AEAD_CHECK(ctx_len <= 255u);

        /* ACVP's "deterministic" groups pass opt_rand = PK.seed. */
        st = aead_pq_slhdsa_sign_derand(a, g_sk, sk_len, g_msg, msg_len,
                                        g_ctx, ctx_len, &g_sk[2u * (SK_SZ[idx] / 4u)],
                                        g_sig, sizeof(g_sig), &sig_len);
        AEAD_CHECK_MSG(st == AEAD_OK, k->param);
        AEAD_CHECK_EQ_U64(sig_len, SIG_SZ[idx]);

        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sig, g_exp, sizeof(g_exp),
                                          &sig_expect), 0u);
        AEAD_CHECK_EQ_U64(sig_expect, SIG_SZ[idx]);
        AEAD_CHECK_EQ_MEM(g_sig, g_exp, sig_expect);

        /* The signature the KAT produced must verify under the matching key. */
        st = aead_pq_slhdsa_verify(a, &g_sk[2u * (SK_SZ[idx] / 4u)],
                                   2u * (SK_SZ[idx] / 4u),
                                   g_msg, msg_len, g_ctx, ctx_len,
                                   g_sig, sig_len);
        AEAD_CHECK_MSG(st == AEAD_OK, k->param);
    }
}

/* ------------------------------------------------------------------ */
/* sigVer KAT: one accepted and one rejected vector per set            */
/* ------------------------------------------------------------------ */

AEAD_TEST(slhdsa_sigver_kat)
{
    size_t i;

    AEAD_CHECK_EQ_U64(SLH_KAT_SIGVER_COUNT, 24u);

    for (i = 0; i < SLH_KAT_SIGVER_COUNT; i++) {
        const slh_kat_sigver *k = &SLH_KAT_SIGVER[i];
        aead_pq_slhdsa_alg a = alg_by_name(k->param);
        size_t pk_len = 0u;
        size_t msg_len = 0u;
        size_t ctx_len = 0u;
        size_t sig_len = 0u;
        aead_status st;
        int idx = alg_index(a);

        AEAD_CHECK(a != AEAD_PQ_SLHDSA_NONE);
        if (idx < 0) {
            continue;
        }
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->pk, g_pk, sizeof(g_pk),
                                          &pk_len), 0u);
        AEAD_CHECK_EQ_U64(pk_len, PK_SZ[idx]);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->msg, g_msg, sizeof(g_msg),
                                          &msg_len), 0u);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->ctx, g_ctx, sizeof(g_ctx),
                                          &ctx_len), 0u);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sig, g_sig, sizeof(g_sig),
                                          &sig_len), 0u);
        AEAD_CHECK_EQ_U64(sig_len, SIG_SZ[idx]);

        st = aead_pq_slhdsa_verify(a, g_pk, pk_len, g_msg, msg_len,
                                   g_ctx, ctx_len, g_sig, sig_len);
        if (k->expected_ok) {
            AEAD_CHECK_MSG(st == AEAD_OK, k->param);
        } else {
            AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, k->param);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Round trip, deterministic and hedged                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(slhdsa_roundtrip_all_sets)
{
    int i;

    for (i = 0; i < 12; i++) {
        aead_pq_slhdsa_alg a = ALGS[i];
        uint8_t sk_seed[SLH_MAX_N];
        uint8_t sk_prf[SLH_MAX_N];
        uint8_t pk_seed[SLH_MAX_N];
        uint8_t opt[SLH_MAX_N];
        size_t n = SK_SZ[i] / 4u;
        size_t sig_len = 0u;
        size_t j;
        aead_status st;

        for (j = 0; j < n; j++) {
            sk_seed[j] = (uint8_t)(0x10u + j);
            sk_prf[j] = (uint8_t)(0x40u + j);
            pk_seed[j] = (uint8_t)(0x80u + j);
            opt[j] = (uint8_t)(0xc0u + j);
        }
        for (j = 0; j < 32u; j++) {
            g_msg[j] = (uint8_t)(j * 7u + 1u);
        }

        st = aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed,
                                          g_pk, sizeof(g_pk),
                                          g_sk, sizeof(g_sk));
        AEAD_CHECK_MSG(st == AEAD_OK, NAMES[i]);

        /* Derandomised signing is a pure function of its inputs: the same
         * opt_rand must reproduce the signature byte for byte. */
        st = aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[i], g_msg, 32u,
                                        NULL, 0u, opt, g_sig, sizeof(g_sig),
                                        &sig_len);
        AEAD_CHECK_MSG(st == AEAD_OK, NAMES[i]);
        AEAD_CHECK_EQ_U64(sig_len, SIG_SZ[i]);
        AEAD_CHECK_MSG(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 32u,
                                             NULL, 0u, g_sig, sig_len)
                           == AEAD_OK,
                       NAMES[i]);

        memcpy(g_exp, g_sig, sig_len);
        st = aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[i], g_msg, 32u,
                                        NULL, 0u, opt, g_sig, sizeof(g_sig),
                                        &sig_len);
        AEAD_CHECK_MSG(st == AEAD_OK, NAMES[i]);
        AEAD_CHECK_EQ_MEM(g_sig, g_exp, sig_len);

        /* A different opt_rand must produce a different R (and therefore a
         * different signature) that still verifies. */
        memset(opt, 0, n);
        st = aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[i], g_msg, 32u,
                                        NULL, 0u, opt, g_sig, sizeof(g_sig),
                                        &sig_len);
        AEAD_CHECK_MSG(st == AEAD_OK, NAMES[i]);
        AEAD_CHECK(memcmp(g_sig, g_exp, sig_len) != 0);
        AEAD_CHECK_MSG(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 32u,
                                             NULL, 0u, g_sig, sig_len)
                           == AEAD_OK,
                       NAMES[i]);

        /* Hedged signing uses the CSPRNG and must still verify. */
        st = aead_pq_slhdsa_sign(a, g_sk, SK_SZ[i], g_msg, 32u, NULL, 0u,
                                 g_sig, sizeof(g_sig), &sig_len);
        AEAD_CHECK_MSG(st == AEAD_OK, NAMES[i]);
        AEAD_CHECK_MSG(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 32u,
                                             NULL, 0u, g_sig, sig_len)
                           == AEAD_OK,
                       NAMES[i]);

        /* Randomised key generation must also round trip. */
        st = aead_pq_slhdsa_keygen(a, g_pk, sizeof(g_pk), g_sk, sizeof(g_sk));
        AEAD_CHECK_MSG(st == AEAD_OK, NAMES[i]);
        st = aead_pq_slhdsa_sign(a, g_sk, SK_SZ[i], g_msg, 32u, NULL, 0u,
                                 g_sig, sizeof(g_sig), &sig_len);
        AEAD_CHECK_MSG(st == AEAD_OK, NAMES[i]);
        AEAD_CHECK_MSG(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 32u,
                                             NULL, 0u, g_sig, sig_len)
                           == AEAD_OK,
                       NAMES[i]);
    }
}

/* ------------------------------------------------------------------ */
/* Message lengths 0/1/16/32/64/1000 and a non-empty context            */
/* ------------------------------------------------------------------ */

AEAD_TEST(slhdsa_message_lengths_and_context)
{
    static const size_t LENS[6] = { 0u, 1u, 16u, 32u, 64u, 1000u };
    int i;
    int li;

    for (i = 0; i < 12; i++) {
        aead_pq_slhdsa_alg a = ALGS[i];
        uint8_t sk_seed[SLH_MAX_N];
        uint8_t sk_prf[SLH_MAX_N];
        uint8_t pk_seed[SLH_MAX_N];
        uint8_t g_opt[SLH_MAX_N];
        size_t n = SK_SZ[i] / 4u;
        size_t j;

        memset(g_opt, 0x5c, sizeof(g_opt));
        for (j = 0; j < n; j++) {
            sk_seed[j] = (uint8_t)(0x11u * (j + 1u));
            sk_prf[j] = (uint8_t)(0x22u * (j + 1u));
            pk_seed[j] = (uint8_t)(0x33u * (j + 1u));
        }
        for (j = 0; j < sizeof(g_msg); j++) {
            g_msg[j] = (uint8_t)(j ^ 0x5au);
        }
        for (j = 0; j < 255u; j++) {
            g_ctx[j] = (uint8_t)(255u - j);
        }

        AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed,
                                                g_pk, sizeof(g_pk),
                                                g_sk, sizeof(g_sk)) == AEAD_OK);

        for (li = 0; li < 6; li++) {
            size_t sig_len = 0u;
            size_t mlen = LENS[li];

            AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[i], g_msg,
                                                  mlen, g_ctx, 255u, g_opt,
                                                  g_sig, sizeof(g_sig),
                                                  &sig_len) == AEAD_OK);
            AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, mlen,
                                             g_ctx, 255u, g_sig, sig_len)
                           == AEAD_OK);
            /* A different context must fail. */
            AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, mlen,
                                             g_ctx, 254u, g_sig, sig_len)
                           == AEAD_ERR_AUTH_FAILED);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Negative: tampering always reports AEAD_ERR_AUTH_FAILED             */
/* ------------------------------------------------------------------ */

AEAD_TEST(slhdsa_negative_auth_failed)
{
    int i;

    for (i = 0; i < 12; i++) {
        aead_pq_slhdsa_alg a = ALGS[i];
        uint8_t sk_seed[SLH_MAX_N];
        uint8_t sk_prf[SLH_MAX_N];
        uint8_t pk_seed[SLH_MAX_N];
        uint8_t opt[SLH_MAX_N];
        size_t n = SK_SZ[i] / 4u;
        size_t sig_len = 0u;
        size_t j;

        for (j = 0; j < n; j++) {
            sk_seed[j] = (uint8_t)(j + 1u);
            sk_prf[j] = (uint8_t)(j + 2u);
            pk_seed[j] = (uint8_t)(j + 3u);
            opt[j] = (uint8_t)(j + 4u);
        }
        memset(g_msg, 0xa5, 64u);

        AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed,
                                                g_pk, sizeof(g_pk),
                                                g_sk, sizeof(g_sk)) == AEAD_OK);
        AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[i], g_msg, 64u,
                                              NULL, 0u, opt, g_sig,
                                              sizeof(g_sig), &sig_len)
                   == AEAD_OK);
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 64u,
                                         NULL, 0u, g_sig, sig_len) == AEAD_OK);

        /* Tamper with the first byte (R), a middle byte and the last byte. */
        g_sig[0] ^= 0x01u;
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 64u,
                                         NULL, 0u, g_sig, sig_len)
                   == AEAD_ERR_AUTH_FAILED);
        g_sig[0] ^= 0x01u;

        g_sig[sig_len / 2u] ^= 0x80u;
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 64u,
                                         NULL, 0u, g_sig, sig_len)
                   == AEAD_ERR_AUTH_FAILED);
        g_sig[sig_len / 2u] ^= 0x80u;

        g_sig[sig_len - 1u] ^= 0x01u;
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 64u,
                                         NULL, 0u, g_sig, sig_len)
                   == AEAD_ERR_AUTH_FAILED);
        g_sig[sig_len - 1u] ^= 0x01u;

        /* Tampered message. */
        g_msg[3] ^= 0x40u;
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 64u,
                                         NULL, 0u, g_sig, sig_len)
                   == AEAD_ERR_AUTH_FAILED);
        g_msg[3] ^= 0x40u;

        /* Tampered public key. */
        g_pk[PK_SZ[i] - 1u] ^= 0x01u;
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 64u,
                                         NULL, 0u, g_sig, sig_len)
                   == AEAD_ERR_AUTH_FAILED);
        g_pk[PK_SZ[i] - 1u] ^= 0x01u;

        /* Non-empty context on a context-free signature. */
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 64u,
                                         g_ctx, 1u, g_sig, sig_len)
                   == AEAD_ERR_AUTH_FAILED);

        /* Restored inputs still verify (proves the tampering was undone). */
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 64u,
                                         NULL, 0u, g_sig, sig_len) == AEAD_OK);
    }
}

/* ------------------------------------------------------------------ */
/* Negative: structural errors                                         */
/* ------------------------------------------------------------------ */

AEAD_TEST(slhdsa_structural_errors)
{
    uint8_t sk_seed[SLH_MAX_N];
    uint8_t sk_prf[SLH_MAX_N];
    uint8_t pk_seed[SLH_MAX_N];
    uint8_t opt[SLH_MAX_N];
    size_t sig_len = 0u;
    aead_pq_slhdsa_alg a = AEAD_PQ_SLHDSA_SHAKE_128F;
    size_t j;

    for (j = 0; j < SLH_MAX_N; j++) {
        sk_seed[j] = (uint8_t)j;
        sk_prf[j] = (uint8_t)(j + 1u);
        pk_seed[j] = (uint8_t)(j + 2u);
        opt[j] = (uint8_t)(j + 3u);
    }
    memset(g_msg, 0x11, 16u);
    memset(g_ctx, 0x22, 255u);

    /* Unknown / NONE algorithm. */
    AEAD_CHECK(aead_pq_slhdsa_keygen_derand(AEAD_PQ_SLHDSA_NONE, sk_seed,
                                            sk_prf, pk_seed, g_pk, sizeof(g_pk),
                                            g_sk, sizeof(g_sk))
                   == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_slhdsa_keygen(AEAD_PQ_SLHDSA_NONE, g_pk, sizeof(g_pk),
                                     g_sk, sizeof(g_sk))
                   == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(AEAD_PQ_SLHDSA_NONE, g_sk, 64u,
                                          g_msg, 16u, NULL, 0u, opt, g_sig,
                                          sizeof(g_sig), &sig_len)
                   == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_slhdsa_verify(AEAD_PQ_SLHDSA_NONE, g_pk, 32u, g_msg,
                                     16u, NULL, 0u, g_sig, 7856u)
                   == AEAD_ERR_INVALID_ARG);

    AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed,
                                            g_pk, sizeof(g_pk),
                                            g_sk, sizeof(g_sk)) == AEAD_OK);
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[7], g_msg, 16u,
                                          NULL, 0u, opt, g_sig, sizeof(g_sig),
                                          &sig_len) == AEAD_OK);

    /* NULL pointers. */
    AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, NULL, sk_prf, pk_seed, g_pk,
                                            sizeof(g_pk), g_sk, sizeof(g_sk))
                   == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, NULL, pk_seed, g_pk,
                                            sizeof(g_pk), g_sk, sizeof(g_sk))
                   == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, NULL, g_pk,
                                            sizeof(g_pk), g_sk, sizeof(g_sk))
                   == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed, NULL,
                                            sizeof(g_pk), g_sk, sizeof(g_sk))
                   == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed, g_pk,
                                            sizeof(g_pk), NULL, sizeof(g_sk))
                   == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_keygen(a, NULL, sizeof(g_pk), g_sk, sizeof(g_sk))
                   == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, NULL, SK_SZ[7], g_msg, 16u, NULL,
                                          0u, opt, g_sig, sizeof(g_sig),
                                          &sig_len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[7], g_msg, 16u, NULL,
                                          0u, NULL, g_sig, sizeof(g_sig),
                                          &sig_len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[7], g_msg, 16u, NULL,
                                          0u, opt, NULL, sizeof(g_sig),
                                          &sig_len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[7], g_msg, 16u, NULL,
                                          0u, opt, g_sig, sizeof(g_sig), NULL)
                   == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[7], NULL, 16u, NULL,
                                          0u, opt, g_sig, sizeof(g_sig),
                                          &sig_len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[7], g_msg, 16u, NULL,
                                          4u, opt, g_sig, sizeof(g_sig),
                                          &sig_len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_verify(a, NULL, PK_SZ[7], g_msg, 16u, NULL, 0u,
                                     g_sig, sig_len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[7], NULL, 16u, NULL, 0u,
                                     g_sig, sig_len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[7], g_msg, 16u, NULL, 4u,
                                     g_sig, sig_len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[7], g_msg, 16u, NULL, 0u,
                                     NULL, sig_len) == AEAD_ERR_NULL_PTR);

    /* Wrong lengths. */
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[7] - 1u, g_msg, 16u,
                                          NULL, 0u, opt, g_sig, sizeof(g_sig),
                                          &sig_len) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[7] + 1u, g_msg, 16u,
                                          NULL, 0u, opt, g_sig, sizeof(g_sig),
                                          &sig_len) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[7] - 1u, g_msg, 16u, NULL,
                                     0u, g_sig, sig_len)
                   == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[7], g_msg, 16u, NULL, 0u,
                                     g_sig, sig_len - 1u)
                   == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[7], g_msg, 16u, NULL, 0u,
                                     g_sig, sig_len + 1u)
                   == AEAD_ERR_INVALID_ARG);

    /* Context longer than 255 bytes. */
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[7], g_msg, 16u, g_ctx,
                                          256u, opt, g_sig, sizeof(g_sig),
                                          &sig_len) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[7], g_msg, 16u, g_ctx,
                                     256u, g_sig, sig_len)
                   == AEAD_ERR_INVALID_ARG);

    /* Buffer too small for pk/sk/sig. */
    AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed, g_pk,
                                            PK_SZ[7] - 1u, g_sk, sizeof(g_sk))
                   == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed, g_pk,
                                            sizeof(g_pk), g_sk, SK_SZ[7] - 1u)
                   == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_pq_slhdsa_keygen(a, g_pk, PK_SZ[7] - 1u, g_sk,
                                     sizeof(g_sk))
                   == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_pq_slhdsa_keygen(a, g_pk, sizeof(g_pk), g_sk,
                                     SK_SZ[7] - 1u)
                   == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[7], g_msg, 16u, NULL,
                                          0u, opt, g_sig, SIG_SZ[7] - 1u,
                                          &sig_len)
                   == AEAD_ERR_BUFFER_TOO_SMALL);
}

/* ------------------------------------------------------------------ */
/* Context separation: same key, same message, different context       */
/* ------------------------------------------------------------------ */

AEAD_TEST(slhdsa_context_separation)
{
    uint8_t sk_seed[SLH_MAX_N];
    uint8_t sk_prf[SLH_MAX_N];
    uint8_t pk_seed[SLH_MAX_N];
    uint8_t ctx_a[8];
    uint8_t ctx_b[8];
    uint8_t ctx_opt[SLH_MAX_N];
    size_t sig_len = 0u;
    size_t j;
    int i;

    for (j = 0; j < SLH_MAX_N; j++) {
        sk_seed[j] = (uint8_t)(0x30u + j);
        sk_prf[j] = (uint8_t)(0x60u + j);
        pk_seed[j] = (uint8_t)(0x90u + j);
    }
    memset(ctx_a, 0xaa, sizeof(ctx_a));
    memset(ctx_b, 0xbb, sizeof(ctx_b));
    memset(ctx_opt, 0xcc, sizeof(ctx_opt));
    memset(g_msg, 0x77, 40u);

    for (i = 0; i < 12; i++) {
        aead_pq_slhdsa_alg a = ALGS[i];

        AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed,
                                                g_pk, sizeof(g_pk),
                                                g_sk, sizeof(g_sk)) == AEAD_OK);
        AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[i], g_msg, 40u,
                                              ctx_a, sizeof(ctx_a), ctx_opt,
                                              g_sig, sizeof(g_sig),
                                              &sig_len) == AEAD_OK);
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 40u, ctx_a,
                                         sizeof(ctx_a), g_sig, sig_len)
                   == AEAD_OK);
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 40u, ctx_b,
                                         sizeof(ctx_b), g_sig, sig_len)
                   == AEAD_ERR_AUTH_FAILED);
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 40u, NULL,
                                         0u, g_sig, sig_len)
                   == AEAD_ERR_AUTH_FAILED);
    }
}
