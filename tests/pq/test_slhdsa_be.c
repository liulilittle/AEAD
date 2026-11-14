/*
 * test_slhdsa_be.c -- SLH-DSA KAT subset sized for the big-endian emulator.
 *
 * The full test (test_slhdsa.c) replays 24 sigGen and 24 sigVer vectors plus
 * several hundred signing operations.  An s-variant signature costs on the
 * order of 10^9 cycles natively, and qemu-s390x is roughly an order of
 * magnitude slower again, so the full suite does not finish inside the gate
 * timeout on that target.
 *
 * This binary keeps the coverage that matters for byte order and drops only
 * the redundant repetitions:
 *   - all 120 keyGen vectors (every parameter set, both hash families, so
 *     every address layout and both PRF constructions are still checked
 *     byte for byte on big-endian);
 *   - the sigGen vectors of the six f parameter sets;
 *   - the sigVer vectors of the six f parameter sets;
 *   - one deterministic round trip per f parameter set.
 *
 * test_slhdsa is marked SKIP on s390x in tests/qemu-s390x.expect and this
 * binary is the s390x substitute, so no vector class goes unchecked.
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
#define SLH_MAX_MSG  8192u

static const aead_pq_slhdsa_alg ALGS[12] = {
    AEAD_PQ_SLHDSA_SHA2_128S,  AEAD_PQ_SLHDSA_SHA2_128F,
    AEAD_PQ_SLHDSA_SHA2_192S,  AEAD_PQ_SLHDSA_SHA2_192F,
    AEAD_PQ_SLHDSA_SHA2_256S,  AEAD_PQ_SLHDSA_SHA2_256F,
    AEAD_PQ_SLHDSA_SHAKE_128S, AEAD_PQ_SLHDSA_SHAKE_128F,
    AEAD_PQ_SLHDSA_SHAKE_192S, AEAD_PQ_SLHDSA_SHAKE_192F,
    AEAD_PQ_SLHDSA_SHAKE_256S, AEAD_PQ_SLHDSA_SHAKE_256F
};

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

static uint8_t g_pk[SLH_MAX_PK];
static uint8_t g_sk[SLH_MAX_SK];
static uint8_t g_sig[SLH_MAX_SIG];
static uint8_t g_exp[SLH_MAX_SIG];
static uint8_t g_msg[SLH_MAX_MSG];
static uint8_t g_ctx[256];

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

/* The parameter-set names end in "128s"/"128f"/... -- the s/f suffix is the
 * last character, not a "-f" token.  An earlier version searched for "-f",
 * matched nothing, and skipped every vector while still reporting success;
 * the ran == 12 guards below exist to make that class of mistake loud. */
static int is_f(const char *param)
{
    size_t n = strlen(param);

    return (n != 0u && param[n - 1u] == 'f') ? 1 : 0;
}

/* All 120 keyGen vectors: every parameter set, byte for byte. */
AEAD_TEST(slhdsa_be_keygen_kat)
{
    size_t i;

    AEAD_CHECK_EQ_U64(SLH_KAT_KEYGEN_COUNT, 120u);

    for (i = 0; i < SLH_KAT_KEYGEN_COUNT; i++) {
        const slh_kat_keygen *k = &SLH_KAT_KEYGEN[i];
        aead_pq_slhdsa_alg a = alg_by_name(k->param);
        uint8_t sk_seed[SLH_MAX_N];
        uint8_t sk_prf[SLH_MAX_N];
        uint8_t pk_seed[SLH_MAX_N];
        size_t n = 0u;
        size_t pk_len = 0u;
        size_t sk_len = 0u;
        int idx = alg_index(a);

        AEAD_CHECK(a != AEAD_PQ_SLHDSA_NONE);
        if (idx < 0) {
            continue;
        }
        n = SK_SZ[idx] / 4u;
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sk_seed, sk_seed, sizeof(sk_seed),
                                          &pk_len), 0u);
        AEAD_CHECK_EQ_U64(pk_len, n);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sk_prf, sk_prf, sizeof(sk_prf),
                                          &pk_len), 0u);
        AEAD_CHECK_EQ_U64(pk_len, n);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->pk_seed, pk_seed,
                                          sizeof(pk_seed), &pk_len), 0u);
        AEAD_CHECK_EQ_U64(pk_len, n);

        AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed,
                                                g_pk, sizeof(g_pk),
                                                g_sk, sizeof(g_sk)) == AEAD_OK);

        AEAD_CHECK_EQ_U64(aead_hex_decode(k->pk, g_exp, sizeof(g_exp),
                                          &pk_len), 0u);
        AEAD_CHECK_EQ_MEM(g_pk, g_exp, pk_len);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sk, g_exp, sizeof(g_exp),
                                          &sk_len), 0u);
        AEAD_CHECK_EQ_MEM(g_sk, g_exp, sk_len);
    }
}

/* sigGen for the f parameter sets. */
AEAD_TEST(slhdsa_be_siggen_kat)
{
    size_t i;
    unsigned ran = 0u;

    for (i = 0; i < SLH_KAT_SIGGEN_COUNT; i++) {
        const slh_kat_siggen *k = &SLH_KAT_SIGGEN[i];
        aead_pq_slhdsa_alg a = alg_by_name(k->param);
        size_t sk_len = 0u;
        size_t msg_len = 0u;
        size_t ctx_len = 0u;
        size_t sig_len = 0u;
        size_t exp_len = 0u;
        int idx = alg_index(a);

        if (!is_f(k->param) || idx < 0) {
            continue;
        }
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sk, g_sk, sizeof(g_sk),
                                          &sk_len), 0u);
        AEAD_CHECK_EQ_U64(sk_len, SK_SZ[idx]);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->msg, g_msg, sizeof(g_msg),
                                          &msg_len), 0u);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->ctx, g_ctx, sizeof(g_ctx),
                                          &ctx_len), 0u);

        AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, sk_len, g_msg, msg_len,
                                              g_ctx, ctx_len,
                                              &g_sk[2u * (SK_SZ[idx] / 4u)],
                                              g_sig, sizeof(g_sig),
                                              &sig_len) == AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_hex_decode(k->sig, g_exp, sizeof(g_exp),
                                          &exp_len), 0u);
        AEAD_CHECK_EQ_U64(sig_len, exp_len);
        AEAD_CHECK_EQ_MEM(g_sig, g_exp, exp_len);
        AEAD_CHECK(aead_pq_slhdsa_verify(a, &g_sk[2u * (SK_SZ[idx] / 4u)],
                                         2u * (SK_SZ[idx] / 4u),
                                         g_msg, msg_len, g_ctx, ctx_len,
                                         g_sig, sig_len) == AEAD_OK);
        ran++;
    }
    AEAD_CHECK_EQ_U64(ran, 12u);
}

/* sigVer for the f parameter sets. */
AEAD_TEST(slhdsa_be_sigver_kat)
{
    size_t i;
    unsigned ran = 0u;

    for (i = 0; i < SLH_KAT_SIGVER_COUNT; i++) {
        const slh_kat_sigver *k = &SLH_KAT_SIGVER[i];
        aead_pq_slhdsa_alg a = alg_by_name(k->param);
        size_t pk_len = 0u;
        size_t msg_len = 0u;
        size_t ctx_len = 0u;
        size_t sig_len = 0u;
        aead_status st;
        int idx = alg_index(a);

        if (!is_f(k->param) || idx < 0) {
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

        st = aead_pq_slhdsa_verify(a, g_pk, pk_len, g_msg, msg_len, g_ctx,
                                   ctx_len, g_sig, sig_len);
        if (k->expected_ok) {
            AEAD_CHECK(st == AEAD_OK);
        } else {
            AEAD_CHECK(st == AEAD_ERR_AUTH_FAILED);
        }
        ran++;
    }
    AEAD_CHECK_EQ_U64(ran, 12u);
}

/* One deterministic round trip per f parameter set, plus a tamper check. */
AEAD_TEST(slhdsa_be_roundtrip_f)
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

        if (!is_f(NAMES[i])) {
            continue;
        }
        for (j = 0; j < n; j++) {
            sk_seed[j] = (uint8_t)(0x10u + j);
            sk_prf[j] = (uint8_t)(0x40u + j);
            pk_seed[j] = (uint8_t)(0x80u + j);
            opt[j] = (uint8_t)(0xc0u + j);
        }
        memset(g_msg, 0x5a, 32u);

        AEAD_CHECK(aead_pq_slhdsa_keygen_derand(a, sk_seed, sk_prf, pk_seed,
                                                g_pk, sizeof(g_pk),
                                                g_sk, sizeof(g_sk)) == AEAD_OK);
        AEAD_CHECK(aead_pq_slhdsa_sign_derand(a, g_sk, SK_SZ[i], g_msg, 32u,
                                              NULL, 0u, opt, g_sig,
                                              sizeof(g_sig), &sig_len)
                   == AEAD_OK);
        AEAD_CHECK_EQ_U64(sig_len, SIG_SZ[i]);
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 32u, NULL,
                                         0u, g_sig, sig_len) == AEAD_OK);

        g_sig[sig_len / 2u] ^= 0x80u;
        AEAD_CHECK(aead_pq_slhdsa_verify(a, g_pk, PK_SZ[i], g_msg, 32u, NULL,
                                         0u, g_sig, sig_len)
                   == AEAD_ERR_AUTH_FAILED);
    }
}
