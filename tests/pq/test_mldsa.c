/*
 * test_mldsa.c -- ML-DSA (FIPS-204) conformance, round-trip and negative
 * tests.
 *
 * The known-answer vectors in kat_mldsa.h are count = 0..4 of the official
 * post-quantum-cryptography/KAT files for the det_pure and hedged_pure
 * variants of all three parameter sets.  Each vector checks three quantities
 * separately:
 *   keygen  pk and sk byte for byte,
 *   sign    sig byte for byte against sm[0..siglen),
 *   verify  the KAT signature is accepted.
 *
 * The negative tests pin the error-code contract: an invalid signature (for
 * any reason, including a malformed hint encoding) must be
 * AEAD_ERR_AUTH_FAILED, never a structural error, while wrong lengths and
 * NULL pointers keep their own codes.
 */
#include "hexio.h"
#include "runner.h"

#include "aead/aead_pq_sig.h"
#include "aead_soft_internal.h"

#include "kat_mldsa.h"
#include "kat_mldsa_hashed.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MAX_PK  2592u
#define MAX_SK  4896u
#define MAX_SIG 4627u

static const aead_pq_sig_alg ALGS[3] = {
    AEAD_PQ_SIG_MLDSA_44, AEAD_PQ_SIG_MLDSA_65, AEAD_PQ_SIG_MLDSA_87
};
static const size_t PK_SZ[3] = { 1312u, 1952u, 2592u };
static const size_t SK_SZ[3] = { 2560u, 4032u, 4896u };
static const size_t SIG_SZ[3] = { 2420u, 3309u, 4627u };
static const char *const NAMES[3] = {
    "ML-DSA-44", "ML-DSA-65", "ML-DSA-87"
};

/* ------------------------------------------------------------------ */
/* Metadata                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(mldsa_parameters_and_names)
{
    int i;

    for (i = 0; i < 3; i++) {
        AEAD_CHECK_EQ_U64(aead_pq_sig_public_key_bytes(ALGS[i]), PK_SZ[i]);
        AEAD_CHECK_EQ_U64(aead_pq_sig_secret_key_bytes(ALGS[i]), SK_SZ[i]);
        AEAD_CHECK_EQ_U64(aead_pq_sig_signature_bytes(ALGS[i]), SIG_SZ[i]);
        AEAD_CHECK(strcmp(aead_pq_sig_name(ALGS[i]), NAMES[i]) == 0);
    }

    AEAD_CHECK_EQ_U64(aead_pq_sig_public_key_bytes(AEAD_PQ_SIG_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_sig_secret_key_bytes(AEAD_PQ_SIG_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_sig_signature_bytes(AEAD_PQ_SIG_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_sig_public_key_bytes(AEAD_PQ_SIG_COUNT), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_sig_secret_key_bytes(AEAD_PQ_SIG_COUNT), 0u);
    AEAD_CHECK_EQ_U64(aead_pq_sig_signature_bytes(AEAD_PQ_SIG_COUNT), 0u);
    AEAD_CHECK(strcmp(aead_pq_sig_name(AEAD_PQ_SIG_NONE), "none") == 0);
    AEAD_CHECK(strcmp(aead_pq_sig_name(AEAD_PQ_SIG_COUNT), "none") == 0);
}

/* ------------------------------------------------------------------ */
/* Decompose: the branchless form must equal Algorithm 36 everywhere    */
/* ------------------------------------------------------------------ */

/* Literal transcription of FIPS-204 Algorithm 36, using 64-bit arithmetic so
 * that it cannot be the same code as the implementation under test. */
static void decompose_literal(int32_t *r1, int32_t *r0, int32_t a,
                              int32_t gamma2)
{
    int64_t rp = (int64_t)a % (int64_t)8380417;
    int64_t two = 2 * (int64_t)gamma2;
    int64_t v0 = rp % two;

    if (v0 > (int64_t)gamma2) {
        v0 -= two;
    }
    if (v0 < -(int64_t)gamma2) {
        v0 += two;
    }
    if (rp - v0 == (int64_t)8380417 - 1) {
        *r1 = 0;
        *r0 = (int32_t)(v0 - 1);
    } else {
        *r1 = (int32_t)((rp - v0) / two);
        *r0 = (int32_t)v0;
    }
}

AEAD_TEST(mldsa_decompose_matches_fips204)
{
    static const int32_t gammas[2] = {
        (8380417 - 1) / 88, (8380417 - 1) / 32
    };
    unsigned g;
    int32_t a;

    for (g = 0u; g < 2u; g++) {
        for (a = 0; a < 8380417; a++) {
            int32_t want1;
            int32_t want0;
            int32_t got1;
            int32_t got0;

            decompose_literal(&want1, &want0, a, gammas[g]);
            got1 = aead_pq_mldsa_decompose(&got0, a, gammas[g]);
            if (got1 != want1 || got0 != want0) {
                AEAD_CHECK_MSG(0, "Decompose disagrees with Algorithm 36");
                (void)printf("    a=%ld gamma2=%ld want=(%ld,%ld) "
                             "got=(%ld,%ld)\n", (long)a, (long)gammas[g],
                             (long)want1, (long)want0, (long)got1,
                             (long)got0);
                return;
            }
        }
    }
    AEAD_CHECK(1);
}

/* ------------------------------------------------------------------ */
/* Known-answer tests                                                  */
/* ------------------------------------------------------------------ */

static void kat_one(aead_pq_sig_alg alg, const char *tag,
                    const kat_mldsa_t *v, unsigned *ok_keygen,
                    unsigned *ok_sign, unsigned *ok_verify)
{
    uint8_t pk[MAX_PK];
    uint8_t sk[MAX_SK];
    uint8_t sig[MAX_SIG];
    size_t pk_len = aead_pq_sig_public_key_bytes(alg);
    size_t sk_len = aead_pq_sig_secret_key_bytes(alg);
    size_t sig_len = aead_pq_sig_signature_bytes(alg);
    size_t out_len = 0u;
    size_t kat_sig_len = v->sm_len - v->msg_len;
    char msg[96];

    (void)snprintf(msg, sizeof(msg), "%s count %d", tag, v->count);

    AEAD_CHECK_MSG(aead_pq_mldsa_keygen_derand(alg, v->xi, pk, sizeof(pk),
                                               sk, sizeof(sk)) == AEAD_OK,
                   msg);
    AEAD_CHECK_MSG(memcmp(pk, v->pk, pk_len) == 0, msg);
    AEAD_CHECK_MSG(memcmp(sk, v->sk, sk_len) == 0, msg);
    *ok_keygen += 1u;

    AEAD_CHECK_MSG(aead_pq_mldsa_sign_derand(alg, v->sk, sk_len, v->msg,
                                             v->msg_len, v->ctx, v->ctx_len,
                                             v->rnd, sig, sizeof(sig),
                                             &out_len) == AEAD_OK, msg);
    AEAD_CHECK_MSG(out_len == sig_len, msg);
    AEAD_CHECK_MSG(kat_sig_len == sig_len, msg);
    AEAD_CHECK_MSG(memcmp(sig, v->sm, sig_len) == 0, msg);
    *ok_sign += 1u;

    AEAD_CHECK_MSG(aead_pq_mldsa_verify(alg, v->pk, pk_len, v->msg,
                                        v->msg_len, v->ctx, v->ctx_len,
                                        v->sm, kat_sig_len) == AEAD_OK, msg);
    *ok_verify += 1u;

    aead_secure_zero(sk, sizeof(sk));
}

static void kat_set(aead_pq_sig_alg alg, const char *tag,
                    const kat_mldsa_t *v, unsigned *keygen, unsigned *sign,
                    unsigned *verify)
{
    unsigned k0 = *keygen;
    unsigned s0 = *sign;
    unsigned v0 = *verify;
    int i;

    for (i = 0; i < 5; i++) {
        kat_one(alg, tag, &v[i], keygen, sign, verify);
    }
    (void)printf("  %-10s keygen %u/5, sign %u/5, verify %u/5\n", tag,
                 *keygen - k0, *sign - s0, *verify - v0);
}

AEAD_TEST(mldsa_kat_det_pure)
{
    unsigned keygen = 0u;
    unsigned sign = 0u;
    unsigned verify = 0u;

    kat_set(AEAD_PQ_SIG_MLDSA_44, "44-det", kat_mldsa_44_det, &keygen,
            &sign, &verify);
    kat_set(AEAD_PQ_SIG_MLDSA_65, "65-det", kat_mldsa_65_det, &keygen,
            &sign, &verify);
    kat_set(AEAD_PQ_SIG_MLDSA_87, "87-det", kat_mldsa_87_det, &keygen,
            &sign, &verify);

    (void)printf("  det_pure: keygen %u/15, sign %u/15, verify %u/15\n",
                 keygen, sign, verify);
    AEAD_CHECK_EQ_U64(keygen, 15u);
    AEAD_CHECK_EQ_U64(sign, 15u);
    AEAD_CHECK_EQ_U64(verify, 15u);
}

AEAD_TEST(mldsa_kat_hedged_pure)
{
    unsigned keygen = 0u;
    unsigned sign = 0u;
    unsigned verify = 0u;

    kat_set(AEAD_PQ_SIG_MLDSA_44, "44-hedged", kat_mldsa_44_hedged, &keygen,
            &sign, &verify);
    kat_set(AEAD_PQ_SIG_MLDSA_65, "65-hedged", kat_mldsa_65_hedged, &keygen,
            &sign, &verify);
    kat_set(AEAD_PQ_SIG_MLDSA_87, "87-hedged", kat_mldsa_87_hedged, &keygen,
            &sign, &verify);

    (void)printf("  hedged_pure: keygen %u/15, sign %u/15, verify %u/15\n",
                 keygen, sign, verify);
    AEAD_CHECK_EQ_U64(keygen, 15u);
    AEAD_CHECK_EQ_U64(sign, 15u);
    AEAD_CHECK_EQ_U64(verify, 15u);
}

/* HashML-DSA (pre-hash) KAT: the same message is hashed with SHA-256/384/512
 * and the OID is embedded in M', so this pins Algorithms 4 and 5. */
static void kat_one_hashed(aead_pq_sig_alg alg, const char *tag,
                           const kat_mldsa_t *v, unsigned *ok_keygen,
                           unsigned *ok_sign, unsigned *ok_verify)
{
    uint8_t pk[MAX_PK];
    uint8_t sk[MAX_SK];
    uint8_t sig[MAX_SIG];
    size_t pk_len = aead_pq_sig_public_key_bytes(alg);
    size_t sk_len = aead_pq_sig_secret_key_bytes(alg);
    size_t sig_len = aead_pq_sig_signature_bytes(alg);
    size_t out_len = 0u;
    size_t kat_sig_len = v->sm_len - v->msg_len;
    char msg[96];

    (void)snprintf(msg, sizeof(msg), "%s count %d", tag, v->count);

    AEAD_CHECK_MSG(aead_pq_mldsa_keygen_derand(alg, v->xi, pk, sizeof(pk),
                                               sk, sizeof(sk)) == AEAD_OK,
                   msg);
    AEAD_CHECK_MSG(memcmp(pk, v->pk, pk_len) == 0, msg);
    AEAD_CHECK_MSG(memcmp(sk, v->sk, sk_len) == 0, msg);
    *ok_keygen += 1u;

    AEAD_CHECK_MSG(aead_pq_mldsa_hash_sign_derand(alg, v->sk, sk_len, v->msg,
                                                  v->msg_len, v->ctx,
                                                  v->ctx_len, v->rnd, sig,
                                                  sizeof(sig),
                                                  &out_len) == AEAD_OK, msg);
    AEAD_CHECK_MSG(out_len == sig_len, msg);
    AEAD_CHECK_MSG(kat_sig_len == sig_len, msg);
    AEAD_CHECK_MSG(memcmp(sig, v->sm, sig_len) == 0, msg);
    *ok_sign += 1u;

    AEAD_CHECK_MSG(aead_pq_mldsa_hash_verify(alg, v->pk, pk_len, v->msg,
                                             v->msg_len, v->ctx, v->ctx_len,
                                             v->sm, kat_sig_len) == AEAD_OK,
                   msg);
    *ok_verify += 1u;

    /* A pre-hash signature must not verify as a pure signature. */
    AEAD_CHECK_MSG(aead_pq_mldsa_verify(alg, v->pk, pk_len, v->msg,
                                        v->msg_len, v->ctx, v->ctx_len,
                                        v->sm,
                                        kat_sig_len) == AEAD_ERR_AUTH_FAILED,
                   msg);

    aead_secure_zero(sk, sizeof(sk));
}

static void kat_set_hashed(aead_pq_sig_alg alg, const char *tag,
                           const kat_mldsa_t *v, unsigned *keygen,
                           unsigned *sign, unsigned *verify)
{
    unsigned k0 = *keygen;
    unsigned s0 = *sign;
    unsigned v0 = *verify;
    int i;

    for (i = 0; i < 5; i++) {
        kat_one_hashed(alg, tag, &v[i], keygen, sign, verify);
    }
    (void)printf("  %-10s keygen %u/5, sign %u/5, verify %u/5\n", tag,
                 *keygen - k0, *sign - s0, *verify - v0);
}

AEAD_TEST(mldsa_kat_det_hashed)
{
    unsigned keygen = 0u;
    unsigned sign = 0u;
    unsigned verify = 0u;

    kat_set_hashed(AEAD_PQ_SIG_MLDSA_44, "44-det-h", kat_mldsa_44_det_h,
                   &keygen, &sign, &verify);
    kat_set_hashed(AEAD_PQ_SIG_MLDSA_65, "65-det-h", kat_mldsa_65_det_h,
                   &keygen, &sign, &verify);
    kat_set_hashed(AEAD_PQ_SIG_MLDSA_87, "87-det-h", kat_mldsa_87_det_h,
                   &keygen, &sign, &verify);

    (void)printf("  det_hashed: keygen %u/15, sign %u/15, verify %u/15\n",
                 keygen, sign, verify);
    AEAD_CHECK_EQ_U64(keygen, 15u);
    AEAD_CHECK_EQ_U64(sign, 15u);
    AEAD_CHECK_EQ_U64(verify, 15u);
}

AEAD_TEST(mldsa_kat_hedged_hashed)
{
    unsigned keygen = 0u;
    unsigned sign = 0u;
    unsigned verify = 0u;

    kat_set_hashed(AEAD_PQ_SIG_MLDSA_44, "44-hed-h", kat_mldsa_44_hedged_h,
                   &keygen, &sign, &verify);
    kat_set_hashed(AEAD_PQ_SIG_MLDSA_65, "65-hed-h", kat_mldsa_65_hedged_h,
                   &keygen, &sign, &verify);
    kat_set_hashed(AEAD_PQ_SIG_MLDSA_87, "87-hed-h", kat_mldsa_87_hedged_h,
                   &keygen, &sign, &verify);

    (void)printf("  hedged_hashed: keygen %u/15, sign %u/15, verify %u/15\n",
                 keygen, sign, verify);
    AEAD_CHECK_EQ_U64(keygen, 15u);
    AEAD_CHECK_EQ_U64(sign, 15u);
    AEAD_CHECK_EQ_U64(verify, 15u);
}

/* ------------------------------------------------------------------ */
/* Round trip through the randomised entry points                      */
/* ------------------------------------------------------------------ */
AEAD_TEST(mldsa_roundtrip_randomised)
{
    static uint8_t pk[MAX_PK];
    static uint8_t sk[MAX_SK];
    static uint8_t sig[MAX_SIG];
    static uint8_t msg[137];
    static const uint8_t ctx[3] = { 0xa1u, 0xb2u, 0xc3u };
    int i;

    memset(msg, 0x5a, sizeof(msg));

    for (i = 0; i < 3; i++) {
        size_t sig_len = 0u;

        AEAD_CHECK(aead_pq_mldsa_keygen(ALGS[i], pk, sizeof(pk), sk,
                                        sizeof(sk)) == AEAD_OK);
        AEAD_CHECK(aead_pq_mldsa_sign(ALGS[i], sk, SK_SZ[i], msg, sizeof(msg),
                                      ctx, sizeof(ctx), sig, sizeof(sig),
                                      &sig_len) == AEAD_OK);
        AEAD_CHECK_EQ_U64(sig_len, SIG_SZ[i]);
        AEAD_CHECK(aead_pq_mldsa_verify(ALGS[i], pk, PK_SZ[i], msg,
                                        sizeof(msg), ctx, sizeof(ctx), sig,
                                        sig_len) == AEAD_OK);
        /* The empty context is legal and distinct from a 3-byte context. */
        AEAD_CHECK(aead_pq_mldsa_verify(ALGS[i], pk, PK_SZ[i], msg,
                                        sizeof(msg), NULL, 0u, sig,
                                        sig_len) == AEAD_ERR_AUTH_FAILED);
        aead_secure_zero(sk, sizeof(sk));
    }
}

/* ------------------------------------------------------------------ */
/* Negative tests: every invalid signature is AUTH_FAILED              */
/* ------------------------------------------------------------------ */

AEAD_TEST(mldsa_negative_signature)
{
    static uint8_t pk[MAX_PK];
    static uint8_t sk[MAX_SK];
    static uint8_t sig[MAX_SIG];
    static uint8_t bad[MAX_SIG];
    static uint8_t msg[64];
    static uint8_t ctx[16];
    size_t sig_len = 0u;
    size_t i;
    aead_pq_sig_alg alg = AEAD_PQ_SIG_MLDSA_44;
    size_t pk_len = PK_SZ[0];
    size_t sk_len = SK_SZ[0];

    memset(msg, 0x11, sizeof(msg));
    memset(ctx, 0x22, sizeof(ctx));

    AEAD_CHECK(aead_pq_mldsa_keygen_derand(alg, kat_mldsa_44_det[0].xi, pk,
                                           sizeof(pk), sk,
                                           sizeof(sk)) == AEAD_OK);
    AEAD_CHECK(aead_pq_mldsa_sign_derand(alg, sk, sk_len, msg, sizeof(msg),
                                         ctx, sizeof(ctx),
                                         kat_mldsa_44_det[0].rnd, sig,
                                         sizeof(sig), &sig_len) == AEAD_OK);
    AEAD_CHECK(aead_pq_mldsa_verify(alg, pk, pk_len, msg, sizeof(msg), ctx,
                                    sizeof(ctx), sig,
                                    sig_len) == AEAD_OK);

    /* Flip one bit in every byte of the signature.  Each position must be
     * rejected with AUTH_FAILED; the first 32 bytes are the challenge, the
     * middle is z and the tail is the hint encoding, so this covers all
     * three regions. */
    for (i = 0u; i < sig_len; i++) {
        memcpy(bad, sig, sig_len);
        bad[i] ^= 0x01u;
        if (aead_pq_mldsa_verify(alg, pk, pk_len, msg, sizeof(msg), ctx,
                                 sizeof(ctx), bad, sig_len)
            != AEAD_ERR_AUTH_FAILED) {
            AEAD_CHECK_MSG(0, "tampered signature byte was not rejected");
            (void)printf("    byte offset %lu\n", (unsigned long)i);
            return;
        }
    }
    AEAD_CHECK(1);

    /* Tampered message. */
    msg[0] ^= 0x80u;
    AEAD_CHECK(aead_pq_mldsa_verify(alg, pk, pk_len, msg, sizeof(msg), ctx,
                                    sizeof(ctx), sig,
                                    sig_len) == AEAD_ERR_AUTH_FAILED);
    msg[0] ^= 0x80u;

    /* Tampered context (same length, different byte). */
    ctx[7] ^= 0x01u;
    AEAD_CHECK(aead_pq_mldsa_verify(alg, pk, pk_len, msg, sizeof(msg), ctx,
                                    sizeof(ctx), sig,
                                    sig_len) == AEAD_ERR_AUTH_FAILED);
    ctx[7] ^= 0x01u;

    /* Tampered public key. */
    pk[100] ^= 0x01u;
    AEAD_CHECK(aead_pq_mldsa_verify(alg, pk, pk_len, msg, sizeof(msg), ctx,
                                    sizeof(ctx), sig,
                                    sig_len) == AEAD_ERR_AUTH_FAILED);
    pk[100] ^= 0x01u;

    /* A signature from a different key. */
    {
        static uint8_t pk2[MAX_PK];
        static uint8_t sk2[MAX_SK];

        AEAD_CHECK(aead_pq_mldsa_keygen_derand(alg, kat_mldsa_44_det[1].xi,
                                               pk2, sizeof(pk2), sk2,
                                               sizeof(sk2)) == AEAD_OK);
        AEAD_CHECK(aead_pq_mldsa_verify(alg, pk2, pk_len, msg, sizeof(msg),
                                        ctx, sizeof(ctx), sig,
                                        sig_len) == AEAD_ERR_AUTH_FAILED);
    }

    /* Signature truncation / extension is a structural error. */
    AEAD_CHECK(aead_pq_mldsa_verify(alg, pk, pk_len, msg, sizeof(msg), ctx,
                                    sizeof(ctx), sig,
                                    sig_len - 1u) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_mldsa_verify(alg, pk, pk_len, msg, sizeof(msg), ctx,
                                    sizeof(ctx), sig,
                                    sig_len + 1u) == AEAD_ERR_INVALID_ARG);

    /* Malformed hint: the hint section starts after c~ and z. */
    memcpy(bad, sig, sig_len);
    bad[sig_len - 1u] = 0xffu;
    AEAD_CHECK(aead_pq_mldsa_verify(alg, pk, pk_len, msg, sizeof(msg), ctx,
                                    sizeof(ctx), bad,
                                    sig_len) == AEAD_ERR_AUTH_FAILED);

    aead_secure_zero(sk, sizeof(sk));
}

AEAD_TEST(mldsa_negative_arguments)
{
    static uint8_t pk[MAX_PK];
    static uint8_t sk[MAX_SK];
    static uint8_t sig[MAX_SIG];
    static uint8_t msg[8];
    size_t sig_len = 0u;
    uint8_t xi[32];
    uint8_t rnd[32];

    memset(xi, 0x33, sizeof(xi));
    memset(rnd, 0, sizeof(rnd));
    memset(msg, 0x44, sizeof(msg));

    AEAD_CHECK(aead_pq_mldsa_keygen_derand(AEAD_PQ_SIG_NONE, xi, pk,
                                           sizeof(pk), sk,
                                           sizeof(sk))
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_mldsa_keygen_derand(AEAD_PQ_SIG_COUNT, xi, pk,
                                           sizeof(pk), sk,
                                           sizeof(sk))
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_mldsa_keygen_derand(AEAD_PQ_SIG_MLDSA_44, NULL, pk,
                                           sizeof(pk), sk, sizeof(sk))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_mldsa_keygen_derand(AEAD_PQ_SIG_MLDSA_44, xi, NULL,
                                           sizeof(pk), sk, sizeof(sk))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_mldsa_keygen_derand(AEAD_PQ_SIG_MLDSA_44, xi, pk,
                                           PK_SZ[0] - 1u, sk, sizeof(sk))
               == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_pq_mldsa_keygen_derand(AEAD_PQ_SIG_MLDSA_44, xi, pk,
                                           sizeof(pk), sk, SK_SZ[0] - 1u)
               == AEAD_ERR_BUFFER_TOO_SMALL);

    AEAD_CHECK(aead_pq_mldsa_keygen_derand(AEAD_PQ_SIG_MLDSA_65, xi, pk,
                                           sizeof(pk), sk,
                                           sizeof(sk)) == AEAD_OK);

    AEAD_CHECK(aead_pq_mldsa_sign_derand(AEAD_PQ_SIG_MLDSA_65, sk,
                                         SK_SZ[1] - 1u, msg, sizeof(msg),
                                         NULL, 0u, rnd, sig, sizeof(sig),
                                         &sig_len) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_mldsa_sign_derand(AEAD_PQ_SIG_MLDSA_65, sk, SK_SZ[1],
                                         msg, sizeof(msg), NULL, 1u, rnd,
                                         sig, sizeof(sig), &sig_len)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_mldsa_sign_derand(AEAD_PQ_SIG_MLDSA_65, sk, SK_SZ[1],
                                         msg, sizeof(msg), msg, 256u, rnd,
                                         sig, sizeof(sig), &sig_len)
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_mldsa_sign_derand(AEAD_PQ_SIG_MLDSA_65, sk, SK_SZ[1],
                                         NULL, 4u, NULL, 0u, rnd, sig,
                                         sizeof(sig), &sig_len)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_mldsa_sign_derand(AEAD_PQ_SIG_MLDSA_65, sk, SK_SZ[1],
                                         msg, sizeof(msg), NULL, 0u, NULL,
                                         sig, sizeof(sig), &sig_len)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_mldsa_sign_derand(AEAD_PQ_SIG_MLDSA_65, sk, SK_SZ[1],
                                         msg, sizeof(msg), NULL, 0u, rnd,
                                         sig, SIG_SZ[1] - 1u, &sig_len)
               == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_pq_mldsa_sign_derand(AEAD_PQ_SIG_MLDSA_65, sk, SK_SZ[1],
                                         msg, sizeof(msg), NULL, 0u, rnd,
                                         sig, sizeof(sig),
                                         NULL) == AEAD_ERR_NULL_PTR);

    /* A 255-byte context is the documented maximum. */
    {
        static uint8_t bigctx[255];

        memset(bigctx, 0x77, sizeof(bigctx));
        AEAD_CHECK(aead_pq_mldsa_sign_derand(AEAD_PQ_SIG_MLDSA_65, sk,
                                             SK_SZ[1], msg, sizeof(msg),
                                             bigctx, sizeof(bigctx), rnd,
                                             sig, sizeof(sig),
                                             &sig_len) == AEAD_OK);
        AEAD_CHECK(aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, PK_SZ[1],
                                        msg, sizeof(msg), bigctx,
                                        sizeof(bigctx), sig,
                                        sig_len) == AEAD_OK);
        AEAD_CHECK(aead_pq_mldsa_sign_derand(AEAD_PQ_SIG_MLDSA_65, sk,
                                             SK_SZ[1], msg, sizeof(msg),
                                             bigctx, 256u, rnd, sig,
                                             sizeof(sig), &sig_len)
                   == AEAD_ERR_INVALID_ARG);
        AEAD_CHECK(aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, PK_SZ[1],
                                        msg, sizeof(msg), bigctx, 256u, sig,
                                        SIG_SZ[1]) == AEAD_ERR_INVALID_ARG);
    }

    /* An empty message is legal. */
    AEAD_CHECK(aead_pq_mldsa_sign_derand(AEAD_PQ_SIG_MLDSA_65, sk, SK_SZ[1],
                                         NULL, 0u, NULL, 0u, rnd, sig,
                                         sizeof(sig), &sig_len) == AEAD_OK);
    AEAD_CHECK(aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, PK_SZ[1], NULL,
                                    0u, NULL, 0u, sig,
                                    sig_len) == AEAD_OK);
    AEAD_CHECK(aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, NULL, PK_SZ[1],
                                    msg, sizeof(msg), NULL, 0u, sig,
                                    sig_len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, PK_SZ[1] - 1u,
                                    msg, sizeof(msg), NULL, 0u, sig,
                                    sig_len) == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, PK_SZ[1], msg,
                                    sizeof(msg), NULL, 0u, NULL,
                                    sig_len) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, PK_SZ[1], msg,
                                    sizeof(msg), NULL, 0u, sig,
                                    0u) == AEAD_ERR_INVALID_ARG);
}

/* ------------------------------------------------------------------ */
/* Determinism and pre-hash                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(mldsa_deterministic_and_prehash)
{
    static uint8_t pk[MAX_PK];
    static uint8_t sk[MAX_SK];
    static uint8_t sig1[MAX_SIG];
    static uint8_t sig2[MAX_SIG];
    static uint8_t msg[100];
    static uint8_t rnd[32];
    size_t len1 = 0u;
    size_t len2 = 0u;
    int i;

    memset(msg, 0x9c, sizeof(msg));
    memset(rnd, 0x5e, sizeof(rnd));

    for (i = 0; i < 3; i++) {
        AEAD_CHECK(aead_pq_mldsa_keygen_derand(ALGS[i], kat_mldsa_44_det[0].xi,
                                               pk, sizeof(pk), sk,
                                               sizeof(sk)) == AEAD_OK);
        /* Same rnd, same message, same signature. */
        AEAD_CHECK(aead_pq_mldsa_sign_derand(ALGS[i], sk, SK_SZ[i], msg,
                                             sizeof(msg), NULL, 0u, rnd,
                                             sig1, sizeof(sig1),
                                             &len1) == AEAD_OK);
        AEAD_CHECK(aead_pq_mldsa_sign_derand(ALGS[i], sk, SK_SZ[i], msg,
                                             sizeof(msg), NULL, 0u, rnd,
                                             sig2, sizeof(sig2),
                                             &len2) == AEAD_OK);
        AEAD_CHECK_EQ_U64(len1, len2);
        AEAD_CHECK(memcmp(sig1, sig2, len1) == 0);
        AEAD_CHECK(aead_pq_mldsa_verify(ALGS[i], pk, PK_SZ[i], msg,
                                        sizeof(msg), NULL, 0u, sig1,
                                        len1) == AEAD_OK);

        /* Pre-hash signatures round-trip and do not verify as pure. */
        AEAD_CHECK(aead_pq_mldsa_hash_sign_derand(ALGS[i], sk, SK_SZ[i], msg,
                                                  sizeof(msg), NULL, 0u,
                                                  rnd, sig2, sizeof(sig2),
                                                  &len2) == AEAD_OK);
        AEAD_CHECK_EQ_U64(len2, SIG_SZ[i]);
        AEAD_CHECK(aead_pq_mldsa_hash_verify(ALGS[i], pk, PK_SZ[i], msg,
                                             sizeof(msg), NULL, 0u, sig2,
                                             len2) == AEAD_OK);
        AEAD_CHECK(aead_pq_mldsa_verify(ALGS[i], pk, PK_SZ[i], msg,
                                        sizeof(msg), NULL, 0u, sig2,
                                        len2) == AEAD_ERR_AUTH_FAILED);
        AEAD_CHECK(aead_pq_mldsa_hash_verify(ALGS[i], pk, PK_SZ[i], msg,
                                             sizeof(msg), NULL, 0u, sig1,
                                             len1) == AEAD_ERR_AUTH_FAILED);
        aead_secure_zero(sk, sizeof(sk));
    }
}

/* The randomised wrapper draws its own 32-byte seed; the only things it may be
 * asserted to do are (a) produce a signature the matching verifier accepts,
 * (b) actually randomise (two calls differ), and (c) stay in the pre-hash
 * domain, i.e. not verify as a pure signature.  Anything stronger would pin an
 * implementation detail the header does not promise. */
AEAD_TEST(mldsa_hash_sign_randomised_wrapper)
{
    static uint8_t pk[MAX_PK];
    static uint8_t sk[MAX_SK];
    static uint8_t sig1[MAX_SIG];
    static uint8_t sig2[MAX_SIG];
    static uint8_t msg[64];
    size_t len1 = 0u;
    size_t len2 = 0u;
    int i;

    memset(msg, 0x3d, sizeof(msg));

    for (i = 0; i < 3; i++) {
        AEAD_CHECK(aead_pq_mldsa_keygen_derand(ALGS[i], kat_mldsa_44_det[0].xi,
                                               pk, sizeof(pk), sk,
                                               sizeof(sk)) == AEAD_OK);

        AEAD_CHECK(aead_pq_mldsa_hash_sign(ALGS[i], sk, SK_SZ[i], msg,
                                           sizeof(msg), NULL, 0u, sig1,
                                           sizeof(sig1), &len1) == AEAD_OK);
        AEAD_CHECK_EQ_U64(len1, SIG_SZ[i]);
        AEAD_CHECK(aead_pq_mldsa_hash_verify(ALGS[i], pk, PK_SZ[i], msg,
                                             sizeof(msg), NULL, 0u, sig1,
                                             len1) == AEAD_OK);
        AEAD_CHECK(aead_pq_mldsa_verify(ALGS[i], pk, PK_SZ[i], msg,
                                        sizeof(msg), NULL, 0u, sig1,
                                        len1) == AEAD_ERR_AUTH_FAILED);

        /* Hedged signing must not be deterministic across two calls. */
        AEAD_CHECK(aead_pq_mldsa_hash_sign(ALGS[i], sk, SK_SZ[i], msg,
                                           sizeof(msg), NULL, 0u, sig2,
                                           sizeof(sig2), &len2) == AEAD_OK);
        AEAD_CHECK_EQ_U64(len2, SIG_SZ[i]);
        AEAD_CHECK_MSG(memcmp(sig1, sig2, len1) != 0,
                       "hash_sign produced identical signatures twice");
        AEAD_CHECK(aead_pq_mldsa_hash_verify(ALGS[i], pk, PK_SZ[i], msg,
                                             sizeof(msg), NULL, 0u, sig2,
                                             len2) == AEAD_OK);

        /* Signature buffer one byte short must be refused, and sig_len must
         * not be written on the failure path. */
        {
            size_t short_len = 0x5a5a5a5au;

            AEAD_CHECK(aead_pq_mldsa_hash_sign(ALGS[i], sk, SK_SZ[i], msg,
                                               sizeof(msg), NULL, 0u, sig1,
                                               SIG_SZ[i] - 1u,
                                               &short_len)
                       == AEAD_ERR_BUFFER_TOO_SMALL);
            AEAD_CHECK_EQ_U64(short_len, 0x5a5a5a5au);
        }

        aead_secure_zero(sk, sizeof(sk));
    }
}

/* The local SHA-2 used by HashML-DSA must agree with the public digest API. */
AEAD_TEST(mldsa_internal_sha2_matches_digest_api)
{
    static const struct {
        const char *msg;
        const char *sha256;
        const char *sha384;
        const char *sha512;
    } tv[3] = {
        { "",
          "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
          "38b060a751ac96384cd9327eb1b1e36a21fdb71114be07434c0cc7bf63f6e1da"
          "274edebfe76f65fbd51ad2f14898b95b",
          "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce"
          "47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e" },
        { "abc",
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed"
          "8086072ba1e7cc2358baeca134c825a7",
          "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
          "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f" },
        { "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
          "3391fdddfc8dc7393707a65b1b4709397cf8b1d162af05abfe8f450de5f36bc6"
          "b0455a8520bc4e6f5fe95b1fe3c8452b",
          "204a8fc6dda82f0a0ced7beb8e08a41657c16ef468b228a8279be331a703c335"
          "96fd15c13b1b07f9aa1d3bea57789ca031ad85c7a71dd70354ec631238ca3445" }
    };
    unsigned i;

    for (i = 0u; i < 3u; i++) {
        uint8_t out[64];
        uint8_t ref[64];
        size_t n = strlen(tv[i].msg);

        AEAD_CHECK(aead_hex_decode(tv[i].sha256, ref, sizeof(ref), &n) == 0);
        aead_pq_sha256(out, (const uint8_t *)tv[i].msg, strlen(tv[i].msg));
        AEAD_CHECK(memcmp(out, ref, 32u) == 0);

        n = sizeof(ref);
        AEAD_CHECK(aead_hex_decode(tv[i].sha384, ref, sizeof(ref), &n) == 0);
        aead_pq_sha384(out, (const uint8_t *)tv[i].msg, strlen(tv[i].msg));
        AEAD_CHECK(memcmp(out, ref, 48u) == 0);

        n = sizeof(ref);
        AEAD_CHECK(aead_hex_decode(tv[i].sha512, ref, sizeof(ref), &n) == 0);
        aead_pq_sha512(out, (const uint8_t *)tv[i].msg, strlen(tv[i].msg));
        AEAD_CHECK(memcmp(out, ref, 64u) == 0);
    }
}
