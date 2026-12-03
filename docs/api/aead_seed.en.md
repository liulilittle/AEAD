# `aead_seed.h` — SEED block cipher (RFC 4269)

English | [简体中文](aead_seed.zh.md)

---

## Functions and constants

SEED is a Korean 128-bit block cipher with a 128-bit key and 16 rounds,
standardised in RFC 4269. It appears in TLS suites `0x0096`/`0x0097` (SEED-CBC)
and `0xC09C`-`0xC09F`. The schedule lives in `aead_seed_key`, independent of
`aead_key`.

SEED's key schedule derives 32 round keys from the 128-bit key using the
G-function; the mixed constants are byte values `m0=0xFC, m1=0xF3, m2=0xCF,
m3=0x3F` (RFC 4269 §3.1), **not** 32-bit words. Getting this wrong produces a
schedule that still looks plausible and fails only against a KAT.

| Macro | Value |
| --- | --- |
| `AEAD_SEED_BLOCK_SIZE` | 16 |
| `AEAD_SEED_KEY_SIZE` | 16 |
| `AEAD_SEED_ROUNDS` | 16 |
| `AEAD_SEED_ROUND_KEYS` | 32 |
| `AEAD_SEED_RK_BYTES` | 128 |

---

## `aead_seed_init`

```c
aead_status aead_seed_init(aead_seed_key *ctx, const uint8_t *key, size_t key_len);
```

| Item | Description |
| --- | --- |
| Parameters | `key_len` must be 16 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_KEY_LEN` |
| On failure | **the entire context is zeroised** (this is a documented guarantee) |
| Thread safety | yes |

Because a failed init zeroises the context, a caller that retries with the same
context must call `aead_seed_init` again; it cannot reuse a previously valid
schedule that was in that context. A block call after a failed init reports
`AEAD_ERR_CTX_CORRUPT`.

---

## `aead_seed_clear`

```c
void aead_seed_clear(aead_seed_key *ctx);
```

Wipes the context. Safe on `NULL` and safe twice.

---

## `aead_seed_encrypt_block` / `aead_seed_decrypt_block`

```c
aead_status aead_seed_encrypt_block(const aead_seed_key *ctx,
                                    const uint8_t *in, uint8_t *out);
aead_status aead_seed_decrypt_block(const aead_seed_key *ctx,
                                    const uint8_t *in, uint8_t *out);
```

| Item | Description |
| --- | --- |
| Parameters | `in`/`out` — 16 bytes each |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_STATE` |
| In-place | `in == out` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| On failure | `out` is untouched |
| Thread safety | yes |
| Constant time | **no** — S-box tables indexed by secret data |

---

## `aead_seed_encrypt_blocks` / `aead_seed_decrypt_blocks`

```c
aead_status aead_seed_encrypt_blocks(const aead_seed_key *ctx,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_seed_decrypt_blocks(const aead_seed_key *ctx,
                                     const uint8_t *in, uint8_t *out, size_t nblocks);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` |
| Errors | block-call errors, plus `AEAD_ERR_LENGTH_LIMIT` if `nblocks * 16` overflows `size_t` |
| `nblocks == 0` | successful no-op that still validates the context |
| In-place | supported; partial overlap rejected before the first write |

Measured 2.0-2.3x slower than OpenSSL; see `docs/performance.md` §9.

---

## `aead_seed_ecb_encrypt` / `aead_seed_ecb_decrypt`

```c
aead_status aead_seed_ecb_encrypt(const aead_seed_key *ctx,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
aead_status aead_seed_ecb_decrypt(const aead_seed_key *ctx,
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
