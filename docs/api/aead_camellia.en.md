# `aead_camellia.h` — Camellia block cipher (RFC 3713)

English | [简体中文](aead_camellia.zh.md)

---

## Functions and constants

Camellia with 128/192/256-bit keys, 16-byte blocks. Designed by NTT and Mitsubishi
and standardised in RFC 3713; it appears in TLS suites `0x0041/0x0042/0x0084/
0x0085` (CBC) and `0xC072`-`0xC077` (GCM). The schedule lives in
`aead_camellia_key`, independent of `aead_key`.

| Macro | Value |
| --- | --- |
| `AEAD_CAMELLIA_BLOCK_SIZE` | 16 |
| `AEAD_CAMELLIA_KEY_SIZE_128` | 16 |
| `AEAD_CAMELLIA_KEY_SIZE_192` | 24 |
| `AEAD_CAMELLIA_KEY_SIZE_256` | 32 |
| `AEAD_CAMELLIA_ROUNDS_128` | 18 |
| `AEAD_CAMELLIA_ROUNDS_256` | 24 |
| `AEAD_CAMELLIA_RK_BYTES` | 272 |

---

## `aead_camellia_init`

```c
aead_status aead_camellia_init(aead_camellia_key *ctx,
                               const uint8_t *key, size_t key_len);
```

| Item | Description |
| --- | --- |
| Parameters | `key_len` must be 16, 24 or 32 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_KEY_LEN` |
| On failure | `ctx` is fully zeroised |
| Thread safety | yes |

---

## `aead_camellia_clear`

```c
void aead_camellia_clear(aead_camellia_key *ctx);
```

Wipes the context. Safe on `NULL` and safe to call twice.

---

## `aead_camellia_encrypt_block` / `aead_camellia_decrypt_block`

```c
aead_status aead_camellia_encrypt_block(const aead_camellia_key *ctx,
                                        const uint8_t *in, uint8_t *out);
aead_status aead_camellia_decrypt_block(const aead_camellia_key *ctx,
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
| Constant time | **no** — table-driven S-boxes (see below) |

### Constant-time warning

The portable implementation uses table lookups indexed by secret data, so it is
**not constant time** against a cache-timing attacker. There is no Camellia
instruction on x86-64 or AArch64. Use Camellia only where cache-timing is not in
the threat model.

---

## `aead_camellia_encrypt_blocks` / `aead_camellia_decrypt_blocks`

```c
aead_status aead_camellia_encrypt_blocks(const aead_camellia_key *ctx,
                                         const uint8_t *in, uint8_t *out, size_t nblocks);
aead_status aead_camellia_decrypt_blocks(const aead_camellia_key *ctx,
                                         const uint8_t *in, uint8_t *out, size_t nblocks);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` |
| Errors | block-call errors, plus `AEAD_ERR_LENGTH_LIMIT` if `nblocks * 16` overflows `size_t` |
| `nblocks == 0` | successful no-op that still validates the context |
| In-place | supported; partial overlap rejected before the first write |

Measured 3.8-3.9x slower than OpenSSL's Camellia; see `docs/performance.md` §9.

---

## `aead_camellia_ecb_encrypt` / `aead_camellia_ecb_decrypt`

```c
aead_status aead_camellia_ecb_encrypt(const aead_camellia_key *ctx,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap);
aead_status aead_camellia_ecb_decrypt(const aead_camellia_key *ctx,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `len` — non-zero multiple of 16 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_INVALID_ARG` (`len == 0`), `AEAD_ERR_INCOMPLETE_BLOCK` (`len % 16 != 0`), `AEAD_ERR_BUFFER_TOO_SMALL` (`out_cap < len`) |

ECB is deterministic and leaks block equality. For KAT compliance and legacy
interop only, never for new confidential data.
