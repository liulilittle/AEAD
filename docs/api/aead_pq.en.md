# `aead_pq.h` — post-quantum KEM: ML-KEM (FIPS-203)

English | [简体中文](aead_pq.zh.md)

---

## Functions and constants

ML-KEM supplies only a KEM: Encaps() produces a 32-byte shared secret and a
ciphertext, Decaps() recovers the same shared secret. **Feeding that secret to a
symmetric AEAD is the caller's job** (a hybrid combiner is deliberately out of
scope).

The deterministic entry points expose the internal FIPS-203 algorithms (keygen
from (d, z), encapsulation from m) because the CAVP/NIST KAT files are defined in
those terms and because reproducible vectors are otherwise impossible to check
byte for byte.

| Algorithm id | Notes |
| --- | --- |
| `AEAD_PQ_KEM_NONE` | sentinel |
| `AEAD_PQ_KEM_MLKEM_512` | NIST security category 1 |
| `AEAD_PQ_KEM_MLKEM_768` | category 3 |
| `AEAD_PQ_KEM_MLKEM_1024` | category 5 |
| `AEAD_PQ_KEM_COUNT` | sentinel |

---

## Size queries

```c
size_t      aead_pq_kem_public_key_bytes(aead_pq_kem k);
size_t      aead_pq_kem_secret_key_bytes(aead_pq_kem k);
size_t      aead_pq_kem_ciphertext_bytes(aead_pq_kem k);
size_t      aead_pq_kem_shared_secret_bytes(aead_pq_kem k);  /* 32 */
const char *aead_pq_kem_name(aead_pq_kem k);
```

| Item | Description |
| --- | --- |
| Returns | **never 0 for a valid algorithm**. Static values from FIPS-203 |
| Errors | none. 0 for an invalid algorithm (`name` returns `"none"`/`"unknown"`) |
| Thread safety | yes |
| Constant time | yes |

FIPS-203 sizes:

| Parameter set | pk | sk | ct | ss |
| --- | --- | --- | --- | --- |
| ML-KEM-512 | 800 | 1632 | 768 | 32 |
| ML-KEM-768 | 1184 | 2400 | 1088 | 32 |
| ML-KEM-1024 | 1568 | 3168 | 1568 | 32 |

---

## `aead_pq_mlkem_keygen_derand`

```c
aead_status aead_pq_mlkem_keygen_derand(aead_pq_kem k,
                                        const uint8_t d[32],
                                        const uint8_t z[32],
                                        uint8_t *pk, size_t pk_cap,
                                        uint8_t *sk, size_t sk_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `d` — 32-byte key-generation seed; `z` — 32-byte implicit-rejection seed; `pk`/`sk` — output buffers, capacity must be >= the corresponding size |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL` |
| Thread safety | yes (no context; everything is on the caller's stack) |
| Constant time | no (key generation is not a security-critical path; time depends on the parameter set, not on the seed) |

**Deterministic keygen is a KAT requirement**: CAVP vectors are defined in terms
of (d, z), so they must be reproducible exactly. Use the randomised
`aead_pq_mlkem_keygen` in production.

---

## `aead_pq_mlkem_keygen`

```c
aead_status aead_pq_mlkem_keygen(aead_pq_kem k,
                                 uint8_t *pk, size_t pk_cap,
                                 uint8_t *sk, size_t sk_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `pk`/`sk` — output, capacity must be >= the corresponding size |
| Returns | `AEAD_OK`. Uses the internal CSPRNG hook |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_INTERNAL` (CSPRNG failure) |
| Thread safety | yes |
| Constant time | no |

**CSPRNG hook**: the library does not embed an RNG. There is an internal hook in
`src/` that tests can replace; a production build needs the caller to supply a
system entropy source (the library does not provide one by default, by design: a
crypto library should not guess where entropy comes from). If the hook is not
populated, this function returns `AEAD_ERR_INTERNAL`.

---

## `aead_pq_mlkem_encaps_derand` / `aead_pq_mlkem_encaps`

```c
aead_status aead_pq_mlkem_encaps_derand(aead_pq_kem k,
                                        const uint8_t *pk, size_t pk_len,
                                        const uint8_t m[32],
                                        uint8_t *ct, size_t ct_cap,
                                        uint8_t ss[32]);
aead_status aead_pq_mlkem_encaps(aead_pq_kem k,
                                 const uint8_t *pk, size_t pk_len,
                                 uint8_t *ct, size_t ct_cap,
                                 uint8_t ss[32]);
```

| Item | Description |
| --- | --- |
| Parameters | `pk` — public key, `pk_len` must equal the corresponding size; `m` — 32-byte deterministic encapsulation message (`_derand` only); `ct` — ciphertext output; `ss` — 32-byte shared secret output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_INTERNAL` (CSPRNG failure in the randomised form) |
| Thread safety | yes |
| Constant time | encapsulation is constant time (depends only on the public key) |

---

## `aead_pq_mlkem_decaps`

```c
aead_status aead_pq_mlkem_decaps(aead_pq_kem k,
                                 const uint8_t *ct, size_t ct_len,
                                 const uint8_t *sk, size_t sk_len,
                                 uint8_t ss[32]);
```

| Item | Description |
| --- | --- |
| Parameters | `ct` — ciphertext, `ct_len` must equal the corresponding size; `sk` — secret key; `ss` — 32-byte shared secret output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL` |
| **Invalid ciphertext** | **MUST return `AEAD_OK` and write the implicit-rejection shared secret** (FIPS-203 7.3), **not an error** |
| Thread safety | yes |
| Constant time | **yes**. Implicit rejection exists precisely so that timing does not depend on ciphertext validity |

### Why an invalid ciphertext is not an error

Returning an error would leak whether the ciphertext was valid. An attacker can
construct candidate ciphertexts and watch the error code to recover information
about the private key. FIPS-203 therefore mandates implicit rejection:
decapsulation proceeds normally, and a failed tag check produces a pseudorandom
key instead of an error.

The correct caller pattern is: take `ss`, initialise an AEAD with it, and
decrypt. If the ciphertext was invalid, `ss` is wrong and AEAD authentication
fails -- that is the **only** signal that should reach the peer, and it does not
distinguish "invalid ciphertext" from "tampered message".

---

## Security notes

- **No hybrid combiner.** ML-KEM gives you a shared secret. Combining classical
  ECDH with ML-KEM output (for example HKDF of both) is the caller's job; the
  library deliberately does not do it, because the combiner's correctness depends
  on protocol context.
- **No local reference implementation to compare against.** Correctness rests on
  the official FIPS KATs (`post-quantum-cryptography/KAT`). This matters: an
  implementation that only passes self-consistency tests (encaps then decaps
  yields the same secret) can still be completely wrong.
- **No Montgomery/Barrett optimisation.** Measured at roughly 2x slower than an
  optimised implementation.
- **The secret key must be zeroised.** The library does not do it for you (there
  is no context object to clean up automatically). Use `aead_secure_zero()`
  explicitly.

---

## Performance

Measured on the reference machine (TSC cycles, median):

| Parameter set | keygen | encaps | decaps |
| --- | --- | --- | --- |
| ML-KEM-512 | 85 850 | 107 025 | 146 025 |
| ML-KEM-768 | 159 475 | 137 225 | 177 874 |
| ML-KEM-1024 | 192 525 | 202 050 | 254 100 |

Run-to-run variation reaches +/-20% under load on this machine, so these are
order-of-magnitude references, not precise benchmarks.

**No Montgomery/Barrett optimisation**, so roughly 2x slower than an optimised
implementation (such as liboqs' AVX2 build). That is a known, deliberate
trade-off: correctness and constant time first, speed afterwards.

---

## See also

- [`aead_pq_sig.h`](aead_pq_sig.en.md) — ML-DSA signatures
- [guide/post-quantum.en.md](../guide/post-quantum.en.md) — usage and security notes
- [performance.md](../performance.md) — full performance data
