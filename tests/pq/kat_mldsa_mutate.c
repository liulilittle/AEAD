/*
 * KAT-only harness used by the mutation red proofs (build/mutate_mldsa.sh).
 *
 * Deliberately not the CTest binary: it must fail as soon as any KAT byte
 * differs, and it must cover both the pure and the pre-hash variants so that
 * a mutation in the OID or in the pre-hash message formatting is caught.
 */
#include "aead/aead_pq_sig.h"
#include "kat_mldsa.h"
#include "kat_mldsa_hashed.h"

#include <stdio.h>
#include <string.h>

static unsigned fails;

static void run(aead_pq_sig_alg alg, const char *tag, const kat_mldsa_t *v,
                int prehash)
{
    unsigned i;

    for (i = 0; i < 5u; i++) {
        static uint8_t pk[2592], sk[4896], sig[4627];
        size_t siglen = 0;
        size_t pklen = aead_pq_sig_public_key_bytes(alg);
        size_t sklen = aead_pq_sig_secret_key_bytes(alg);
        aead_status st;

        st = aead_pq_mldsa_keygen_derand(alg, v[i].xi, pk, sizeof(pk),
                                         sk, sizeof(sk));
        if (st != AEAD_OK || memcmp(pk, v[i].pk, pklen) != 0 ||
            memcmp(sk, v[i].sk, sklen) != 0) {
            printf("FAIL %s count %d keygen (st=%d)\n", tag, v[i].count,
                   (int)st);
            fails++;
        }
        if (prehash != 0) {
            st = aead_pq_mldsa_hash_sign_derand(alg, v[i].sk, sklen, v[i].msg,
                                                v[i].msg_len, v[i].ctx,
                                                v[i].ctx_len, v[i].rnd, sig,
                                                sizeof(sig), &siglen);
        } else {
            st = aead_pq_mldsa_sign_derand(alg, v[i].sk, sklen, v[i].msg,
                                           v[i].msg_len, v[i].ctx,
                                           v[i].ctx_len, v[i].rnd, sig,
                                           sizeof(sig), &siglen);
        }
        if (st != AEAD_OK || siglen != aead_pq_sig_signature_bytes(alg) ||
            memcmp(sig, v[i].sm, siglen) != 0) {
            printf("FAIL %s count %d sign (st=%d len=%d)\n", tag, v[i].count,
                   (int)st, (int)siglen);
            fails++;
        }
        if (prehash != 0) {
            st = aead_pq_mldsa_hash_verify(alg, v[i].pk, pklen, v[i].msg,
                                           v[i].msg_len, v[i].ctx,
                                           v[i].ctx_len, v[i].sm,
                                           v[i].sm_len - v[i].msg_len);
        } else {
            st = aead_pq_mldsa_verify(alg, v[i].pk, pklen, v[i].msg,
                                      v[i].msg_len, v[i].ctx, v[i].ctx_len,
                                      v[i].sm, v[i].sm_len - v[i].msg_len);
        }
        if (st != AEAD_OK) {
            printf("FAIL %s count %d verify (st=%d)\n", tag, v[i].count,
                   (int)st);
            fails++;
        }
    }
}

int main(void)
{
    run(AEAD_PQ_SIG_MLDSA_44, "44-det", kat_mldsa_44_det, 0);
    run(AEAD_PQ_SIG_MLDSA_44, "44-hedged", kat_mldsa_44_hedged, 0);
    run(AEAD_PQ_SIG_MLDSA_65, "65-det", kat_mldsa_65_det, 0);
    run(AEAD_PQ_SIG_MLDSA_65, "65-hedged", kat_mldsa_65_hedged, 0);
    run(AEAD_PQ_SIG_MLDSA_87, "87-det", kat_mldsa_87_det, 0);
    run(AEAD_PQ_SIG_MLDSA_87, "87-hedged", kat_mldsa_87_hedged, 0);

    run(AEAD_PQ_SIG_MLDSA_44, "44-det-h", kat_mldsa_44_det_h, 1);
    run(AEAD_PQ_SIG_MLDSA_44, "44-hedged-h", kat_mldsa_44_hedged_h, 1);
    run(AEAD_PQ_SIG_MLDSA_65, "65-det-h", kat_mldsa_65_det_h, 1);
    run(AEAD_PQ_SIG_MLDSA_65, "65-hedged-h", kat_mldsa_65_hedged_h, 1);
    run(AEAD_PQ_SIG_MLDSA_87, "87-det-h", kat_mldsa_87_det_h, 1);
    run(AEAD_PQ_SIG_MLDSA_87, "87-hedged-h", kat_mldsa_87_hedged_h, 1);

    printf("fails=%u\n", fails);
    return fails != 0u;
}
