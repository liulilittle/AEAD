/*
 * snippet_pq.c -- ML-KEM and ML-DSA.
 *
 * ML-KEM gives a shared secret plus a ciphertext; feeding that secret into an
 * AEAD is the caller's job (no hybrid combiner is provided).
 *
 * The ML-KEM decapsulation call returns AEAD_OK even for an invalid
 * ciphertext: FIPS-203 7.3 requires implicit rejection, and returning an error
 * would leak whether the ciphertext was valid.
 *
 * ML-DSA signing is NOT constant time (the rejection-sampling loop depends on
 * secret values); verification is deterministic.
 */
#include <aead/aead.h>
#include <aead/aead_pq.h>
#include <aead/aead_pq_sig.h>

#include <stdio.h>
#include <string.h>

int main(void)
{
    /* ---- ML-KEM-768: encapsulate, decapsulate, compare ---- */
    {
        enum { PK = 1184, SK = 2400, CT = 1088, SS = 32 };
        static uint8_t pk[PK];
        static uint8_t sk[SK];
        static uint8_t ct[CT];
        static uint8_t ss_send[SS];
        static uint8_t ss_recv[SS];
        aead_status st;

        st = aead_pq_mlkem_keygen(AEAD_PQ_KEM_MLKEM_768, pk, sizeof(pk), sk,
                                  sizeof(sk));
        if (st != AEAD_OK) {
            fprintf(stderr, "mlkem keygen: %s\n", aead_status_str(st));
            return 1;
        }
        st = aead_pq_mlkem_encaps(AEAD_PQ_KEM_MLKEM_768, pk, sizeof(pk), ct,
                                  sizeof(ct), ss_send);
        if (st != AEAD_OK) {
            fprintf(stderr, "mlkem encaps: %s\n", aead_status_str(st));
            return 1;
        }
        st = aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, sizeof(ct), sk,
                                  sizeof(sk), ss_recv);
        if (st != AEAD_OK) {
            fprintf(stderr, "mlkem decaps: %s\n", aead_status_str(st));
            return 1;
        }
        if (memcmp(ss_send, ss_recv, SS) != 0) {
            fputs("ML-KEM shared secret mismatch\n", stderr);
            return 1;
        }
        printf("ML-KEM-768 ok, shared secret %u bytes\n", (unsigned)SS);

        /* A corrupted ciphertext is NOT an error: implicit rejection means
         * decapsulation succeeds and returns a pseudorandom secret. */
        ct[0] ^= 0x01u;
        st = aead_pq_mlkem_decaps(AEAD_PQ_KEM_MLKEM_768, ct, sizeof(ct), sk,
                                  sizeof(sk), ss_recv);
        printf("ML-KEM-768 corrupted ct: %s (expect ok)\n",
               aead_status_str(st));
        printf("  secret differs from the valid one: %s\n",
               memcmp(ss_send, ss_recv, SS) != 0 ? "yes" : "no");
        memset(sk, 0, sizeof(sk));
    }

    /* ---- ML-DSA-65: keygen, sign, verify, reject a bad signature ---- */
    {
        enum { PK = 1952, SK = 4032, SIG = 3309 };
        static uint8_t pk[PK];
        static uint8_t sk[SK];
        static uint8_t sig[SIG];
        static uint8_t message[32];
        size_t sig_len = 0;
        aead_status st;

        memset(message, 0x42, sizeof(message));

        st = aead_pq_mldsa_keygen(AEAD_PQ_SIG_MLDSA_65, pk, sizeof(pk), sk,
                                  sizeof(sk));
        if (st != AEAD_OK) {
            fprintf(stderr, "mldsa keygen: %s\n", aead_status_str(st));
            return 1;
        }
        st = aead_pq_mldsa_sign(AEAD_PQ_SIG_MLDSA_65, sk, sizeof(sk), message,
                                sizeof(message), NULL, 0, sig, sizeof(sig),
                                &sig_len);
        if (st != AEAD_OK) {
            fprintf(stderr, "mldsa sign: %s\n", aead_status_str(st));
            return 1;
        }
        st = aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, sizeof(pk),
                                  message, sizeof(message), NULL, 0, sig,
                                  sig_len);
        if (st != AEAD_OK) {
            fprintf(stderr, "mldsa verify: %s\n", aead_status_str(st));
            return 1;
        }
        printf("ML-DSA-65 ok, signature %u bytes\n", (unsigned)sig_len);

        /* A bad signature is AEAD_ERR_AUTH_FAILED, not a structural error. */
        message[0] ^= 0x01u;
        st = aead_pq_mldsa_verify(AEAD_PQ_SIG_MLDSA_65, pk, sizeof(pk),
                                  message, sizeof(message), NULL, 0, sig,
                                  sig_len);
        printf("ML-DSA-65 tampered message: %s (expect auth failed)\n",
               aead_status_str(st));
        memset(sk, 0, sizeof(sk));
    }
    return 0;
}
