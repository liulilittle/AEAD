# `aead_pubkey.h` — RSA and DSA

English | [简体中文](aead_pubkey.zh.md)

---

## Functions and constants

RSA (RFC 8017) and DSA (FIPS 186-5) with DER/PEM serialisation. All functions
use fixed-size structs (`aead_rsa_priv`, `aead_rsa_pub`, `aead_dsa_*`) with no
pointers, so they can be copied and used at a new address.

| Hash id | Bytes |
| --- | --- |
| `AEAD_HASH_SHA1` | 20 |
| `AEAD_HASH_SHA224` | 28 |
| `AEAD_HASH_SHA256` | 32 |
| `AEAD_HASH_SHA384` | 48 |
| `AEAD_HASH_SHA512` | 64 |

```c
size_t aead_hash_bytes(aead_hash_alg alg);   /* 0 for NONE or out of range */
```

### Randomness hook

```c
typedef aead_status (*aead_pubkey_rng_fn)(uint8_t *out, size_t len);
void aead_pubkey_set_rng(aead_pubkey_rng_fn fn);
```

Affects key generation, OAEP encryption, PSS signing, DSA parameter/key
generation and prime generation **only**; never verification or decryption.
Passing `NULL` restores the OS CSPRNG. The hook is **process-global, not thread
local** — set it once at start-up before any thread uses the library.

---

## RSA key generation and checking

```c
aead_status aead_rsa_keygen(unsigned bits, unsigned rounds, aead_rsa_priv *priv);
aead_status aead_rsa_pub_from_priv(aead_rsa_pub *pub, const aead_rsa_priv *priv);
aead_status aead_rsa_priv_check(const aead_rsa_priv *priv);
```

| Item | Description |
| --- | --- |
| `bits` | modulus size (2048/3072/4096 are the useful values) |
| `rounds` | Miller-Rabin rounds for prime generation |
| `priv_check` | verifies `n == p*q`, `e*d == 1 mod lcm(p-1,q-1)` and the CRT values |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_NOT_SUPPORTED` (no entropy) |

---

## Raw RSA primitives (RFC 8017 §5)

```c
aead_status aead_rsa_rsaep (const aead_rsa_pub  *pub,  const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_rsadp (const aead_rsa_priv *priv, const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_rsasp1(const aead_rsa_priv *priv, const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_rsavp1(const aead_rsa_pub  *pub,  const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap, size_t *out_len);
```

`in` must be exactly the modulus length; the result is the same length. These
exist for KATs and for protocols that define their own padding. They are **not**
an encryption or signature scheme on their own.

---

## RSAES-PKCS1-v1_5 (RFC 8017 §7.2)

```c
aead_status aead_rsa_v15_encrypt      (const aead_rsa_pub  *pub, const uint8_t *msg, size_t msg_len,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_v15_decrypt      (const aead_rsa_priv *priv, const uint8_t *ct, size_t ct_len,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_v15_encrypt_seed (const aead_rsa_pub  *pub, const uint8_t *msg, size_t msg_len,
                                       const uint8_t *seed, size_t seed_len,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
```

| Item | Description |
| --- | --- |
| Padding | random non-zero bytes, so ciphertext differs between calls |
| Decrypt failure | **every** failure (wrong length, bad leading byte, missing separator, out-of-range integer) returns `AEAD_ERR_AUTH_FAILED` after the same work, and wipes `out` |
| `encrypt_seed` | deterministic variant for PKCS #1 vectors; `seed` length equals the number of padding bytes |

**Do not use PKCS#1 v1.5 encryption in new protocols.** It is inherently
vulnerable to Bleichenbacher-style oracles; the constant-time failure path here
reduces but does not eliminate the risk, and RFC 10015 deprecates the TLS 1.2
static-RSA path that used it.

---

## RSAES-OAEP (RFC 8017 §7.1)

```c
aead_status aead_rsa_oaep_encrypt     (const aead_rsa_pub  *pub, aead_hash_alg hash,
                                       const uint8_t *label, size_t label_len,
                                       const uint8_t *msg, size_t msg_len,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_oaep_decrypt     (const aead_rsa_priv *priv, aead_hash_alg hash,
                                       const uint8_t *label, size_t label_len,
                                       const uint8_t *ct, size_t ct_len,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_oaep_encrypt_seed(const aead_rsa_pub  *pub, aead_hash_alg hash,
                                       const uint8_t *label, size_t label_len,
                                       const uint8_t *msg, size_t msg_len,
                                       const uint8_t *seed,
                                       uint8_t *out, size_t out_cap, size_t *out_len);
```

| Item | Description |
| --- | --- |
| `hash` | selects both the label hash and MGF1; only SHA-1 and SHA-256 are accepted |
| `label` | may be `NULL` when `label_len == 0` |
| Decrypt failure | `AEAD_ERR_AUTH_FAILED`, `out` wiped |
| `encrypt_seed` | `seed` must be exactly the hash length |

---

## RSASSA-PKCS1-v1_5 (RFC 8017 §8.2)

```c
aead_status aead_rsa_v15_sign         (const aead_rsa_priv *priv, aead_hash_alg hash,
                                       const uint8_t *msg, size_t msg_len,
                                       uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_rsa_v15_verify       (const aead_rsa_pub  *pub,  aead_hash_alg hash,
                                       const uint8_t *msg, size_t msg_len,
                                       const uint8_t *sig, size_t sig_len);
aead_status aead_rsa_v15_sign_digest  (const aead_rsa_priv *priv, aead_hash_alg hash,
                                       const uint8_t *digest, size_t digest_len,
                                       uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_rsa_v15_verify_digest(const aead_rsa_pub  *pub,  aead_hash_alg hash,
                                       const uint8_t *digest, size_t digest_len,
                                       const uint8_t *sig, size_t sig_len);
```

Signature length is exactly the modulus length. Verify returns `AEAD_OK` or
`AEAD_ERR_AUTH_FAILED` only.

---

## RSASSA-PSS (RFC 8017 §8.1)

```c
#define AEAD_RSA_PSS_AUTO_SALT 0xffffffffu

aead_status aead_rsa_pss_sign     (const aead_rsa_priv *priv, aead_hash_alg hash,
                                   uint32_t salt_len, const uint8_t *msg, size_t msg_len,
                                   uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_rsa_pss_verify   (const aead_rsa_pub  *pub,  aead_hash_alg hash,
                                   uint32_t salt_len, const uint8_t *msg, size_t msg_len,
                                   const uint8_t *sig, size_t sig_len);
aead_status aead_rsa_pss_sign_salt(const aead_rsa_priv *priv, aead_hash_alg hash,
                                   const uint8_t *msg, size_t msg_len,
                                   const uint8_t *salt, size_t salt_len,
                                   uint8_t *sig, size_t sig_cap, size_t *sig_len);
```

| Parameter | Behaviour |
| --- | --- |
| `salt_len == AEAD_RSA_PSS_AUTO_SALT` | sign uses the hash length (the standard profile); verify accepts any fitting salt length, matching OpenSSL's default |
| other `salt_len` | that exact salt length is required |

`sign_salt` is the deterministic form for RFC 8017 appendix A.2.3 vectors.

---

## RSA DER and PEM

```c
typedef enum aead_rsa_format {
    AEAD_RSA_FORMAT_PKCS1_PRIVATE = 1,  /* RSAPrivateKey        */
    AEAD_RSA_FORMAT_PKCS8         = 2,  /* PrivateKeyInfo       */
    AEAD_RSA_FORMAT_PKCS1_PUBLIC  = 3,  /* RSAPublicKey         */
    AEAD_RSA_FORMAT_SPKI          = 4   /* SubjectPublicKeyInfo */
} aead_rsa_format;
```

Eight functions pair `{priv,pub}` × `{to,from}` × `{der,pem}`:

```c
aead_status aead_rsa_priv_to_der  (const aead_rsa_priv *priv, aead_rsa_format format, uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_priv_from_der(aead_rsa_priv *priv, aead_rsa_format format, const uint8_t *der, size_t der_len);
aead_status aead_rsa_pub_to_der   (const aead_rsa_pub  *pub,  aead_rsa_format format, uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_pub_from_der (aead_rsa_pub  *pub,  aead_rsa_format format, const uint8_t *der, size_t der_len);
aead_status aead_rsa_priv_to_pem  (const aead_rsa_priv *priv, aead_rsa_format format, char *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_priv_from_pem(aead_rsa_priv *priv, aead_rsa_format format, const char *pem);
aead_status aead_rsa_pub_to_pem   (const aead_rsa_pub  *pub,  aead_rsa_format format, char *out, size_t out_cap, size_t *out_len);
aead_status aead_rsa_pub_from_pem (aead_rsa_pub  *pub,  aead_rsa_format format, const char *pem);
```

| Item | Description |
| --- | --- |
| PEM output | base64, **64-column** lines, CRLF endings, matching armour |
| PEM input | accepts LF/CRLF/CR, ignores body whitespace, accepts any PEM label matching the requested format |
| `out` | NUL-terminated on success |
| Bound | a 4096-bit PKCS #8 key needs at most 2400 bytes; 3000 is a safe caller bound |

---

## DSA (FIPS 186-5)

Supported `(l_bits, n_bits)`: **(2048,224), (2048,256), (3072,256)**.

```c
aead_status aead_dsa_params_generate(unsigned l_bits, unsigned n_bits, aead_dsa_params *params);
aead_status aead_dsa_params_check   (const aead_dsa_params *params);
aead_status aead_dsa_keygen         (const aead_dsa_params *params, aead_dsa_priv *priv);
aead_status aead_dsa_pub_from_priv  (aead_dsa_pub *pub, const aead_dsa_priv *priv);
```

| Item | Description |
| --- | --- |
| `params_generate` | FIPS 186-5 A.2.1/A.2.3 probable-prime construction with SHA-256 seed derivation. **Slow**: tens of seconds to minutes for 3072/256. Generate once and cache; production systems use published groups |
| `params_check` | primality of p and q, subgroup order of g, sizes |

Signing and verification:

```c
aead_status aead_dsa_sign         (const aead_dsa_priv *priv, aead_hash_alg hash,
                                   const uint8_t *msg, size_t msg_len,
                                   uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_dsa_verify       (const aead_dsa_pub  *pub,  aead_hash_alg hash,
                                   const uint8_t *msg, size_t msg_len,
                                   const uint8_t *sig, size_t sig_len);
aead_status aead_dsa_sign_digest  (const aead_dsa_priv *priv, aead_hash_alg hash,
                                   const uint8_t *digest, size_t digest_len,
                                   uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_dsa_verify_digest(const aead_dsa_pub  *pub,  aead_hash_alg hash,
                                   const uint8_t *digest, size_t digest_len,
                                   const uint8_t *sig, size_t sig_len);
aead_status aead_dsa_k_rfc6979    (const aead_dsa_priv *priv, aead_hash_alg hash,
                                   const uint8_t *digest, size_t digest_len,
                                   uint8_t *k, size_t k_cap, size_t *k_len);
```

| Item | Description |
| --- | --- |
| Nonce | RFC 6979 deterministic |
| Hash | SHA-256/384/512; SHA-1/SHA-224 accepted for legacy parameter sets |
| Digest truncation | leftmost `min(N, outlen)` bits, as FIPS 186-5 requires |
| Signature | length `2 * q_bytes` |
| Verify failure | `AEAD_ERR_AUTH_FAILED` |
| `k_rfc6979` | exposes the deterministic `k` for KATs and external harnesses |

## DSA DER and PEM

```c
typedef enum aead_dsa_format {
    AEAD_DSA_FORMAT_PKCS8  = 1,   /* PrivateKeyInfo with DSA parameters   */
    AEAD_DSA_FORMAT_SPKI   = 2    /* SubjectPublicKeyInfo                 */
} aead_dsa_format;
```

Eight functions pair `{priv,pub}` × `{to,from}` × `{der,pem}`:

```c
aead_status aead_dsa_priv_to_der  (const aead_dsa_priv *priv, aead_dsa_format format, uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_dsa_priv_from_der(aead_dsa_priv *priv, aead_dsa_format format, const uint8_t *der, size_t der_len);
aead_status aead_dsa_pub_to_der   (const aead_dsa_pub  *pub,  aead_dsa_format format, uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_dsa_pub_from_der (aead_dsa_pub  *pub,  aead_dsa_format format, const uint8_t *der, size_t der_len);
aead_status aead_dsa_priv_to_pem  (const aead_dsa_priv *priv, aead_dsa_format format, char *out, size_t out_cap, size_t *out_len);
aead_status aead_dsa_priv_from_pem(aead_dsa_priv *priv, aead_dsa_format format, const char *pem);
aead_status aead_dsa_pub_to_pem   (const aead_dsa_pub  *pub,  aead_dsa_format format, char *out, size_t out_cap, size_t *out_len);
aead_status aead_dsa_pub_from_pem (aead_dsa_pub  *pub,  aead_dsa_format format, const char *pem);
```

| Item | Description |
| --- | --- |
| DER formats | `AEAD_DSA_FORMAT_PKCS8` for private, `AEAD_DSA_FORMAT_SPKI` for public |
| PEM output | base64, **64-column** lines, CRLF endings, matching armour |
| PEM input | accepts LF/CRLF/CR, ignores body whitespace, accepts any PEM label matching the requested format |
| `out` (DER/PEM) | NUL-terminated on success |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` (wrong format), `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_INTERNAL` (malformed DER) |

The DSA parameters (p, q, g) travel inside the PKCS #8 / SPKI structure; a
`from_der`/`from_pem` call therefore restores a fully usable key, not just the
secret scalar.

---

## Verification basis

RSA encryption and signatures interoperate with OpenSSL in both directions;
PKCS #1 v1.5 and OAEP follow RFC 8017; PSS is checked against the RFC's own test
vectors; DSA is validated against FIPS 186-5 and OpenSSL.
