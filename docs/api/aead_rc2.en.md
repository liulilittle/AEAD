# `aead_rc2.h` — RC2 block cipher (RFC 2268)

English | [简体中文](aead_rc2.zh.md)

---

## Functions and constants

RC2 is a variable-key-length 64-bit block cipher by Ron Rivest, specified in
RFC 2268. Its distinguishing feature is a separate **effective key length**: the
expanded key is derived from `key_len` bytes and then reduced to
`effective_bits`, which is what determines the actual strength. TLS export
suites used RC2 with 40 effective bits (`AEAD_RC2_TLS_EXPORT_KEY_BITS`).

RC2 is **obsolete**. It appears in TLS only in export-grade suites
(`0x0003`-`0x000A`) that RFC 8996 retires.

| Macro | Value |
| --- | --- |
| `AEAD_RC2_BLOCK_SIZE` | 8 |
| `AEAD_RC2_MIN_KEY_SIZE` | 1 |
| `AEAD_RC2_MAX_KEY_SIZE` | 128 |
| `AEAD_RC2_MIN_EFFECTIVE_BITS` | 1 |
| `AEAD_RC2_MAX_EFFECTIVE_BITS` | 1024 |
| `AEAD_RC2_TLS_EXPORT_KEY_BITS` | 40 |
| `AEAD_RC2_RK_WORDS` | 64 |
| `AEAD_RC2_KEY_BYTES` | 136 |

---

## `aead_rc2_init`

```c
aead_status aead_rc2_init(aead_rc2_key *ctx, const uint8_t *key,
                          size_t key_len, unsigned effective_bits);
```

| Item | Description |
| --- | --- |
| Parameters | `key_len` in 1..128; `effective_bits` in 1..1024 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_KEY_LEN` (either argument out of range) |
| On failure | `ctx` is fully zeroised, so a failed init never leaves a usable half-built schedule |
| Thread safety | yes |

### OpenSSL compatibility caveat

**OpenSSL 3.0.13's RC2 does not match RFC 2268 below 128 effective bits.** For
RFC 2268 §5 test vector 1 (zero key, zero plaintext, 63 effective bits) the RFC
value is `ebb773f993278eff` while OpenSSL returns `93cc73c9f74e3282`; OpenSSL
produces the same output for `key_len` 8 and 16.

This library follows **RFC 2268**, and its full RFC 2268 §5 vector set (including
the 63- and 129-bit cases) passes. Therefore:

- Treat the RFC KAT, not OpenSSL, as the oracle for any `effective_bits < 128`.
- OpenSSL can be used as a differential oracle only at 128 effective bits.

---

## `aead_rc2_clear`

```c
void aead_rc2_clear(aead_rc2_key *ctx);
```

Wipes the schedule. Safe on `NULL` and safe twice.

---

## `aead_rc2_encrypt_block` / `aead_rc2_decrypt_block`

```c
aead_status aead_rc2_encrypt_block(const aead_rc2_key *ctx,
                                   const uint8_t *in, uint8_t *out);
aead_status aead_rc2_decrypt_block(const aead_rc2_key *ctx,
                                   const uint8_t *in, uint8_t *out);
```

| Item | Description |
| --- | --- |
| Parameters | `in`/`out` — 8 bytes each |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_STATE` |
| In-place | `in == out` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| On failure | `out` is untouched |
| Thread safety | yes |
| Constant time | **no** — see below |

### Constant-time warning

RC2 is not constant time, for a specific and checkable reason: the **mash** step
in each round does `r[i] += k[r[i-1] & 63]`, a lookup into the 64-word round-key
array indexed by the round state, so the accessed cache line depends on secret
data. Key expansion additionally indexes the 256-byte PITABLE with key-derived
bytes. The mix steps themselves are table-free (add, AND, rotate by fixed
amounts); it is the mash lookup that leaks.

---

## `aead_rc2_encrypt_blocks` / `aead_rc2_decrypt_blocks`

```c
aead_status aead_rc2_encrypt_blocks(const aead_rc2_key *ctx,
                                    const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_rc2_decrypt_blocks(const aead_rc2_key *ctx,
                                    const uint8_t *in, uint8_t *out, size_t nblocks);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` |
| Errors | block-call errors, plus `AEAD_ERR_LENGTH_LIMIT` if `nblocks * 8` overflows `size_t` |
| `nblocks == 0` | successful no-op that still validates the context |
| In-place | supported; partial overlap rejected before the first write |

Measured 1.6-2.0x slower than OpenSSL at 128 effective bits; see
`docs/performance.md` §9.

---

## `aead_rc2_ecb_encrypt` / `aead_rc2_ecb_decrypt`

```c
aead_status aead_rc2_ecb_encrypt(const aead_rc2_key *ctx,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
aead_status aead_rc2_ecb_decrypt(const aead_rc2_key *ctx,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `len` — non-zero multiple of 8 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_INVALID_ARG` (`len == 0`), `AEAD_ERR_INCOMPLETE_BLOCK` (`len % 8 != 0`), `AEAD_ERR_BUFFER_TOO_SMALL` (`out_cap < len`) |

ECB is deterministic and leaks block equality. For KAT compliance and legacy
interop only.
