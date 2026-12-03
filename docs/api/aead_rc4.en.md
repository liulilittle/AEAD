# `aead_rc4.h` — RC4 stream cipher (legacy, insecure)

English | [简体中文](aead_rc4.zh.md)

---

## Functions and constants

RC4 with a copyable streaming state. **RC4 is broken**: its keystream has
statistical biases (most famously the Fluhrer-McGrew biases) and its use in TLS
is forbidden by RFC 7465 (`MUST NOT`). It is provided only to decrypt legacy
data and to run RFC 6229 KATs.

| Macro | Value |
| --- | --- |
| `AEAD_RC4_MAX_KEY_BYTES` | 256 |
| `AEAD_RC4_STATE_BYTES` | 258 |

`aead_rc4_ctx` is a plain struct with no pointers and may be copied and used at
the new address.

---

## `aead_rc4_init` / `aead_rc4_init_drop`

```c
aead_status aead_rc4_init     (aead_rc4_ctx *ctx, const uint8_t *key, size_t key_len);
aead_status aead_rc4_init_drop(aead_rc4_ctx *ctx, const uint8_t *key,
                               size_t key_len, uint32_t drop);
```

| Item | Description |
| --- | --- |
| `key_len` | 1..256 |
| `drop` | number of leading keystream bytes to discard (RC4-drop-n); 768 and 3072 are conventional |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_KEY_LEN` |
| Cost | `O(drop)`; `drop` must fit in 32 bits |

`aead_rc4_init_drop` does **not** make RC4 safe. It removes one known bias, not
the reason RC4 is prohibited.

---

## `aead_rc4_crypt`

```c
aead_status aead_rc4_crypt(aead_rc4_ctx *ctx, const uint8_t *in, size_t len, uint8_t *out);
```

| Item | Description |
| --- | --- |
| Effect | XORs `len` bytes of keystream into `in`, writes `out`; advances the state |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_OVERLAP` |
| In-place | exact `out == in` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| Thread safety | no — the context is mutable |

---

## `aead_rc4_keystream`

```c
aead_status aead_rc4_keystream(aead_rc4_ctx *ctx, uint8_t *out, size_t len);
```

Writes `len` raw keystream bytes to `out` and advances the state. Intended for
KATs and for callers that combine the keystream themselves.

---

## `aead_rc4_clear`

```c
void aead_rc4_clear(aead_rc4_ctx *ctx);
```

Wipes the state. Safe on `NULL` and safe twice.

---

## `aead_rc4` (one-shot)

```c
aead_status aead_rc4(const uint8_t *key, size_t key_len, uint32_t drop,
                     const uint8_t *in, size_t len, uint8_t *out);
```

Convenience wrapper: init with `drop`, XOR, wipe. **Deprecated and insecure**;
it exists so legacy test vectors have a one-line entry point.

Correctness is pinned by the six RFC 6229 keystream vectors.
