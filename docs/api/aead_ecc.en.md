# `aead_ecc.h` — X25519, X448, NIST P-256/P-384, ECDH and ECDSA

English | [简体中文](aead_ecc.zh.md)

---

## Functions and constants

Four curves and three operations: key generation, ECDH, and ECDSA. X25519/X448
are Montgomery curves supporting only Diffie-Hellman; P-256/P-384 are Weierstrass
curves supporting both ECDH and ECDSA.

| Curve | priv | public | shared | ECDSA sig |
| --- | --- | --- | --- | --- |
| `AEAD_ECC_X25519` | 32 | 32 | 32 | n/a |
| `AEAD_ECC_X448` | 56 | 56 | 56 | n/a |
| `AEAD_ECC_P256` | 32 | 65 (uncompressed) | 32 | 64 |
| `AEAD_ECC_P384` | 48 | 97 (uncompressed) | 48 | 96 |

Size helpers return 0 for `AEAD_ECC_NONE` or an out-of-range value:

```c
size_t aead_ecc_priv_bytes  (aead_ecc_curve c);
size_t aead_ecc_pub_bytes   (aead_ecc_curve c);
size_t aead_ecc_shared_bytes(aead_ecc_curve c);
size_t aead_ecc_sig_bytes   (aead_ecc_curve c);
const char *aead_ecc_curve_name(aead_ecc_curve c);   /* static, never NULL */
int    aead_ecc_supported   (aead_ecc_curve c);      /* 1 in range, else 0 */
```

---

## Key generation

```c
aead_status aead_ecc_keygen(aead_ecc_curve c, uint8_t *priv, uint8_t *pub);
aead_status aead_ecc_keygen_derand(aead_ecc_curve c,
                                   const uint8_t *seed, size_t seed_len,
                                   uint8_t *priv, uint8_t *pub);
aead_status aead_ecc_pub_from_priv(aead_ecc_curve c,
                                   const uint8_t *priv, uint8_t *pub);
```

| Item | Description |
| --- | --- |
| `aead_ecc_keygen` | random keypair; `pub` receives `aead_ecc_pub_bytes(c)` bytes |
| X25519/X448 private | the **raw unclamped scalar**; clamping happens inside the scalar multiplication, exactly as RFC 7748 specifies |
| NIST private | uniform scalar in `[1, n-1]` |
| `aead_ecc_keygen_derand` | deterministic, for test vectors; `seed_len` must be at least `aead_ecc_priv_bytes(c)`; NIST seeds are reduced modulo the group order |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_NOT_SUPPORTED` (no entropy source), `AEAD_ERR_INVALID_ARG` |

---

## ECDH

```c
aead_status aead_ecc_ecdh(aead_ecc_curve c, const uint8_t *priv,
                          const uint8_t *peer_pub, uint8_t *shared);
```

| Item | Description |
| --- | --- |
| Result | `shared = priv * peer_pub`, `aead_ecc_shared_bytes(c)` bytes |
| NIST peer key | uncompressed (65/97) or compressed (33/49) SEC1; the leading tag selects the length |
| Errors | `AEAD_ERR_AUTH_FAILED` for a small-order X25519/X448 peer (all-zero shared secret) or an invalid/infinity NIST peer point |
| On `AUTH_FAILED` | `shared` is zeroised |
| Constant time | yes — Montgomery ladder / fixed-window scalar multiplication |

**You must use `aead_ecc_ecdh`, not the raw `aead_ecc_x25519`/`x448` entry
points, for key agreement**: only the former performs the small-order point
check.

---

## Raw RFC 7748 scalar multiplication

```c
aead_status aead_ecc_x25519(uint8_t out[32], const uint8_t scalar[32], const uint8_t point[32]);
aead_status aead_ecc_x448  (uint8_t out[56], const uint8_t scalar[56], const uint8_t point[56]);
```

Return the u-coordinate **even when it is all zero**, so the RFC 7748 test
vectors replay exactly. No small-order rejection happens here.

---

## ECDSA (NIST curves only)

```c
aead_status aead_ecc_ecdsa_sign  (aead_ecc_curve c, const uint8_t *priv, aead_hash_alg hash,
                                  const uint8_t *msg, size_t msg_len,
                                  uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_ecc_ecdsa_sign_digest(aead_ecc_curve c, const uint8_t *priv, aead_hash_alg hash,
                                  const uint8_t *digest, size_t digest_len,
                                  uint8_t *sig, size_t sig_cap, size_t *sig_len);
aead_status aead_ecc_ecdsa_verify(aead_ecc_curve c, const uint8_t *pub, aead_hash_alg hash,
                                  const uint8_t *msg, size_t msg_len,
                                  const uint8_t *sig, size_t sig_len);
aead_status aead_ecc_ecdsa_verify_digest(aead_ecc_curve c, const uint8_t *pub, aead_hash_alg hash,
                                  const uint8_t *digest, size_t digest_len,
                                  const uint8_t *sig, size_t sig_len);
```

| Item | Description |
| --- | --- |
| Signature format | raw `r \|\| s`, each zero-padded to the group-order width (`aead_ecc_sig_bytes`) |
| Accepted hashes | SHA-1, SHA-224, SHA-256, SHA-384, SHA-512; `AEAD_HASH_NONE` is `AEAD_ERR_INVALID_ARG` |
| Verify failure | always `AEAD_ERR_AUTH_FAILED`, never a structural code, so it cannot be used as an oracle |
| Nonce | deterministic per RFC 6979 |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_NOT_SUPPORTED` (Montgomery curve), `AEAD_ERR_INTERNAL` |

SHA-1 is accepted so the primitive can replay RFC 6979 and CAVP vectors.
**TLS 1.2/1.3 forbid SHA-1 signatures**; that policy belongs to the TLS layer,
which must request SHA-256 or stronger.

---

## DER signatures (TLS wire format)

```c
aead_status aead_ecc_ecdsa_sign_der  (aead_ecc_curve c, const uint8_t *priv, aead_hash_alg hash,
                                      const uint8_t *msg, size_t msg_len,
                                      uint8_t *der, size_t der_cap, size_t *der_len);
aead_status aead_ecc_ecdsa_verify_der(aead_ecc_curve c, const uint8_t *pub, aead_hash_alg hash,
                                      const uint8_t *msg, size_t msg_len,
                                      const uint8_t *der, size_t der_len);
```

TLS carries ECDSA signatures as `ECDSA-Sig-Value ::= SEQUENCE { INTEGER r, INTEGER s }`,
not as `r || s`. These two produce and consume that encoding directly.
`der_cap` must be at least `8 + 2 * (sig_bytes / 2 + 3)`; 72 bytes covers P-256
and 106 bytes covers P-384.

---

## Point encoding

```c
aead_status aead_ecc_point_compress  (aead_ecc_curve c, const uint8_t *pub, uint8_t *compressed, size_t compressed_cap, size_t *compressed_len);
aead_status aead_ecc_point_decompress(aead_ecc_curve c, const uint8_t *compressed, size_t compressed_len, uint8_t *pub, size_t pub_cap);
aead_status aead_ecc_pub_check       (aead_ecc_curve c, const uint8_t *pub);
```

| Function | Behaviour |
| --- | --- |
| `point_compress` | uncompressed → SEC1 compressed (33/49 bytes) |
| `point_decompress` | compressed → uncompressed, validating the curve equation |
| `pub_check` | validates that a public key is on the curve and not the identity |

`pub_check` is the cheap pre-validation to run on an untrusted peer key before
`ecdh`; `ecdh` validates again, so `pub_check` is an optimisation, not a
substitute.

---

## Verification basis

X25519/X448 against RFC 7748 §5.2/§6.1/§6.2; P-256/P-384 against NIST CAVP;
SEC1 compression round-trips; ECDH with compressed peer keys; small-order and
off-curve rejection; ECDSA tamper rejection; RFC 6979 deterministic nonces for
both NIST curves.
