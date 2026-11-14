/*
 * aead_pq.h -- post-quantum KEM: ML-KEM (FIPS-203).
 *
 * ML-KEM supplies only a KEM: Encaps() produces a 32-byte shared secret and a
 * ciphertext, Decaps() recovers the same shared secret.  Feeding that secret to
 * a symmetric AEAD is the caller's job (a hybrid combiner is deliberately out
 * of scope).
 *
 * The deterministic entry points expose the internal FIPS-203 algorithms
 * (keygen from (d, z), encapsulation from m) because the CAVP/NIST KAT files
 * are defined in those terms and because reproducible vectors are otherwise
 * impossible to check byte for byte.
 */
#ifndef AEAD_PQ_H
#define AEAD_PQ_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum aead_pq_kem {
    AEAD_PQ_KEM_NONE = 0,
    AEAD_PQ_KEM_MLKEM_512,      /* NIST security category 1 */
    AEAD_PQ_KEM_MLKEM_768,      /* category 3 */
    AEAD_PQ_KEM_MLKEM_1024,     /* category 5 */
    AEAD_PQ_KEM_COUNT
} aead_pq_kem;

/* Sizes: never 0 for a valid algorithm.  Static values from FIPS-203. */
AEAD_API size_t      aead_pq_kem_public_key_bytes(aead_pq_kem k);
AEAD_API size_t      aead_pq_kem_secret_key_bytes(aead_pq_kem k);
AEAD_API size_t      aead_pq_kem_ciphertext_bytes(aead_pq_kem k);
AEAD_API size_t      aead_pq_kem_shared_secret_bytes(aead_pq_kem k);  /* 32 */
AEAD_API const char *aead_pq_kem_name(aead_pq_kem k);

/* Deterministic key generation from (d, z) -- the FIPS-203 internal API that
 * the KAT files exercise.  Exposed because the KAT is defined this way and
 * because deterministic keygen is required for reproducible test vectors. */
AEAD_API aead_status aead_pq_mlkem_keygen_derand(aead_pq_kem k,
                                                 const uint8_t d[32],
                                                 const uint8_t z[32],
                                                 uint8_t *pk, size_t pk_cap,
                                                 uint8_t *sk, size_t sk_cap);

/* Randomised key generation (uses an internal CSPRNG hook). */
AEAD_API aead_status aead_pq_mlkem_keygen(aead_pq_kem k,
                                          uint8_t *pk, size_t pk_cap,
                                          uint8_t *sk, size_t sk_cap);

/* Deterministic encapsulation from the 32-byte message m (KAT API). */
AEAD_API aead_status aead_pq_mlkem_encaps_derand(aead_pq_kem k,
                                                 const uint8_t *pk, size_t pk_len,
                                                 const uint8_t m[32],
                                                 uint8_t *ct, size_t ct_cap,
                                                 uint8_t ss[32]);
/* Randomised encapsulation. */
AEAD_API aead_status aead_pq_mlkem_encaps(aead_pq_kem k,
                                          const uint8_t *pk, size_t pk_len,
                                          uint8_t *ct, size_t ct_cap,
                                          uint8_t ss[32]);

/* Decapsulation.  On an invalid ciphertext this MUST return AEAD_OK and write
 * the implicit-rejection shared secret (FIPS-203 section 7.3), NOT an error:
 * returning an error would leak whether the ciphertext was valid.  Only
 * structural problems (wrong sizes, NULL) return an error. */
AEAD_API aead_status aead_pq_mlkem_decaps(aead_pq_kem k,
                                          const uint8_t *ct, size_t ct_len,
                                          const uint8_t *sk, size_t sk_len,
                                          uint8_t ss[32]);

/* Hybrid: ML-KEM + X25519-style combiner is out of scope for this task. */

#ifdef __cplusplus
}
#endif

#endif /* AEAD_PQ_H */
