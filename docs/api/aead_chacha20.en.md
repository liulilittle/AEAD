# `aead_chacha20.h` — ChaCha20 and XChaCha20 (RFC 8439)

English | [简体中文](aead_chacha20.zh.md)

---

## Functions and constants

One context supports three nonce forms:

| Nonce length | Layout | Counter width |
| --- | --- | --- |
| 8 bytes | original DJB layout: 64-bit counter + 64-bit nonce | 64 bits |
| 12 bytes | IETF layout: 32-bit counter + 96-bit nonce | 32 bits |
| 24 bytes | XChaCha20: HChaCha20 subkey from the first 16 bytes, then the IETF layout with the remaining 8 bytes prefixed by four zero bytes | 32 bits |

**Exhaustion is always reported, never wrapped.**

| Macro | Value |
| --- | --- |
| `AEAD_CHACHA20_KEY_SIZE` | 32 |
| `AEAD_CHACHA20_BLOCK_SIZE` | 64 |
| `AEAD_CHACHA20_NONCE_IETF` | 12 |
| `AEAD_CHACHA20_NONCE_DJB` | 8 |
| `AEAD_CHACHA20_NONCE_X` | 24 |
| `AEAD_CHACHA20_CTX_BYTES` | 192 |
| `AEAD_CHACHA20_CTX_ALIGN` | 64 |

**Context layout (192 bytes, align 64)**: header 16 | `state[16] u32` 64 |
keystream block 64 | HChaCha20 subkey 32 | block position 4 | flags 4 | pad 8.

---

## `aead_chacha20_init`

```c
aead_status aead_chacha20_init(aead_chacha20_ctx *ctx,
                               const uint8_t *key,
                               const uint8_t *nonce, size_t nonce_len,
                               uint64_t counter);
```

| Item | Description |
| --- | --- |
| Parameters | `ctx` — caller storage, >= 192 bytes, 64-aligned, contents ignored; `key` — 32 bytes, required; `nonce` — 8, 12 or 24 bytes; `counter` — initial block counter, must fit the nonce form's counter width |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_NONCE_LEN`, `AEAD_ERR_COUNTER_EXHAUSTED` (counter out of range for the form), `AEAD_ERR_NOT_SUPPORTED`, `AEAD_ERR_BACKEND_UNAVAILABLE` |
| `nonce == NULL` | only when `nonce_len == 0`, which is rejected: every ChaCha20 layout needs a nonce |
| On failure | the context is zeroised |
| Key retention | the context does **not** retain a copy of key/nonce (they are expanded into the state) |
| Thread safety | safe per object; distinct objects across threads are safe |
| Constant time | yes |

---

## `aead_chacha20_keystream`

```c
aead_status aead_chacha20_keystream(aead_chacha20_ctx *ctx,
                                    uint8_t *out, size_t len,
                                    size_t out_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `out` — output buffer; `len` — byte count; `out_cap` — must be >= `len` |
| Returns | `AEAD_OK`. Emits **raw keystream** (not XORed) |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_STATE`, `AEAD_ERR_COUNTER_EXHAUSTED` |
| Thread safety | safe per object |
| Constant time | yes |

**Warning**: raw keystream is key material. Exposing it to an attacker is
equivalent to leaking the key. Only use it when implementing another cipher
construction (for example, your own AEAD).

---

## `aead_chacha20_update`

```c
aead_status aead_chacha20_update(aead_chacha20_ctx *ctx,
                                 const uint8_t *in, size_t len,
                                 uint8_t *out, size_t out_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `in` — input; `len` — any fragment length including 0; `out` — output; `out_cap` — must be >= `len` |
| Returns | `AEAD_OK`. Performs `out = in XOR keystream` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_STATE`, `AEAD_ERR_COUNTER_EXHAUSTED` |
| In-place | `in == out` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| On failure | `out` is untouched |
| Thread safety | safe per object |
| Constant time | yes |

**Performance note (current state)**: this function takes the **pure-software
path at about 5.7 cpb**. The fused `aead_chacha20_poly1305_seal()` is about
0.49 cpb. The gap is about 12x and comes from two different code paths: the
fused path has dedicated AVX2/AVX-512 kernels, while this function currently
calls the portable implementation. **The gap is being fixed.** Until then, if
performance matters and you do not need the standalone keystream, use the fused
AEAD API.

---

## `aead_chacha20_remaining` / `aead_chacha20_consumed`

```c
uint64_t aead_chacha20_remaining(const aead_chacha20_ctx *ctx);
uint64_t aead_chacha20_consumed(const aead_chacha20_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Returns | `remaining`: bytes left before the counter domain is exhausted; `consumed`: bytes already consumed |
| Return type | `uint64_t`, **not `size_t`**, so it cannot saturate on a 32-bit platform |
| Errors | none. 0 for an invalid context |
| Thread safety | yes (read-only) |
| Constant time | yes |

---

## `aead_chacha20_clear`

```c
void aead_chacha20_clear(aead_chacha20_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameter | `ctx` — NULL is safe |
| Returns | nothing |
| Errors | none |
| Idempotence | safe on NULL, safe twice, safe on a zeroed blob |
| Thread safety | safe per object |
| Constant time | yes |

Wipes the key state and any buffered keystream.

---

## `aead_hchacha20`

```c
aead_status aead_hchacha20(const uint8_t *key, const uint8_t *nonce16,
                           uint8_t *subkey);
```

| Item | Description |
| --- | --- |
| Parameters | `key` — 32 bytes; `nonce16` — 16 bytes; `subkey` — 32-byte output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_OVERLAP` (`subkey` overlaps `key` or `nonce16`) |
| Thread safety | yes (stateless) |
| Constant time | yes |

HChaCha20 from RFC 8439 section 2.3: a 32-byte subkey from a 32-byte key and a
16-byte nonce. Standalone so XChaCha20-Poly1305 can be built without a stream
context. `subkey` **must not** overlap `key` or `nonce16`.

---

## See also

- [`aead_aead.h`](aead_aead.en.md) — ChaCha20-Poly1305 / XChaCha20-Poly1305 (fused path)
- [`aead_poly1305.h`](aead_poly1305.en.md) — Poly1305 one-time authenticator
- [performance.md](../performance.md) — the measured gap between the two paths
