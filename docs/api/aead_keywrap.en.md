# `aead_keywrap.h` — AES Key Wrap and Key Wrap with Padding

English | [简体中文](aead_keywrap.zh.md)

---

## Functions and constants

AES Key Wrap (RFC 3394) and AES Key Wrap with Padding (RFC 5649). The key
encryption key (KEK) may be 16, 24 or 32 bytes; the wrapping uses AES-ECB
internally.

---

## Length helpers

```c
size_t aead_aes_kw_wrapped_len (size_t in_len);
size_t aead_aes_kwp_wrapped_len(size_t in_len);
```

| Function | Returns |
| --- | --- |
| `aead_aes_kw_wrapped_len` | `in_len + 8` when `in_len` is a multiple of 8 and at least 16; otherwise 0 (not wrapable) |
| `aead_aes_kwp_wrapped_len` | `in_len` rounded up to a multiple of 8, plus 8; 0 when `in_len == 0` or exceeds `0xFFFFFFFF` |

---

## `aead_aes_kw_wrap` / `aead_aes_kw_unwrap` (RFC 3394)

```c
aead_status aead_aes_kw_wrap  (const uint8_t *kek, size_t kek_len,
                               const uint8_t *in, size_t in_len,
                               uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_aes_kw_unwrap(const uint8_t *kek, size_t kek_len,
                               const uint8_t *in, size_t in_len,
                               uint8_t *out, size_t out_cap, size_t *out_len);
```

| Item | Description |
| --- | --- |
| Parameters | `kek_len` must be 16/24/32; `in_len` must be a multiple of 8 and at least 16 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_KEY_LEN`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_AUTH_FAILED` (unwrap only), plus backend errors from `aead_key_init` |
| Integrity | unwrap verifies the 8-byte IV (`A6A6A6A6A6A6A6A6`) in constant time |

Verified against RFC 3394 §4.1, and unwrap rejects a single-bit flip anywhere in
the wrapped blob.

---

## `aead_aes_kwp_wrap` / `aead_aes_kwp_unwrap` (RFC 5649)

```c
aead_status aead_aes_kwp_wrap  (const uint8_t *kek, size_t kek_len,
                                const uint8_t *in, size_t in_len,
                                uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_aes_kwp_unwrap(const uint8_t *kek, size_t kek_len,
                                const uint8_t *in, size_t in_len,
                                uint8_t *out, size_t out_cap, size_t *out_len);
```

| Item | Description |
| --- | --- |
| Parameters | any `in_len` in 1..`0xFFFFFFFF`; no multiple-of-8 requirement |
| Returns | `AEAD_OK` |
| Errors | as above, plus `AEAD_ERR_LENGTH_LIMIT` for oversized input |
| Integrity | unwrap verifies the AIV and the length field; a mismatch is `AEAD_ERR_AUTH_FAILED` |

For inputs that are a multiple of 8 and at least 16 bytes, KWP's ciphertext with
the alternative initial value is identical to KW's; the tests pin that the two
entry points agree in that overlap.
