# `aead_aead_extra.h` — AEGIS, XAES-256-GCM and Ascon-AEAD128

English | [简体中文](aead_aead_extra.zh.md)

---

## Functions and constants

AEADs that do not fit the `aead_key`/`aead_mode` flow, so they take a raw key on
every call. All are one-shot; there is no streaming interface.

| Algorithm id | Key | Nonce | Tag |
| --- | --- | --- | --- |
| `AEAD_EXTRA_AEGIS128L` | 16 | 16 | 16 or 32 |
| `AEAD_EXTRA_AEGIS256` | 32 | 32 | 16 or 32 |
| `AEAD_EXTRA_AEGIS128X2` / `_X4` | 16 | 16 | 16 or 32 |
| `AEAD_EXTRA_AEGIS256X2` / `_X4` | 32 | 32 | 16 or 32 |
| `AEAD_EXTRA_XAES_256_GCM` | 32 | 24 | 16 |
| `AEAD_EXTRA_ASCON_AEAD128` | 16 | 16 | 16 |

`AEAD_EXTRA_COUNT` is the sentinel and is never a valid algorithm.

---

## Metadata

```c
size_t      aead_extra_key_bytes  (aead_extra_alg a);
size_t      aead_extra_nonce_bytes(aead_extra_alg a);
size_t      aead_extra_tag_bytes  (aead_extra_alg a);
const char *aead_extra_name       (aead_extra_alg a);
```

| Item | Description |
| --- | --- |
| Returns | required length in bytes, or 0 for an unknown id; `name` returns static storage and is never `NULL` for a known id |
| Thread safety | yes (no state) |

---

## `aead_extra_seal`

```c
aead_status aead_extra_seal(aead_extra_alg a,
                            const uint8_t *key, size_t key_len,
                            const uint8_t *nonce, size_t nonce_len,
                            const uint8_t *aad, size_t aad_len,
                            const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap,
                            uint8_t *tag, size_t tag_len);
```

| Item | Description |
| --- | --- |
| `key_len` / `nonce_len` | must equal the metadata values |
| `aad` | may be `NULL` when `aad_len == 0` |
| `in` | may be `NULL` when `in_len == 0` |
| `out` | must have room for `in_len` bytes; `NULL` is rejected |
| `tag_len` | 16 or 32 for AEGIS variants, otherwise exactly the metadata tag size |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_KEY_LEN`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_OVERLAP`, plus backend errors |
| In-place | `out == in` supported |

---

## `aead_extra_open`

```c
aead_status aead_extra_open(aead_extra_alg a,
                            const uint8_t *key, size_t key_len,
                            const uint8_t *nonce, size_t nonce_len,
                            const uint8_t *aad, size_t aad_len,
                            const uint8_t *in, size_t in_len,
                            uint8_t *out, size_t out_cap,
                            const uint8_t *tag, size_t tag_len);
```

| Item | Description |
| --- | --- |
| Verify-only | pass `out == NULL` with `in_len > 0`; the tag is checked and nothing is written |
| Returns | `AEAD_OK` or `AEAD_ERR_AUTH_FAILED` |
| On failure | the whole `out[0 .. out_cap)` range is zeroised, not just `in_len` bytes |
| Other errors | same length rules as `aead_extra_seal` |

Nonces must never repeat under one key for any of these algorithms; the library
is stateless and cannot detect reuse.
