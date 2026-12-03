# `aead_pq_slhdsa.h` — post-quantum signatures: SLH-DSA (FIPS-205, SPHINCS+)

English | [简体中文](aead_pq_slhdsa.zh.md)

---

## Functions and constants

SLH-DSA is the **stateless hash-based signature** scheme standardised in FIPS-205.
It has three components:

- **WOTS+** (one-time signature): hash chains sign individual bytes.
- **FORS** (few-time signature): a Merkle tree forest signs the message digest.
- **Hypertree**: a hierarchical Merkle tree structure that composes WOTS+ keys.

The implementation follows FIPS-205 exactly, using domain-separated hashing:

- The SHA-2 family uses SHA-256/SHA-512 with prepended addresses.
- The SHAKE family uses SHAKE256 with the `pub_seed || address || data` layout.
- PRF functions use HMAC-SHA or SHAKE construction per the standard.
- All address fields follow the exact byte layout in Section 4 of FIPS-205.

Parameters cover all **12** approved configurations: SHA2/SHAKE x {128s, 128f, 192s,
192f, 256s, 256f}, where `s` = small signatures (slow) and `f` = fast signatures
(large).

**Memory**: no allocation, stack-only operation. Peak about 32 KiB for signing,
significantly less for keygen/verify. Every call zeroises secrets on exit.

**Verification is constant time with respect to message/signature content.** An
invalid signature returns `AEAD_ERR_AUTH_FAILED`; structural errors get their own
codes. Key material is cleared before returning.

| Algorithm id | Notes |
| --- | --- |
| `AEAD_PQ_SLHDSA_NONE` | sentinel |
| `AEAD_PQ_SLHDSA_SHA2_128S` … `_SHA2_256F` | SHA-2 family, 6 parameter sets |
| `AEAD_PQ_SLHDSA_SHAKE_128S` … `_SHAKE_256F` | SHAKE family, 6 parameter sets |
| `AEAD_PQ_SLHDSA_COUNT` | sentinel |

---

## Size queries

```c
size_t      aead_pq_slhdsa_public_key_bytes(aead_pq_slhdsa_alg a);
size_t      aead_pq_slhdsa_secret_key_bytes(aead_pq_slhdsa_alg a);
size_t      aead_pq_slhdsa_signature_bytes(aead_pq_slhdsa_alg a);
const char *aead_pq_slhdsa_name(aead_pq_slhdsa_alg a);
```

| Item | Description |
| --- | --- |
| Returns | **never 0 for a valid algorithm**. Static values from FIPS-205 Table 2 |
| Errors | none. 0 for an invalid algorithm (`name` returns `"none"`/`"unknown"`) |
| Thread safety | yes. Static values |
| Constant time | yes |

**Signature sizes vary enormously**: `128s` is about 7.9 KiB, `128f` about 17 KiB,
`256s` about 29.8 KiB. Use the query function; do not hard-code. The `s` variants
have small signatures but slow signing (more Merkle layers); `f` is the opposite.

---

## `aead_pq_slhdsa_keygen_derand`

```c
aead_status aead_pq_slhdsa_keygen_derand(
    aead_pq_slhdsa_alg a,
    const uint8_t sk_seed[16], const uint8_t sk_prf[16], const uint8_t pk_seed[16],
    uint8_t *pk, size_t pk_cap, uint8_t *sk, size_t sk_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `sk_seed`, `sk_prf`, `pk_seed` — 16-byte seeds each (ACVP prompt fields). **Note**: the header declares 16 bytes, but the 192/256-bit parameter sets internally use 24/32-byte seeds, so the caller must supply buffers of the corresponding length as given by the ACVP vectors (see "Contract issue" below) |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL` |
| SK format | `[skSeed (N) \|\| skPrf (N) \|\| pkSeed (N) \|\| root (N)]`, N = n/8 bytes |
| PK format | `[pkSeed (N) \|\| root (N)]` |
| N values | 16 for 128-bit security, 24 for 192-bit, 32 for 256-bit |
| Thread safety | yes (no context; everything on the caller's stack) |
| Constant time | no (key generation is not a security-critical path) |

**Deterministic keygen is a KAT requirement**: ACVP vectors are defined by these
three seeds, so they must be reproducible exactly. Use `aead_pq_slhdsa_keygen` in
production.

### Contract issue (needs upstream confirmation)

The header declares the three seed parameters as `const uint8_t sk_seed[16]`, while
the comment also states "`N=16` for 128-bit, `N=24` for 192-bit, `N=32` for
256-bit". In C, `uint8_t x[16]` as a parameter is equivalent to `uint8_t *x`, so
**the array size does not participate in type checking**: a caller passing 24 or 32
bytes produces no compile error or warning. That means **the contract is not
expressed at the type level**: a caller that takes the literal reading (supplying
only 16 bytes) reads out of bounds on a 192/256-bit parameter set.

When using this function on 192/256-bit parameter sets, you must supply `N`-byte
buffers. The issue is recorded here pending an upstream fix (a more honest
signature would be `const uint8_t *sk_seed` with a comment, or separate `_192` /
`_256` variants).

---

## `aead_pq_slhdsa_keygen`

```c
aead_status aead_pq_slhdsa_keygen(
    aead_pq_slhdsa_alg a, uint8_t *pk, size_t pk_cap, uint8_t *sk, size_t sk_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `pk`/`sk` — output, capacity must be >= the corresponding size |
| Returns | `AEAD_OK`. Uses the internal CSPRNG hook |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_INTERNAL` (CSPRNG failure) |
| Thread safety | yes |
| Constant time | no |

---

## `aead_pq_slhdsa_sign_derand`

```c
aead_status aead_pq_slhdsa_sign_derand(
    aead_pq_slhdsa_alg a, const uint8_t *sk, size_t sk_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *ctx, size_t ctx_len,
    const uint8_t opt_rand[16],
    uint8_t *sig, size_t sig_cap, size_t *sig_len);
```

| Item | Description |
| --- | --- |
| Parameters | `sk` — secret key; `msg` — message to sign; `ctx` — domain-separation context, may be NULL when `ctx_len == 0`, at most 255 bytes; `opt_rand` — 16-byte randomiser (FIPS-205's `optrand`). **Pass all-zero for pure deterministic mode**; `sig` — output; `sig_len` — output signature length |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` (`ctx_len > 255`), `AEAD_ERR_BUFFER_TOO_SMALL` |
| Thread safety | yes (no context; everything on the stack) |
| Constant time | the signing computation itself is hashing, but **overall time depends on message content** (the FORS tree traversal path). SLH-DSA has no rejection-sampling loop, so this is better than ML-DSA; but "signing time is independent of the message" still does not hold |

**What `opt_rand` means**: in pure SLH-DSA, `optrand` feeds `R = PRF_msg(SK.prf,
optrand, M')`. An all-zero `optrand` makes the signature fully deterministic (two
signatures of the same message are identical). That is needed for test-vector
reproduction but weakens fault-injection robustness in production.

---

## `aead_pq_slhdsa_sign`

```c
aead_status aead_pq_slhdsa_sign(
    aead_pq_slhdsa_alg a, const uint8_t *sk, size_t sk_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *ctx, size_t ctx_len,
    uint8_t *sig, size_t sig_cap, size_t *sig_len);
```

| Item | Description |
| --- | --- |
| Parameters | as above, but `opt_rand` is freshly generated by the internal CSPRNG hook (hedged mode) |
| Returns | `AEAD_OK` |
| Errors | as above, plus `AEAD_ERR_INTERNAL` (CSPRNG failure) |
| Thread safety | yes |
| Constant time | no (same as `_derand`) |

**Hedged is the production recommendation**: signing the same message twice
produces different outputs, resisting side channels and fault injection.

---

## `aead_pq_slhdsa_verify`

```c
aead_status aead_pq_slhdsa_verify(
    aead_pq_slhdsa_alg a, const uint8_t *pk, size_t pk_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *ctx, size_t ctx_len,
    const uint8_t *sig, size_t sig_len);
```

| Item | Description |
| --- | --- |
| Parameters | `pk` — public key; `msg` — message; `ctx` — context; `sig` — signature to verify |
| Returns | `AEAD_OK` when the signature is valid |
| Errors | **`AEAD_ERR_AUTH_FAILED`** (invalid signature), `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` (wrong lengths) |
| **Key distinction** | **an invalid signature is `AEAD_ERR_AUTH_FAILED`, not a structural error** |
| Thread safety | yes |
| Constant time | **constant time with respect to message/signature content**. Verification does not leak which part failed |

**What "constant time" precisely means here**: verification time depends only on the
parameter set and message length, never on signature content or which check failed.
It is **not** strict constant time (the Merkle traversal depth is a constant of the
parameter set, but the hash count scales with `sig_len`). That guarantee is enough
to avoid the side channel of "leaking the failure reason through an error code or
timing".

---

## Comparison with other PQC signatures

| Item | ML-DSA (FIPS-204) | SLH-DSA (FIPS-205) |
| --- | --- | --- |
| Mathematical basis | module lattice | hashing (Merkle trees) |
| Public key size | 1.3–2.6 KiB | 32–64 bytes |
| Secret key size | 2.5–4.9 KiB | 64–128 bytes |
| Signature size | 2.4–4.6 KiB | **7.9–29.8 KiB** |
| Signing speed | fast | **slow** (especially `s` variants) |
| Verification speed | fast | slow |
| Constant-time signing | **no** (rejection sampling) | closer (no rejection sampling) |
| Security assumption | lattice problems (newer) | hash functions (most conservative) |
| Best for | general use | most conservative assumptions, where signature size is not critical |

**Recommendations**:

- Need small, fast signatures -> ML-DSA.
- Need the smallest public keys, the most conservative security assumption, and can
  accept large, slow signatures -> SLH-DSA.
- The two can coexist (for example a certificate chain with ML-DSA intermediates and
  an SLH-DSA root).

---

## Security notes

- **The secret key must be zeroised.** The library does not do it for you (there is
  no context object). Use `aead_secure_zero()`.
- **`ctx` is domain separation.** When one key is used for several protocols, `ctx`
  must distinguish them. An empty context means no domain separation.
- **All-zero `opt_rand` = deterministic.** Use the hedged version in production.
- **No local reference implementation to compare against.** Correctness rests on the
  official FIPS-205 KATs (ACVP vectors).
- **Stack requirement**: signing peaks at about 32 KiB. Much less than ML-DSA's
  133 KiB, but small-stack threads still need attention.
- **Signature size is not fixed**: it varies enormously across parameter sets (7.9
  KiB to 29.8 KiB). Protocol design must accommodate the largest, or determine it
  dynamically with the query function.

---

## See also

- [`aead_pq_sig.h`](aead_pq_sig.en.md) — ML-DSA
- [`aead_pq.h`](aead_pq.en.md) — ML-KEM
- [guide/post-quantum.en.md](../guide/post-quantum.en.md) — usage and security notes
