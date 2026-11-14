


























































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
