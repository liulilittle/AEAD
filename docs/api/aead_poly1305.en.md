# `aead_poly1305.h` — Poly1305 one-time authenticator

English | [简体中文](aead_poly1305.zh.md)

---

## Functions and constants

Poly1305 is a **one-time** MAC: a key must never authenticate two messages. The
API makes that structural: the key is required at init, `final` finalises the
context, and any later `update` returns `AEAD_ERR_STATE`. There is no way to
authenticate a second message without an explicit re-init.

| Macro | Value |
| --- | --- |
| `AEAD_POLY1305_KEY_SIZE` | 32 |
| `AEAD_POLY1305_TAG_SIZE` | 16 |
| `AEAD_POLY1305_CTX_BYTES` | 192 |
| `AEAD_POLY1305_CTX_ALIGN` | 64 |

**Context layout (192 bytes, align 64)**: header 16 | `r` (radix 2^26, 5 limbs)
20 padded to 24 | `h` (radix 2^26, 5 limbs) 20 padded to 24 | `pad s`
(4 x u32) 16 | AVX2 `r` (44/44/42) 24 | AVX2 `h` (44/44/42) 24 | partial block
buffer 16 | buffered length 4 | finalised flag 4 | pad 44.

**Both the portable radix-2^26 and the AVX2 44/44/42 representations are
resident**, so a context can be handed to either backend without a conversion
step. That costs 48 bytes and removes a whole class of "converted on one path,
forgot on the other" bugs.

---

## `aead_poly1305_init`

```c
aead_status aead_poly1305_init(aead_poly1305_ctx *ctx,
                               const uint8_t key[AEAD_POLY1305_KEY_SIZE]);
```

| Item | Description |
| --- | --- |
| Parameters | `ctx` — caller storage; `key` — 32-byte one-time key (`r` clamped, `s` retained) |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_CTX_CORRUPT` (if `ctx` was previously used as another kind) |
| Thread safety | safe per object |
| Constant time | yes |

---

## `aead_poly1305_update`

```c
aead_status aead_poly1305_update(aead_poly1305_ctx *ctx,
                                 const uint8_t *data, size_t len);
```

| Item | Description |
| --- | --- |
| Parameters | `data` — input; `len` — any byte count including 0 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE` (after `final`), `AEAD_ERR_CTX_CORRUPT` |
| Call count | any number of calls before `final()` |
| Thread safety | safe per object |
| Constant time | yes |

---

## `aead_poly1305_final`

```c
aead_status aead_poly1305_final(aead_poly1305_ctx *ctx,
                                uint8_t tag[AEAD_POLY1305_TAG_SIZE]);
```

| Item | Description |
| --- | --- |
| Parameters | `ctx` — context; `tag` — 16-byte output |
| Returns | `AEAD_OK`. Writes the 16-byte tag and finalises |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE` (already finalised), `AEAD_ERR_CTX_CORRUPT` |
| **Not wiped** | **The context is NOT wiped after `final`**, so the caller can compare the tag and then call `clear()`. This is deliberate: wiping inside `final` would break the common "final then compare" pattern |
| Thread safety | safe per object |
| Constant time | yes |

---

## `aead_poly1305` (one-shot)

```c
aead_status aead_poly1305(const uint8_t key[AEAD_POLY1305_KEY_SIZE],
                          const uint8_t *data, size_t len,
                          uint8_t tag[AEAD_POLY1305_TAG_SIZE]);
```

| Item | Description |
| --- | --- |
| Parameters | `key` — 32-byte one-time key; `data` — input, may be NULL when `len == 0`; `tag` — 16-byte output |
| Returns | `AEAD_OK`. `tag = Poly1305(key, data, len)` |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | yes (stateless) |
| Constant time | yes |

---

## `aead_poly1305_verify`

```c
aead_status aead_poly1305_verify(const uint8_t key[AEAD_POLY1305_KEY_SIZE],
                                 const uint8_t *data, size_t len,
                                 const uint8_t tag[AEAD_POLY1305_TAG_SIZE]);
```

| Item | Description |
| --- | --- |
| Parameters | as above; `tag` is the tag to verify |
| Returns | `AEAD_OK` when the tag matches |
| Errors | `AEAD_ERR_AUTH_FAILED` (mismatch), `AEAD_ERR_NULL_PTR` |
| Thread safety | yes |
| Constant time | **yes**. The comparison is constant time (`aead_ct_memcmp`) |

---

## `aead_poly1305_clear`

```c
void aead_poly1305_clear(aead_poly1305_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameter | `ctx` — NULL is safe |
| Returns | nothing |
| Errors | none |
| Idempotence | safe on NULL, safe twice |
| Thread safety | safe per object |
| Constant time | yes |

---

## The one-time key rule

Poly1305's security depends entirely on "one key authenticates one message".
Authenticating two messages under the same key leaks enough information to forge
tags for arbitrary messages.

This API enforces the rule structurally (`update` after `final` returns
`AEAD_ERR_STATE`), but it does **not** stop you from re-initialising a context
with the same key bytes. That remains a caller error the library cannot detect.

In ChaCha20-Poly1305 the Poly1305 key is derived from the first 32 bytes of the
ChaCha20 keystream, and each message has a different nonce, so the key is
naturally unique. When using this API directly, the key must come from a CSPRNG
or a KDF and must be regenerated for every message.

---

## See also

- [`aead_chacha20.h`](aead_chacha20.en.md) — ChaCha20 keystream (the source of the Poly1305 key)
- [`aead_aead.h`](aead_aead.en.md) — fused ChaCha20-Poly1305
- [guide/security.en.md](../guide/security.en.md) — the one-time key rule
