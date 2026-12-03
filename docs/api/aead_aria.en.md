# `aead_aria.h` — ARIA block cipher (RFC 5794)

English | [简体中文](aead_aria.zh.md)

---

## Functions and constants

ARIA (Academy, Research Institute, Agency) is a Korean 128-bit block cipher with
128/192/256-bit keys, standardised in RFC 5794. It appears in TLS suites
`0xC03C`-`0xC03F` (CBC) and `0xC050`-`0xC057` (GCM). The schedule lives in
`aead_aria_key`, independent of `aead_key`.

| Macro | Value |
| --- | --- |
| `AEAD_ARIA_BLOCK_SIZE` | 16 |
| `AEAD_ARIA_KEY_SIZE_128` / `_192` / `_256` | 16 / 24 / 32 |
| `AEAD_ARIA_MIN_KEY_SIZE` / `MAX_KEY_SIZE` | 16 / 32 |
| `AEAD_ARIA_MAX_ROUNDS` | 16 |
| `AEAD_ARIA_MAX_ROUND_KEYS` | 17 |
| `AEAD_ARIA_RK_BYTES` | 17 × 16 = 272 |
| `AEAD_ARIA_KEY_ALIGN` | 16 |
| `AEAD_ARIA_KEY_BYTES` | 560 (full context, aligned) |

---

## `aead_aria_init`

```c
aead_status aead_aria_init(aead_aria_key *key,
                           const uint8_t *key_bytes, size_t key_len);
```

| Item | Description |
| --- | --- |
| Parameters | `key_len` must be 16, 24 or 32 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_KEY_LEN` |
| On failure | the context is fully zeroised |
| Thread safety | yes |

---

## `aead_aria_clear`

```c
void aead_aria_clear(aead_aria_key *key);
```

Wipes the context. Safe on `NULL` and safe twice.

---

## `aead_aria_encrypt_block` / `aead_aria_decrypt_block`

```c
aead_status aead_aria_encrypt_block(const aead_aria_key *key,
                                    const uint8_t *in, uint8_t *out);
aead_status aead_aria_decrypt_block(const aead_aria_key *key,
                                    const uint8_t *in, uint8_t *out);
```

| Item | Description |
| --- | --- |
| Parameters | `in`/`out` — 16 bytes each |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_STATE`, `AEAD_ERR_CTX_CORRUPT` |
| In-place | `in == out` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| On failure | `out` is untouched |
| Thread safety | yes |
| Constant time | **no** — S-box tables indexed by secret data |

### Constant-time warning

ARIA's substitution layer is implemented with S-box tables indexed by secret
data, so the portable path is **not constant time**. There is no ARIA
instruction on x86-64 or AArch64. Do not use ARIA where an attacker can observe
cache timing.

---

## `aead_aria_encrypt_blocks` / `aead_aria_decrypt_blocks`

```c
aead_status aead_aria_encrypt_blocks(const aead_aria_key *key,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_aria_decrypt_blocks(const aead_aria_key *key,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` |
| Errors | block-call errors, plus `AEAD_ERR_LENGTH_LIMIT` if `nblocks * 16` overflows `size_t` |
| `nblocks == 0` | successful no-op that still validates the context |
| In-place | supported; partial overlap rejected before the first write |

Measured 4.4-5.3x slower than OpenSSL; see `docs/performance.md` §9.

---

## `aead_aria_ecb_encrypt` / `aead_aria_ecb_decrypt`

```c
aead_status aead_aria_ecb_encrypt(const aead_aria_key *key,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
aead_status aead_aria_ecb_decrypt(const aead_aria_key *key,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `len` — non-zero multiple of 16 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_INVALID_ARG` (`len == 0`), `AEAD_ERR_INCOMPLETE_BLOCK` (`len % 16 != 0`), `AEAD_ERR_BUFFER_TOO_SMALL` (`out_cap < len`) |

ECB is deterministic and leaks block equality. For KAT compliance and legacy
interop only.
