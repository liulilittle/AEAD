/*
 * aead_pq_sig.h -- post-quantum signatures: ML-DSA (FIPS-204).
 *
 * ML-DSA is the module-lattice signature scheme derived from CRYSTALS-
 * Dilithium.  Key generation is deterministic from a 32-byte seed, signing is
 * available in both the deterministic (rnd = 0^32) and the hedged (rnd from a
 * CSPRNG) variants, and verification is deterministic.
 *
 * The deterministic entry points are exposed because the CAVP/NIST KAT files
 * are defined in terms of the internal algorithms (FIPS-204 Algorithms 6/7/8)
 * and byte-exact reproducibility is otherwise impossible to test.
 *
 * Signatures are not constant time: the rejection-sampling loop depends on
 * secret values.  Verification is constant time with respect to the secret
 * key (there is none) and rejects malformed signatures without leaking the
 * reason through a different error code.
 *
 * Memory: no allocation, and no context object.  Every call runs on the
 * caller's stack; the peak requirement is about 133 KiB for signing,
 * 105 KiB for key generation and 100 KiB for verification (measured with
 * -fstack-usage at ML-DSA-87, the largest parameter set).  A thread with a
 * small stack must size it accordingly.
 */
#ifndef AEAD_PQ_SIG_H
#define AEAD_PQ_SIG_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum aead_pq_sig_alg {
    AEAD_PQ_SIG_NONE = 0,
    AEAD_PQ_SIG_MLDSA_44,   /* NIST category 2 */
    AEAD_PQ_SIG_MLDSA_65,   /* category 3 */
    AEAD_PQ_SIG_MLDSA_87,   /* category 5 */
    AEAD_PQ_SIG_COUNT
} aead_pq_sig_alg;

/* Sizes: never 0 for a valid algorithm.  Static values from FIPS-204. */
AEAD_API size_t      aead_pq_sig_public_key_bytes(aead_pq_sig_alg a);
AEAD_API size_t      aead_pq_sig_secret_key_bytes(aead_pq_sig_alg a);
AEAD_API size_t      aead_pq_sig_signature_bytes(aead_pq_sig_alg a);
AEAD_API const char *aead_pq_sig_name(aead_pq_sig_alg a);

/* Deterministic key generation from the 32-byte seed xi (FIPS-204
 * Algorithm 6: H(xi || k || l, 128)). */
AEAD_API aead_status aead_pq_mldsa_keygen_derand(aead_pq_sig_alg a,
                                                 const uint8_t xi[32],
                                                 uint8_t *pk, size_t pk_cap,
                                                 uint8_t *sk, size_t sk_cap);

/* Randomised key generation (uses the internal CSPRNG hook). */
AEAD_API aead_status aead_pq_mldsa_keygen(aead_pq_sig_alg a,
                                          uint8_t *pk, size_t pk_cap,
                                          uint8_t *sk, size_t sk_cap);

/* Deterministic signing: rnd is the 32-byte randomness from Algorithm 7
 * line 7.  Pass an all-zero rnd for deterministic mode, or random bytes for
 * hedged mode.  ctx may be NULL only when ctx_len == 0; ctx_len must be at
 * most 255.  The signature is written to sig and its length to *sig_len.
 *
 * The rejection-sampling loop is bounded (FIPS-204 Appendix C permits a
 * finite bound).  If the bound is ever reached the call returns
 * AEAD_ERR_INTERNAL and writes nothing: that outcome is not reachable in
 * practice (the per-iteration acceptance rate is several percent, so 1000
 * iterations fail with probability well below 2^-1000) and is reported as an
 * internal failure rather than as a caller error. */
AEAD_API aead_status aead_pq_mldsa_sign_derand(aead_pq_sig_alg a,
                                               const uint8_t *sk, size_t sk_len,
                                               const uint8_t *msg, size_t msg_len,
                                               const uint8_t *ctx, size_t ctx_len,
                                               const uint8_t rnd[32],
                                               uint8_t *sig, size_t sig_cap,
                                               size_t *sig_len);

/* Hedged signing (fresh rnd from the internal CSPRNG hook). */
AEAD_API aead_status aead_pq_mldsa_sign(aead_pq_sig_alg a,
                                        const uint8_t *sk, size_t sk_len,
                                        const uint8_t *msg, size_t msg_len,
                                        const uint8_t *ctx, size_t ctx_len,
                                        uint8_t *sig, size_t sig_cap,
                                        size_t *sig_len);

/* Verification.  Returns AEAD_OK only when the signature is valid; an invalid
 * signature (including a malformed hint encoding, out-of-range z or a
 * mismatching challenge) returns AEAD_ERR_AUTH_FAILED.  Structural problems
 * (wrong lengths, NULL) return their own error code. */
AEAD_API aead_status aead_pq_mldsa_verify(aead_pq_sig_alg a,
                                          const uint8_t *pk, size_t pk_len,
                                          const uint8_t *msg, size_t msg_len,
                                          const uint8_t *ctx, size_t ctx_len,
                                          const uint8_t *sig, size_t sig_len);

/* Pre-hash (HashML-DSA, FIPS-204 Algorithms 4/5): the message is hashed with
 * the algorithm's OID-identified hash (SHA-256 for 44, SHA-384 for 65,
 * SHA-512 for 87) before signing.  The argument list mirrors the pure
 * variants; only the formatted message M' differs. */
AEAD_API aead_status aead_pq_mldsa_hash_sign_derand(aead_pq_sig_alg a,
                                                    const uint8_t *sk,
                                                    size_t sk_len,
                                                    const uint8_t *msg,
                                                    size_t msg_len,
                                                    const uint8_t *ctx,
                                                    size_t ctx_len,
                                                    const uint8_t rnd[32],
                                                    uint8_t *sig, size_t sig_cap,
                                                    size_t *sig_len);
AEAD_API aead_status aead_pq_mldsa_hash_sign(aead_pq_sig_alg a,
                                             const uint8_t *sk, size_t sk_len,
                                             const uint8_t *msg, size_t msg_len,
                                             const uint8_t *ctx, size_t ctx_len,
                                             uint8_t *sig, size_t sig_cap,
                                             size_t *sig_len);
AEAD_API aead_status aead_pq_mldsa_hash_verify(aead_pq_sig_alg a,
                                               const uint8_t *pk, size_t pk_len,
                                               const uint8_t *msg, size_t msg_len,
                                               const uint8_t *ctx, size_t ctx_len,
                                               const uint8_t *sig, size_t sig_len);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_PQ_SIG_H */
