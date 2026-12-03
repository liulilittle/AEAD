# `aead_pq_sig.h` — post-quantum signatures: ML-DSA (FIPS-204)

English | [简体中文](aead_pq_sig.zh.md)

---

## Functions and constants

ML-DSA is the module-lattice signature scheme derived from CRYSTALS-Dilithium. Key
generation is deterministic from a 32-byte seed, signing is available in both the
deterministic (`rnd = 0^32`) and the hedged (rnd from a CSPRNG) variants, and
verification is deterministic.

The deterministic entry points are exposed because the CAVP/NIST KAT files are
defined in terms of the internal algorithms (FIPS-204 Algorithms 6/7/8) and
byte-exact reproducibility is otherwise impossible to test.

**Signatures are not constant time**: the rejection-sampling loop depends on
secret values. Verification is constant time with respect to the secret key
(there is none) and rejects malformed signatures without leaking the reason
through a different error code.

**Memory**: no allocation, and no context object. Every call runs on the caller's
stack; the peak requirement is about 133 KiB for signing, 105 KiB for key
generation and 100 KiB for verification (measured with `-fstack-usage` at
ML-DSA-87). A thread with a small stack must size it accordingly.

| Algorithm id | Notes |
| --- | --- |
| `AEAD_PQ_SIG_NONE` | sentinel |
| `AEAD_PQ_SIG_MLDSA_44` | NIST category 2 |
| `AEAD_PQ_SIG_MLDSA_65` | category 3 |
| `AEAD_PQ_SIG_MLDSA_87` | category 5 |
| `AEAD_PQ_SIG_COUNT` | sentinel |

---

## Size queries

```c
size_t      aead_pq_sig_public_key_bytes(aead_pq_sig_alg a);
size_t      aead_pq_sig_secret_key_bytes(aead_pq_sig_alg a);
size_t      aead_pq_sig_signature_bytes(aead_pq_sig_alg a);
const char *aead_pq_sig_name(aead_pq_sig_alg a);
```

| Item | Description |
| --- | --- |
| Returns | **never 0 for a valid algorithm**. Static values from FIPS-204 |
| Errors | none. 0 for an invalid algorithm |
| Thread safety | yes |
| Constant time | yes |

FIPS-204 sizes:

| Parameter set | pk | sk | sig |
| --- | --- | --- | --- |
| ML-DSA-44 | 1312 | 2560 | 2420 |
| ML-DSA-65 | 1952 | 4032 | 3309 |
| ML-DSA-87 | 2592 | 4896 | 4627 |

---

## `aead_pq_mldsa_keygen_derand`

```c
aead_status aead_pq_mldsa_keygen_derand(aead_pq_sig_alg a,
                                        const uint8_t xi[32],
                                        uint8_t *pk, size_t pk_cap,
                                        uint8_t *sk, size_t sk_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `xi` — 32-byte seed (FIPS-204 Algorithm 6: `H(xi || k || l, 128)`); `pk`/`sk` — output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL` |
| Thread safety | yes (no context) |
| Constant time | no |

---

## `aead_pq_mldsa_keygen`

```c
aead_status aead_pq_mldsa_keygen(aead_pq_sig_alg a,
                                 uint8_t *pk, size_t pk_cap,
                                 uint8_t *sk, size_t sk_cap);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK`. Uses the internal CSPRNG hook |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_INTERNAL` (CSPRNG failure) |
| Thread safety | yes |
| Constant time | no |

---

## `aead_pq_mldsa_sign_derand`

```c
aead_status aead_pq_mldsa_sign_derand(aead_pq_sig_alg a,
                                      const uint8_t *sk, size_t sk_len,
                                      const uint8_t *msg, size_t msg_len,
                                      const uint8_t *ctx, size_t ctx_len,
                                      const uint8_t rnd[32],
                                      uint8_t *sig, size_t sig_cap,
                                      size_t *sig_len);
```

| Item | Description |
| --- | --- |
| Parameters | `sk` — secret key; `msg` — message to sign; `ctx` — domain-separation context, may be NULL when `ctx_len == 0`, `ctx_len` at most 255; `rnd` — 32-byte randomness (FIPS-204 Algorithm 7 line 7). **Pass all-zero for deterministic mode**, random bytes for hedged mode; `sig` — output; `sig_len` — output signature length |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` (`ctx_len > 255`), `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_INTERNAL` (rejection sampling reached its bound) |
| **What `AEAD_ERR_INTERNAL` means** | the rejection-sampling loop is bounded (FIPS-204 Appendix C permits a finite bound). If the bound is reached the call returns `AEAD_ERR_INTERNAL` and writes nothing. **Not reachable in practice**: the per-iteration acceptance rate is several percent, so 1000 iterations fail with probability well below 2^-1000. It is reported as an internal failure rather than a caller error |
| Thread safety | yes (no context; everything on the stack) |
| Constant time | **no**. The rejection-sampling loop depends on secret values |

---

## `aead_pq_mldsa_sign`

```c
aead_status aead_pq_mldsa_sign(aead_pq_sig_alg a,
                               const uint8_t *sk, size_t sk_len,
                               const uint8_t *msg, size_t msg_len,
                               const uint8_t *ctx, size_t ctx_len,
                               uint8_t *sig, size_t sig_cap,
                               size_t *sig_len);
```

| Item | Description |
| --- | --- |
| Parameters | as above, but `rnd` is freshly generated by the internal CSPRNG hook (hedged mode) |
| Returns | `AEAD_OK` |
| Errors | as above, plus `AEAD_ERR_INTERNAL` (CSPRNG failure) |
| Thread safety | yes |
| Constant time | **no** |

**Hedged versus deterministic**: hedged mode (this function) is more robust
against side-channel and fault-injection attacks, because signing the same
message twice produces different outputs. Deterministic mode (`_derand` with an
all-zero `rnd`) is for reproducible test vectors. Hedged is recommended in
production.

---

## `aead_pq_mldsa_verify`

```c
aead_status aead_pq_mldsa_verify(aead_pq_sig_alg a,
                                 const uint8_t *pk, size_t pk_len,
                                 const uint8_t *msg, size_t msg_len,
                                 const uint8_t *ctx, size_t ctx_len,
                                 const uint8_t *sig, size_t sig_len);
```

| Item | Description |
| --- | --- |
| Parameters | `pk` — public key; `msg` — message; `ctx` — context; `sig` — signature to verify |
| Returns | `AEAD_OK` when the signature is valid |
| Errors | **`AEAD_ERR_AUTH_FAILED`** (invalid signature, including a malformed hint encoding, out-of-range z, or a mismatching challenge), `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` (wrong lengths) |
| **Key distinction** | **an invalid signature is `AEAD_ERR_AUTH_FAILED`, not a structural error.** A wrapper must not translate it into any other meaning |
| Thread safety | yes |
| Constant time | yes (with respect to the secret key; there is no secret here) |

**Why the error code is not finer**: a mismatching challenge, out-of-range z and a
malformed hint encoding all return the same `AEAD_ERR_AUTH_FAILED`. A finer
distinction would give an attacker a side channel to probe which part of the
signature was wrong.

---

## HashML-DSA (pre-hash variant)

```c
aead_status aead_pq_mldsa_hash_sign_derand(aead_pq_sig_alg a,
                                           const uint8_t *sk, size_t sk_len,
                                           const uint8_t *msg, size_t msg_len,
                                           const uint8_t *ctx, size_t ctx_len,
                                           const uint8_t rnd[32],
                                           uint8_t *sig, size_t sig_cap,
                                           size_t *sig_len);
aead_status aead_pq_mldsa_hash_sign(aead_pq_sig_alg a,
                                    const uint8_t *sk, size_t sk_len,
                                    const uint8_t *msg, size_t msg_len,
                                    const uint8_t *ctx, size_t ctx_len,
                                    uint8_t *sig, size_t sig_cap,
                                    size_t *sig_len);
aead_status aead_pq_mldsa_hash_verify(aead_pq_sig_alg a,
                                      const uint8_t *pk, size_t pk_len,
                                      const uint8_t *msg, size_t msg_len,
                                      const uint8_t *ctx, size_t ctx_len,
                                      const uint8_t *sig, size_t sig_len);
```

FIPS-204 Algorithms 4/5: the message is hashed with the algorithm's OID-identified
hash (SHA-256 for 44, SHA-384 for 65, SHA-512 for 87) before signing. The argument
list mirrors the pure variants; only the formatted message M' differs.

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` |
| Errors | the same as the corresponding pure variant |
| Thread safety | yes |
| Constant time | no for signing, yes for verification |

**Use case**: when the message is large and you want to stream-hash it before
signing (pre-hashing lets you avoid holding the whole message in memory). **Do
not** mix pure ML-DSA with HashML-DSA: their signatures do not verify against
each other.

---

## Security notes

- **Signing is not constant time.** If your threat model includes a local timing
  attacker and the signing key is on a path the attacker can trigger, this scheme
  is unsuitable (a property shared by every rejection-sampling lattice
  signature).
- **Stack requirement**: ML-DSA-87 signing peaks at about 133 KiB. A default
  Linux thread stack is usually 8 MiB, which is fine; embedded or custom
  small-stack threads must be enlarged explicitly.
- **The secret key must be zeroised.** The library does not do it for you. Use
  `aead_secure_zero()`.
- **`ctx` is domain separation.** When one key is used for several protocols,
  `ctx` must distinguish them. An empty context means no domain separation.
- **No local reference implementation to compare against.** Correctness rests on
  the official FIPS KATs.

---

## Performance

Measured on the reference machine (TSC cycles, median):

| Parameter set | keygen | sign | verify |
| --- | --- | --- | --- |
| ML-DSA-44 | 188 700 | 443 875 | 190 150 |
| ML-DSA-65 | 316 825 | 648 100 | 468 925 |
| ML-DSA-87 | 759 775 | 799 600 | 523 075 |

Variation reaches +/-20%. **No Montgomery/Barrett optimisation**, so roughly 2x
slower than an optimised implementation.

---

## See also

- [`aead_pq.h`](aead_pq.en.md) — ML-KEM
- [guide/post-quantum.en.md](../guide/post-quantum.en.md) — usage and security notes
- [performance.md](../performance.md) — full performance data
