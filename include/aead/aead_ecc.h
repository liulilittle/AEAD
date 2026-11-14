/*
 * aead_ecc.h -- elliptic-curve key agreement and signatures.
 *
 * TLS 1.2 (RFC 5246) and TLS 1.3 (RFC 8446) both require ephemeral
 * elliptic-curve Diffie-Hellman for every mandatory cipher suite.  Without it
 * no AEAD in this library is reachable from TLS at all, which is why this
 * header exists.
 *
 * Covered:
 *   X25519   RFC 7748 (Montgomery ladder over GF(2^255-19))
 *   X448     RFC 7748 (Montgomery ladder over GF(2^448-2^224-1))
 *   P-256    FIPS 186-5 / SP 800-56A (NIST prime curve, 128-bit security)
 *   P-384    FIPS 186-5 / SP 800-56A (NIST prime curve, 192-bit security)
 *
 * Security notes that callers must respect:
 *
 *   - X25519/X448 reject a peer public key whose shared secret is all zero
 *     (small-order point); the function returns AEAD_ERR_AUTH_FAILED.  This is
 *     mandatory for TLS 1.3 (RFC 8446 section 7.4.2).
 *   - Scalar multiplication is implemented without secret-dependent branches
 *     or memory indexing.  The Montgomery ladder performs a conditional swap
 *     with a mask, never a jump.
 *   - NIST-curve public keys are validated on import: the point must satisfy
 *     the curve equation, must not be the point at infinity, and for ECDH the
 *     result must not be the point at infinity.
 *   - ECDSA nonces are derived deterministically per RFC 6979, so a repeated
 *     or biased nonce (which would leak the private key) cannot occur.
 *   - These routines do not implement TLS framing, transcript hashing or
 *     certificate parsing.  They are primitives.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_ECC_H
#define AEAD_ECC_H

#include "aead_common.h"
#include "aead_pubkey.h"   /* aead_hash_alg */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Curves                                                              */
/* ------------------------------------------------------------------ */

typedef enum aead_ecc_curve {
    AEAD_ECC_NONE = 0,
    AEAD_ECC_X25519 = 1,
    AEAD_ECC_X448 = 2,
    AEAD_ECC_P256 = 3,
    AEAD_ECC_P384 = 4,
    AEAD_ECC_COUNT = 5
} aead_ecc_curve;

/* Sizes in bytes.  All return 0 for AEAD_ECC_NONE or an out-of-range value. */

/* Private scalar / seed length: 32 for X25519, 56 for X448, 32 for P-256,
 * 48 for P-384. */
AEAD_API size_t aead_ecc_priv_bytes(aead_ecc_curve c);

/* Public key length: 32 for X25519, 56 for X448, 65 for P-256 (uncompressed
 * 0x04 || X || Y), 97 for P-384. */
AEAD_API size_t aead_ecc_pub_bytes(aead_ecc_curve c);

/* Shared secret length: 32 for X25519, 56 for X448, 32 for P-256 (X only),
 * 48 for P-384 (X only). */
AEAD_API size_t aead_ecc_shared_bytes(aead_ecc_curve c);

/* "X25519", "X448", "P-256", "P-384", or "none".  Static storage. */
AEAD_API const char *aead_ecc_curve_name(aead_ecc_curve c);

/* ECDSA signature length: 64 for P-256, 96 for P-384 (r || s, fixed width).
 * 0 for the Montgomery curves, which cannot sign. */
AEAD_API size_t aead_ecc_sig_bytes(aead_ecc_curve c);

/* ------------------------------------------------------------------ */
/* Key agreement                                                       */
/* ------------------------------------------------------------------ */

/*
 * Generate a key pair from the OS CSPRNG.
 *
 *   priv  receives aead_ecc_priv_bytes(c) bytes
 *   pub   receives aead_ecc_pub_bytes(c) bytes
 *
 * For X25519/X448 the private value is the raw scalar and is clamped inside
 * the scalar multiplication, exactly as RFC 7748 specifies, so the stored
 * bytes are the unclamped random value.  For the NIST curves the private
 * value is a uniformly random scalar in [1, n-1].
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_NOT_SUPPORTED (curve not
 * built in, or no entropy source), AEAD_ERR_INVALID_ARG.
 */
AEAD_API aead_status aead_ecc_keygen(aead_ecc_curve c, uint8_t *priv,
                                     uint8_t *pub);

/*
 * Deterministic key generation for test vectors.  `seed` must be exactly
 * aead_ecc_priv_bytes(c) bytes.  For X25519/X448 this is the raw scalar; for
 * the NIST curves the seed is reduced modulo the group order.
 */
AEAD_API aead_status aead_ecc_keygen_derand(aead_ecc_curve c,
                                            const uint8_t *seed,
                                            size_t seed_len, uint8_t *priv,
                                            uint8_t *pub);

/* Recompute the public key from a private key. */
AEAD_API aead_status aead_ecc_pub_from_priv(aead_ecc_curve c,
                                            const uint8_t *priv, uint8_t *pub);

/*
 * Diffie-Hellman: shared = priv * peer_pub.
 *
 * `shared` receives aead_ecc_shared_bytes(c) bytes.
 *
 * For the NIST curves `peer_pub` may be the uncompressed (65/97-byte) or the
 * compressed (33/49-byte) SEC1 encoding; the leading tag byte selects the
 * length, so the buffer only has to be large enough for the encoding used.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_INVALID_ARG (bad private
 * scalar), AEAD_ERR_AUTH_FAILED (X25519/X448: all-zero shared secret, i.e. a
 * small-order peer point; NIST curves: invalid peer point or infinity), or
 * AEAD_ERR_NOT_SUPPORTED.
 *
 * On AEAD_ERR_AUTH_FAILED `shared` is zeroised.
 */
AEAD_API aead_status aead_ecc_ecdh(aead_ecc_curve c, const uint8_t *priv,
                                   const uint8_t *peer_pub, uint8_t *shared);

/* ------------------------------------------------------------------ */
/* ECDSA (NIST curves only)                                            */
/* ------------------------------------------------------------------ */

/*
 * Sign `msg` after hashing it with `hash`.  The digest is truncated to the
 * leftmost min(bitlen(n), digest bits) bits as FIPS 186-5 requires.
 *
 * `sig` receives aead_ecc_sig_bytes(c) bytes: r || s, each big-endian and
 * zero-padded to the group order width.
 *
 * AEAD_HASH_SHA1, SHA-224, SHA-256, SHA-384 and SHA-512 are accepted, so the
 * primitive can replay the RFC 6979 and CAVP vectors.  TLS 1.2 and 1.3 forbid
 * SHA-1 signatures: that policy belongs to the TLS layer, which must only ask
 * for SHA-256 or stronger.  AEAD_HASH_NONE is AEAD_ERR_INVALID_ARG.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_INVALID_ARG,
 * AEAD_ERR_BUFFER_TOO_SMALL, AEAD_ERR_NOT_SUPPORTED (Montgomery curve),
 * AEAD_ERR_INTERNAL.
 */
AEAD_API aead_status aead_ecc_ecdsa_sign(aead_ecc_curve c, const uint8_t *priv,
                                         aead_hash_alg hash,
                                         const uint8_t *msg, size_t msg_len,
                                         uint8_t *sig, size_t sig_cap,
                                         size_t *sig_len);

/* Sign a precomputed digest.  `digest_len` must equal aead_hash_bytes(hash). */
AEAD_API aead_status aead_ecc_ecdsa_sign_digest(aead_ecc_curve c,
                                                const uint8_t *priv,
                                                aead_hash_alg hash,
                                                const uint8_t *digest,
                                                size_t digest_len,
                                                uint8_t *sig, size_t sig_cap,
                                                size_t *sig_len);

/* Verify.  Returns AEAD_OK, or AEAD_ERR_AUTH_FAILED for any bad signature
 * (never a padding-specific or structural code, so a verifier cannot be used
 * as an oracle). */
AEAD_API aead_status aead_ecc_ecdsa_verify(aead_ecc_curve c, const uint8_t *pub,
                                           aead_hash_alg hash,
                                           const uint8_t *msg, size_t msg_len,
                                           const uint8_t *sig, size_t sig_len);

AEAD_API aead_status aead_ecc_ecdsa_verify_digest(aead_ecc_curve c,
                                                  const uint8_t *pub,
                                                  aead_hash_alg hash,
                                                  const uint8_t *digest,
                                                  size_t digest_len,
                                                  const uint8_t *sig,
                                                  size_t sig_len);

/* ------------------------------------------------------------------ */
/* NIST-curve point encoding (SEC1)                                    */
/* ------------------------------------------------------------------ */

/*
 * Convert between the uncompressed (0x04 || X || Y) form used by every API
 * above and the compressed (0x02/0x03 || X) form used on the wire by some
 * protocols.
 *
 * `compressed_cap` must be at least 1 + aead_ecc_priv_bytes(c).
 */
AEAD_API aead_status aead_ecc_point_compress(aead_ecc_curve c,
                                             const uint8_t *pub,
                                             uint8_t *compressed,
                                             size_t compressed_cap,
                                             size_t *compressed_len);

/* Expand a compressed point back to uncompressed form and validate it. */
AEAD_API aead_status aead_ecc_point_decompress(aead_ecc_curve c,
                                               const uint8_t *compressed,
                                               size_t compressed_len,
                                               uint8_t *pub,
                                               size_t pub_cap);

/* Validate a public key without performing a DH operation. */
AEAD_API aead_status aead_ecc_pub_check(aead_ecc_curve c, const uint8_t *pub);

/* ------------------------------------------------------------------ */
/* Additions: TLS wire format, raw RFC 7748 access, capability query   */
/* ------------------------------------------------------------------ */

/*
 * TLS 1.2/1.3 carry ECDSA signatures as a DER ECDSA-Sig-Value
 * (SEQUENCE { INTEGER r, INTEGER s }), not as r || s.  These two functions
 * produce and consume that encoding directly, so a TLS layer does not have to
 * re-encode.  Both accept the same hash set as the raw entry points.
 *
 * `der_cap` must be at least 8 + 2 * (aead_ecc_sig_bytes(c) / 2 + 3); 72
 * bytes covers P-256 and 106 bytes covers P-384.
 */
AEAD_API aead_status aead_ecc_ecdsa_sign_der(aead_ecc_curve c,
                                             const uint8_t *priv,
                                             aead_hash_alg hash,
                                             const uint8_t *msg,
                                             size_t msg_len, uint8_t *der,
                                             size_t der_cap, size_t *der_len);

AEAD_API aead_status aead_ecc_ecdsa_verify_der(aead_ecc_curve c,
                                               const uint8_t *pub,
                                               aead_hash_alg hash,
                                               const uint8_t *msg,
                                               size_t msg_len,
                                               const uint8_t *der,
                                               size_t der_len);

/*
 * Raw RFC 7748 scalar multiplication.  These return the u-coordinate even
 * when it is all zero, so a caller can replay the RFC test vectors exactly;
 * aead_ecc_ecdh() is the entry point that performs the small-order check.
 */
AEAD_API aead_status aead_ecc_x25519(uint8_t out[32],
                                     const uint8_t scalar[32],
                                     const uint8_t point[32]);
AEAD_API aead_status aead_ecc_x448(uint8_t out[56],
                                   const uint8_t scalar[56],
                                   const uint8_t point[56]);

/* 1 when the curve is implemented in this build, 0 otherwise. */
AEAD_API int aead_ecc_supported(aead_ecc_curve c);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_ECC_H */
