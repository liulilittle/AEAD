/*
 * aead_pubkey.h -- public-key algorithms: RSA (PKCS #1 v2.2 / RFC 8017) and
 * DSA (FIPS 186-5).
 *
 * SCOPE AND STATUS
 *   - RSA: 2048/3072/4096-bit keys, e = 65537.  RSAES-PKCS1-v1_5,
 *     RSAES-OAEP (SHA-1 and SHA-256, MGF1 with the same hash),
 *     RSASSA-PKCS1-v1_5 and RSASSA-PSS (salt length = hash length).
 *   - DSA: (L,N) = (2048,224), (2048,256), (3072,256); signatures use
 *     RFC 6979 deterministic k.  Domain parameter generation follows
 *     FIPS 186-5 A.2 (probable primes, no provable-prime mode).
 *   - Encodings: PKCS #1 RSAPrivateKey / RSAPublicKey, PKCS #8
 *     PrivateKeyInfo, X.509 SubjectPublicKeyInfo, and PEM wrapping of those.
 *
 * THREAT MODEL / MISUSE
 *   - These are textbook implementations of the RFC schemes.  They do NOT
 *     implement implicit rejection, blinding or fault-attack countermeasures
 *     beyond constant-time modular exponentiation.  Do not expose the private
 *     operations to an attacker who can induce hardware faults.
 *   - PKCS #1 v1.5 encryption is only provided for legacy interoperability;
 *     new designs must use OAEP.  v1.5 decryption is a padding oracle unless
 *     the caller never reveals *why* it failed (this library returns one code).
 *   - RSA key generation requires an OS CSPRNG.  There is no deterministic
 *     key-generation entry point: a caller-supplied RNG is possible through
 *     aead_pubkey_set_rng(), but reproducible keys must never be used in
 *     production.
 *   - Signatures are computed with CRT.  The implementation verifies the
 *     result with the public exponent before returning (fault check); a
 *     mismatch is AEAD_ERR_INTERNAL.
 *
 * CONSTANT TIME
 *   - Modular exponentiation with the private exponent is a fixed-iteration
 *     Montgomery ladder.  Padding checks are branch-free and every decryption
 *     failure returns the same AEAD_ERR_AUTH_FAILED, whatever the reason.
 *   - DSA signing is NOT constant time: RFC 6979 derives k from the message
 *     and key with a variable-time HMAC loop and the modular inverse uses a
 *     fixed exponentiation, but the scalar arithmetic itself is variable time.
 *     Verification is public data only.
 *
 * MEMORY
 *   - No allocation anywhere.  The largest stack frame is about 12 KiB for
 *     RSA key generation (two 4096-bit primality tests) and about 8 KiB for
 *     RSA private operations.  Keys are caller-owned structs; they are
 *     plain byte arrays with no pointers and may be memcpy'd.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_PUBKEY_H
#define AEAD_PUBKEY_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Shared declarations                                                 */
/* ------------------------------------------------------------------ */

#define AEAD_RSA_MAX_BITS          4096u
#define AEAD_RSA_MAX_BYTES         512u    /* 4096 / 8                      */
#define AEAD_RSA_MAX_PRIME_BYTES   256u    /* p, q <= 2048 bits             */

#define AEAD_DSA_MAX_P_BYTES       384u    /* 3072 / 8                      */
#define AEAD_DSA_MAX_Q_BYTES       32u     /* 256 / 8                       */

/* Hash identifiers used by OAEP, PSS, PKCS #1 v1.5 signatures and DSA.
 * Appended to only. */
typedef enum aead_hash_alg {
    AEAD_HASH_NONE = 0,
    AEAD_HASH_SHA1 = 1,
    AEAD_HASH_SHA224 = 2,
    AEAD_HASH_SHA256 = 3,
    AEAD_HASH_SHA384 = 4,
    AEAD_HASH_SHA512 = 5,
    AEAD_HASH_COUNT
} aead_hash_alg;

/* Digest size in bytes; 0 for AEAD_HASH_NONE or an out-of-range value. */
AEAD_API size_t aead_hash_bytes(aead_hash_alg alg);

/*
 * Optional CSPRNG hook.  `fn` must fill `len` bytes and return AEAD_OK, or
 * return an error.  Passing NULL restores the OS CSPRNG (/dev/urandom,
 * SystemFunction036).  This affects key generation, OAEP encryption, PSS
 * signing, DSA parameter/key generation and prime generation only; it never
 * affects verification or decryption.
 *
 * The hook is global process state, not thread local.  Set it once during
 * start-up, before any thread uses the library.
 */
typedef aead_status (*aead_pubkey_rng_fn)(uint8_t *out, size_t len);
AEAD_API void aead_pubkey_set_rng(aead_pubkey_rng_fn fn);

/* ------------------------------------------------------------------ */
/* RSA keys                                                            */
/* ------------------------------------------------------------------ */

/*
 * Public key.  `n` and `e` are big-endian, left-padded with zeros to the
 * fixed array size, so two keys compare with memcmp on the arrays.  `bits` is
 * the exact modulus bit length (2048, 3072 or 4096 after key generation; any
 * value in [512, 4096] is accepted on import).
 */
typedef struct aead_rsa_pub {
    uint32_t bits;
    uint32_t reserved;                     /* zero                        */
    uint8_t  n[AEAD_RSA_MAX_BYTES];
    uint8_t  e[AEAD_RSA_MAX_BYTES];
} aead_rsa_pub;

/*
 * Private key.  The public half is embedded.  dp = d mod (p-1),
 * dq = d mod (q-1), qinv = q^-1 mod p (RFC 8017 A.1.2 field order).
 */
typedef struct aead_rsa_priv {
    aead_rsa_pub pub;
    uint8_t d[AEAD_RSA_MAX_BYTES];
    uint8_t p[AEAD_RSA_MAX_PRIME_BYTES];
    uint8_t q[AEAD_RSA_MAX_PRIME_BYTES];
    uint8_t dp[AEAD_RSA_MAX_PRIME_BYTES];
    uint8_t dq[AEAD_RSA_MAX_PRIME_BYTES];
    uint8_t qinv[AEAD_RSA_MAX_PRIME_BYTES];
} aead_rsa_priv;

/* Fill `pub` from the public part of `priv`. */
AEAD_API aead_status aead_rsa_pub_from_priv(aead_rsa_pub *pub,
                                            const aead_rsa_priv *priv);

/*
 * Generate a fresh RSA key with e = 65537.
 *
 *   bits    2048, 3072 or 4096.  Anything else is AEAD_ERR_INVALID_ARG.
 *   rounds  Miller-Rabin rounds per prime; 0 means 64.  Values below 32 are
 *           rejected (AEAD_ERR_INVALID_ARG): 64 random bases give an error
 *           bound far below 2^-128 for a 1024-bit prime.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_INVALID_ARG,
 * AEAD_ERR_NOT_SUPPORTED (no entropy source) or AEAD_ERR_INTERNAL.
 * On failure `priv` is zeroised.
 */
AEAD_API aead_status aead_rsa_keygen(unsigned bits, unsigned rounds,
                                     aead_rsa_priv *priv);

/* Consistency check: n == p*q, e*d == 1 mod lcm(p-1,q-1), CRT values match.
 * Returns AEAD_OK or AEAD_ERR_INVALID_ARG. */
AEAD_API aead_status aead_rsa_priv_check(const aead_rsa_priv *priv);

/*
 * Raw RSA primitives (RFC 8017 5.1.1 / 5.2.1).  The caller supplies an
 * integer of exactly the modulus length; the result is the same length.
 * These exist for KATs and for protocols that define their own padding.  They
 * are NOT a signature scheme and NOT an encryption scheme on their own.
 */
AEAD_API aead_status aead_rsa_rsaep(const aead_rsa_pub *pub,
                                    const uint8_t *in, size_t in_len,
                                    uint8_t *out, size_t out_cap,
                                    size_t *out_len);
AEAD_API aead_status aead_rsa_rsadp(const aead_rsa_priv *priv,
                                    const uint8_t *in, size_t in_len,
                                    uint8_t *out, size_t out_cap,
                                    size_t *out_len);
AEAD_API aead_status aead_rsa_rsasp1(const aead_rsa_priv *priv,
                                     const uint8_t *in, size_t in_len,
                                     uint8_t *out, size_t out_cap,
                                     size_t *out_len);
AEAD_API aead_status aead_rsa_rsavp1(const aead_rsa_pub *pub,
                                     const uint8_t *in, size_t in_len,
                                     uint8_t *out, size_t out_cap,
                                     size_t *out_len);

/* ------------------------------------------------------------------ */
/* RSAES-PKCS1-v1_5 (RFC 8017 7.2)                                     */
/* ------------------------------------------------------------------ */

/* Encrypt; `out_cap` must be at least the modulus length.  The padding is
 * random (non-zero bytes), so the ciphertext differs between calls. */
AEAD_API aead_status aead_rsa_v15_encrypt(const aead_rsa_pub *pub,
                                          const uint8_t *msg, size_t msg_len,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len);

/*
 * Decrypt.  Every failure - wrong length, wrong leading byte, missing
 * separator, out-of-range integer - returns AEAD_ERR_AUTH_FAILED after the
 * same amount of work, so the caller cannot build a padding oracle on the
 * return value.  `out` is wiped on failure.
 */
AEAD_API aead_status aead_rsa_v15_decrypt(const aead_rsa_priv *priv,
                                          const uint8_t *ct, size_t ct_len,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len);

/* Deterministic variant used by the PKCS #1 test vectors: `seed` supplies the
 * non-zero padding bytes (its length must be the number of padding bytes). */
AEAD_API aead_status aead_rsa_v15_encrypt_seed(const aead_rsa_pub *pub,
                                               const uint8_t *msg,
                                               size_t msg_len,
                                               const uint8_t *seed,
                                               size_t seed_len,
                                               uint8_t *out, size_t out_cap,
                                               size_t *out_len);

/* ------------------------------------------------------------------ */
/* RSAES-OAEP (RFC 8017 7.1)                                           */
/* ------------------------------------------------------------------ */

/*
 * Encrypt with OAEP.  `hash` selects both the label hash and the MGF1 hash
 * (RFC 8017 requires them to be the same for the standard parameter sets);
 * only AEAD_HASH_SHA1 and AEAD_HASH_SHA256 are accepted.  `label` may be NULL
 * when label_len == 0, which is the default empty label.
 */
AEAD_API aead_status aead_rsa_oaep_encrypt(const aead_rsa_pub *pub,
                                           aead_hash_alg hash,
                                           const uint8_t *label,
                                           size_t label_len,
                                           const uint8_t *msg, size_t msg_len,
                                           uint8_t *out, size_t out_cap,
                                           size_t *out_len);

/* Decrypt; any failure is AEAD_ERR_AUTH_FAILED and wipes `out`. */
AEAD_API aead_status aead_rsa_oaep_decrypt(const aead_rsa_priv *priv,
                                           aead_hash_alg hash,
                                           const uint8_t *label,
                                           size_t label_len,
                                           const uint8_t *ct, size_t ct_len,
                                           uint8_t *out, size_t out_cap,
                                           size_t *out_len);

/* Deterministic OAEP for KATs: `seed` must be exactly the hash length. */
AEAD_API aead_status aead_rsa_oaep_encrypt_seed(const aead_rsa_pub *pub,
                                                aead_hash_alg hash,
                                                const uint8_t *label,
                                                size_t label_len,
                                                const uint8_t *msg,
                                                size_t msg_len,
                                                const uint8_t *seed,
                                                uint8_t *out, size_t out_cap,
                                                size_t *out_len);

/* ------------------------------------------------------------------ */
/* RSASSA-PKCS1-v1_5 (RFC 8017 8.2)                                    */
/* ------------------------------------------------------------------ */

/* Sign the digest of `msg`.  `sig_cap` must be at least the modulus length;
 * the signature is exactly that long.  Any hash in aead_hash_alg except
 * AEAD_HASH_NONE is accepted. */
AEAD_API aead_status aead_rsa_v15_sign(const aead_rsa_priv *priv,
                                       aead_hash_alg hash,
                                       const uint8_t *msg, size_t msg_len,
                                       uint8_t *sig, size_t sig_cap,
                                       size_t *sig_len);

/* Verify.  Returns AEAD_OK or AEAD_ERR_AUTH_FAILED (never a padding-specific
 * code, so a verifier cannot be used as an oracle). */
AEAD_API aead_status aead_rsa_v15_verify(const aead_rsa_pub *pub,
                                         aead_hash_alg hash,
                                         const uint8_t *msg, size_t msg_len,
                                         const uint8_t *sig, size_t sig_len);

/* Sign a precomputed digest (the caller already hashed the message). */
AEAD_API aead_status aead_rsa_v15_sign_digest(const aead_rsa_priv *priv,
                                              aead_hash_alg hash,
                                              const uint8_t *digest,
                                              size_t digest_len,
                                              uint8_t *sig, size_t sig_cap,
                                              size_t *sig_len);
AEAD_API aead_status aead_rsa_v15_verify_digest(const aead_rsa_pub *pub,
                                                aead_hash_alg hash,
                                                const uint8_t *digest,
                                                size_t digest_len,
                                                const uint8_t *sig,
                                                size_t sig_len);

/* ------------------------------------------------------------------ */
/* RSASSA-PSS (RFC 8017 8.1)                                           */
/* ------------------------------------------------------------------ */

/* Sign with a random salt of `salt_len` bytes.  salt_len == 0 is permitted
 * (RFC 8017 allows it); AEAD_RSA_PSS_AUTO_SALT selects the hash length, which
 * is what the standard profiles use. */
#define AEAD_RSA_PSS_AUTO_SALT  0xffffffffu

AEAD_API aead_status aead_rsa_pss_sign(const aead_rsa_priv *priv,
                                       aead_hash_alg hash, uint32_t salt_len,
                                       const uint8_t *msg, size_t msg_len,
                                       uint8_t *sig, size_t sig_cap,
                                       size_t *sig_len);

/* Verify.  salt_len == AEAD_RSA_PSS_AUTO_SALT accepts any salt length that
 * fits (this is the interoperable behaviour and is what OpenSSL does by
 * default); any other value requires that exact salt length. */
AEAD_API aead_status aead_rsa_pss_verify(const aead_rsa_pub *pub,
                                         aead_hash_alg hash, uint32_t salt_len,
                                         const uint8_t *msg, size_t msg_len,
                                         const uint8_t *sig, size_t sig_len);

/* Deterministic PSS for KATs (RFC 8017 appendix A.2.3 fixes the salt). */
AEAD_API aead_status aead_rsa_pss_sign_salt(const aead_rsa_priv *priv,
                                            aead_hash_alg hash,
                                            const uint8_t *msg,
                                            size_t msg_len,
                                            const uint8_t *salt,
                                            size_t salt_len,
                                            uint8_t *sig, size_t sig_cap,
                                            size_t *sig_len);

/* ------------------------------------------------------------------ */
/* RSA DER / PEM                                                       */
/* ------------------------------------------------------------------ */

typedef enum aead_rsa_format {
    AEAD_RSA_FORMAT_PKCS1_PRIVATE = 1,  /* RSAPrivateKey            */
    AEAD_RSA_FORMAT_PKCS8         = 2,  /* PrivateKeyInfo           */
    AEAD_RSA_FORMAT_PKCS1_PUBLIC  = 3,  /* RSAPublicKey             */
    AEAD_RSA_FORMAT_SPKI          = 4   /* SubjectPublicKeyInfo     */
} aead_rsa_format;

/*
 * DER encode into `out`; `out_len` receives the exact length.  `out_cap` too
 * small is AEAD_ERR_BUFFER_TOO_SMALL.  A 4096-bit PKCS #8 key needs at most
 * 2400 bytes; 3000 is a safe caller-side bound for every format here.
 */
AEAD_API aead_status aead_rsa_priv_to_der(const aead_rsa_priv *priv,
                                          aead_rsa_format format,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len);
AEAD_API aead_status aead_rsa_priv_from_der(aead_rsa_priv *priv,
                                            aead_rsa_format format,
                                            const uint8_t *der, size_t der_len);
AEAD_API aead_status aead_rsa_pub_to_der(const aead_rsa_pub *pub,
                                         aead_rsa_format format,
                                         uint8_t *out, size_t out_cap,
                                         size_t *out_len);
AEAD_API aead_status aead_rsa_pub_from_der(aead_rsa_pub *pub,
                                           aead_rsa_format format,
                                           const uint8_t *der, size_t der_len);

/*
 * PEM: base64 with 64-column lines, CRLF line endings and the matching
 * "-----BEGIN X-----" / "-----END X-----" armour.  The parser accepts LF, CRLF
 * or CR line endings, ignores whitespace inside the body and accepts any of
 * the PEM labels that match the requested format, so files written by OpenSSL
 * load unchanged.  `pem` is NUL-terminated on success.
 */
AEAD_API aead_status aead_rsa_priv_to_pem(const aead_rsa_priv *priv,
                                          aead_rsa_format format,
                                          char *out, size_t out_cap,
                                          size_t *out_len);
AEAD_API aead_status aead_rsa_priv_from_pem(aead_rsa_priv *priv,
                                            aead_rsa_format format,
                                            const char *pem);
AEAD_API aead_status aead_rsa_pub_to_pem(const aead_rsa_pub *pub,
                                         aead_rsa_format format,
                                         char *out, size_t out_cap,
                                         size_t *out_len);
AEAD_API aead_status aead_rsa_pub_from_pem(aead_rsa_pub *pub,
                                           aead_rsa_format format,
                                           const char *pem);

/* ------------------------------------------------------------------ */
/* DSA (FIPS 186-5)                                                    */
/* ------------------------------------------------------------------ */

/*
 * Domain parameters.  `p`, `q`, `g` are big-endian and left-padded.
 * Supported (l_bits, n_bits): (2048,224), (2048,256), (3072,256).
 */
typedef struct aead_dsa_params {
    uint32_t l_bits;
    uint32_t n_bits;
    uint8_t  p[AEAD_DSA_MAX_P_BYTES];
    uint8_t  q[AEAD_DSA_MAX_Q_BYTES];
    uint8_t  g[AEAD_DSA_MAX_P_BYTES];
} aead_dsa_params;

typedef struct aead_dsa_pub {
    aead_dsa_params params;
    uint8_t y[AEAD_DSA_MAX_P_BYTES];
} aead_dsa_pub;

typedef struct aead_dsa_priv {
    aead_dsa_pub pub;
    uint8_t x[AEAD_DSA_MAX_Q_BYTES];
} aead_dsa_priv;

/*
 * Generate domain parameters (FIPS 186-5 A.2.1/A.2.3 probable-prime
 * construction, using SHA-256 for the seed derivation).  This is slow: expect
 * tens of seconds to minutes for 3072/256 on a single core, because the
 * generator search and the prime search are both expensive.  Use it once and
 * cache the parameters; production systems normally use published groups.
 */
AEAD_API aead_status aead_dsa_params_generate(unsigned l_bits,
                                              unsigned n_bits,
                                              aead_dsa_params *params);

/* Validate parameters (primality of p and q, subgroup order of g, sizes). */
AEAD_API aead_status aead_dsa_params_check(const aead_dsa_params *params);

/* Generate a key pair from parameters. */
AEAD_API aead_status aead_dsa_keygen(const aead_dsa_params *params,
                                     aead_dsa_priv *priv);

AEAD_API aead_status aead_dsa_pub_from_priv(aead_dsa_pub *pub,
                                            const aead_dsa_priv *priv);

/*
 * Sign with RFC 6979 deterministic k.  `hash` is SHA-256, SHA-384 or SHA-512
 * (SHA-1/SHA-224 are accepted for legacy parameter sets).  The digest is
 * truncated to the leftmost min(N, outlen) bits as FIPS 186-5 requires.
 * Signature length is 2 * q_bytes.
 */
AEAD_API aead_status aead_dsa_sign(const aead_dsa_priv *priv,
                                   aead_hash_alg hash,
                                   const uint8_t *msg, size_t msg_len,
                                   uint8_t *sig, size_t sig_cap,
                                   size_t *sig_len);

/* Verify.  Returns AEAD_OK or AEAD_ERR_AUTH_FAILED. */
AEAD_API aead_status aead_dsa_verify(const aead_dsa_pub *pub,
                                     aead_hash_alg hash,
                                     const uint8_t *msg, size_t msg_len,
                                     const uint8_t *sig, size_t sig_len);

/* Sign a precomputed digest (RFC 6979 k is then derived from the digest). */
AEAD_API aead_status aead_dsa_sign_digest(const aead_dsa_priv *priv,
                                          aead_hash_alg hash,
                                          const uint8_t *digest,
                                          size_t digest_len,
                                          uint8_t *sig, size_t sig_cap,
                                          size_t *sig_len);
AEAD_API aead_status aead_dsa_verify_digest(const aead_dsa_pub *pub,
                                            aead_hash_alg hash,
                                            const uint8_t *digest,
                                            size_t digest_len,
                                            const uint8_t *sig,
                                            size_t sig_len);

/* Expose the RFC 6979 k for KATs and for external test harnesses. */
AEAD_API aead_status aead_dsa_k_rfc6979(const aead_dsa_priv *priv,
                                        aead_hash_alg hash,
                                        const uint8_t *digest,
                                        size_t digest_len,
                                        uint8_t *k, size_t k_cap,
                                        size_t *k_len);

/* ------------------------------------------------------------------ */
/* DSA DER / PEM                                                       */
/* ------------------------------------------------------------------ */

typedef enum aead_dsa_format {
    AEAD_DSA_FORMAT_PKCS8  = 1,   /* PrivateKeyInfo with DSA parameters   */
    AEAD_DSA_FORMAT_SPKI   = 2    /* SubjectPublicKeyInfo                 */
} aead_dsa_format;

AEAD_API aead_status aead_dsa_priv_to_der(const aead_dsa_priv *priv,
                                          aead_dsa_format format,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len);
AEAD_API aead_status aead_dsa_priv_from_der(aead_dsa_priv *priv,
                                            aead_dsa_format format,
                                            const uint8_t *der, size_t der_len);
AEAD_API aead_status aead_dsa_pub_to_der(const aead_dsa_pub *pub,
                                         aead_dsa_format format,
                                         uint8_t *out, size_t out_cap,
                                         size_t *out_len);
AEAD_API aead_status aead_dsa_pub_from_der(aead_dsa_pub *pub,
                                           aead_dsa_format format,
                                           const uint8_t *der, size_t der_len);

AEAD_API aead_status aead_dsa_priv_to_pem(const aead_dsa_priv *priv,
                                          aead_dsa_format format,
                                          char *out, size_t out_cap,
                                          size_t *out_len);
AEAD_API aead_status aead_dsa_priv_from_pem(aead_dsa_priv *priv,
                                            aead_dsa_format format,
                                            const char *pem);
AEAD_API aead_status aead_dsa_pub_to_pem(const aead_dsa_pub *pub,
                                         aead_dsa_format format,
                                         char *out, size_t out_cap,
                                         size_t *out_len);
AEAD_API aead_status aead_dsa_pub_from_pem(aead_dsa_pub *pub,
                                           aead_dsa_format format,
                                           const char *pem);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_PUBKEY_H */
