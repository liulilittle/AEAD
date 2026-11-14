/*
 * aead_pq_slhdsa.h -- post-quantum signatures: SLH-DSA (FIPS-205, SPHINCS+).
 *
 * SLH-DSA is a stateless hash-based signature scheme standardized in FIPS 205.
 * It consists of three main components:
 *   - WOTS+ (One-Time Signature): uses hash chains for signing individual bytes
 *   - FORS (Few-Time Signature): Merkle tree forest for signing message digests
 *   - Hypertree: hierarchical Merkle tree structure for composing WOTS+ keys
 *
 * The implementation follows FIPS-205 exactly with domain-separated hashing:
 *   - SHA2 family uses SHA-256/SHA-512 with prepended addresses
 *   - SHAKE family uses SHAKE256 with pub_seed||address||data layout
 *   - PRF functions use HMAC-SHA or SHAKE construction per the standard
 *   - All address fields follow the exact byte layout in Section 4 of FIPS-205
 *
 * Parameters cover all 12 approved configurations:
 *   SHA2/SHAKE x {128s, 128f, 192s, 192f, 256s, 256f}
 *   where s = small signatures (slow) and f = fast signatures (large)
 *
 * Memory: no allocation, stack-only operation. Peak ~32KB for signing,
 * significantly less for keygen/verify. Every call zeroizes secrets on exit.
 *
 * Verification is constant-time with respect to message/signature content.
 * Invalid signatures return AEAD_ERR_AUTH_FAILED, structural errors get
 * their own codes. Key material is cleared before returning.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_PQ_SLHDSA_H
#define AEAD_PQ_SLHDSA_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum aead_pq_slhdsa_alg {
    AEAD_PQ_SLHDSA_NONE = 0,
    /* SHA2 family */
    AEAD_PQ_SLHDSA_SHA2_128S, AEAD_PQ_SLHDSA_SHA2_128F,
    AEAD_PQ_SLHDSA_SHA2_192S, AEAD_PQ_SLHDSA_SHA2_192F,
    AEAD_PQ_SLHDSA_SHA2_256S, AEAD_PQ_SLHDSA_SHA2_256F,
    /* SHAKE family */
    AEAD_PQ_SLHDSA_SHAKE_128S, AEAD_PQ_SLHDSA_SHAKE_128F,
    AEAD_PQ_SLHDSA_SHAKE_192S, AEAD_PQ_SLHDSA_SHAKE_192F,
    AEAD_PQ_SLHDSA_SHAKE_256S, AEAD_PQ_SLHDSA_SHAKE_256F,
    AEAD_PQ_SLHDSA_COUNT
} aead_pq_slhdsa_alg;

/* Size queries: never 0 for valid algorithms. Static values from FIPS-205 Table 2. */
AEAD_API size_t      aead_pq_slhdsa_public_key_bytes(aead_pq_slhdsa_alg a);
AEAD_API size_t      aead_pq_slhdsa_secret_key_bytes(aead_pq_slhdsa_alg a);
AEAD_API size_t      aead_pq_slhdsa_signature_bytes(aead_pq_slhdsa_alg a);
AEAD_API const char *aead_pq_slhdsa_name(aead_pq_slhdsa_alg a);

/*
 * Deterministic key generation from the three seeds given in the NIST ACVP
 * prompt files (skSeed, skPrf, pkSeed).
 *
 * SEED LENGTH IS NOT 16 FOR EVERY PARAMETER SET.  FIPS-205 defines the seed
 * length as n, which is 16 bytes for the 128-bit sets, 24 for the 192-bit
 * sets and 32 for the 256-bit sets.  Each of the three pointers must therefore
 * address at least n bytes, where n = aead_pq_slhdsa_public_key_bytes(a) / 2.
 * Passing a fixed 16-byte buffer for a 192- or 256-bit set is an out-of-bounds
 * read (measured with ASan: a 24-byte read from a 16-byte object).
 *
 * Format SK: [skSeed (n) || skPrf (n) || pkSeed (n) || root (n)]
 * Format PK: [pkSeed (n) || root (n)]
 *
 * For convenience, AEAD_PQ_SLHDSA_MAX_SEED_BYTES is the largest n (32), so a
 * caller that always allocates that much is correct for every parameter set.
 */
#define AEAD_PQ_SLHDSA_MAX_SEED_BYTES 32u

AEAD_API aead_status aead_pq_slhdsa_keygen_derand(
    aead_pq_slhdsa_alg a,
    const uint8_t *sk_seed, const uint8_t *sk_prf, const uint8_t *pk_seed,
    uint8_t *pk, size_t pk_cap, uint8_t *sk, size_t sk_cap);

/* Randomized key generation (uses the internal CSPRNG hook). */
AEAD_API aead_status aead_pq_slhdsa_keygen(
    aead_pq_slhdsa_alg a, uint8_t *pk, size_t pk_cap, uint8_t *sk, size_t sk_cap);

/*
 * Deterministic signing.  opt_rand is FIPS-205's optrand; like the key seeds
 * its length is n (16/24/32 depending on the parameter set), NOT always 16, so
 * it must address at least n = aead_pq_slhdsa_public_key_bytes(a) / 2 bytes.
 * Pass n zero bytes for pure deterministic mode.
 * ctx may be NULL only when ctx_len == 0; ctx_len must be at most 255.
 * Returns the signature length via sig_len.
 */
AEAD_API aead_status aead_pq_slhdsa_sign_derand(
    aead_pq_slhdsa_alg a, const uint8_t *sk, size_t sk_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *ctx, size_t ctx_len,
    const uint8_t *opt_rand,
    uint8_t *sig, size_t sig_cap, size_t *sig_len);

/* Hedged signing (fresh opt_rand from the internal CSPRNG hook). */
AEAD_API aead_status aead_pq_slhdsa_sign(
    aead_pq_slhdsa_alg a, const uint8_t *sk, size_t sk_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *ctx, size_t ctx_len,
    uint8_t *sig, size_t sig_cap, size_t *sig_len);

/* Verify: returns AEAD_OK if signature matches, AEAD_ERR_AUTH_FAILED otherwise.
 * Structural problems (wrong lengths, NULL pointers) return their own error codes.
 * Verification does not leak timing information about which part failed. */
AEAD_API aead_status aead_pq_slhdsa_verify(
    aead_pq_slhdsa_alg a, const uint8_t *pk, size_t pk_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *ctx, size_t ctx_len,
    const uint8_t *sig, size_t sig_len);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_PQ_SLHDSA_H */
