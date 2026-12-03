# `aead_modes.h` — block modes, XTS, CMAC, GHASH, POLYVAL

English | [简体中文](aead_modes.zh.md)

---

## Functions and constants

Covers, for AES-128/192/256 and SM4: ECB, CBC, CFB128, OFB, CTR, XTS, plus
CMAC, GHASH and POLYVAL.

### Merged decisions

- **One streaming context serves ECB/CBC/CFB128/OFB/CTR for any 128-bit
  cipher**: the mode and direction are latched at init, so generic code selects
  a mode as data.
- **Direction-carrying names are also provided**: a transposed `aead_dir` enum
  compiles silently, a name cannot be transposed. The enum form is kept for the
  runtime-dispatched path.
- **`out_cap` on every output-writing function**, which turns a caller
  buffer-size mismatch into `AEAD_ERR_BUFFER_TOO_SMALL` instead of an overflow.
- **No implicit padding**: ECB/CBC without `AEAD_FLAG_NO_PADDING` use PKCS#7, and
  the padding oracle is avoided by returning `AEAD_ERR_AUTH_FAILED` with a
  constant-time check. With the flag, a residual block is
  `AEAD_ERR_INCOMPLETE_BLOCK`.
- **XTS takes a 128-bit data-unit index only.** The opaque 16-byte tweak path is
  gone: a caller-supplied tweak invites reuse across data units, which leaks
  plaintext equality between sectors.

---

## Streaming context `aead_stream_ctx`

```c
#define AEAD_STREAM_CTX_BYTES       448u
#define AEAD_STREAM_CTX_ALIGN       64u

typedef struct aead_stream_ctx {
    AEAD_ALIGN(AEAD_STREAM_CTX_ALIGN) uint8_t opaque[AEAD_STREAM_CTX_BYTES];
} aead_stream_ctx;
```

**Context layout (448 bytes, align 64)**: header 16 | embedded `aead_key` 384 |
IV / feedback register 16 | partial-block buffer 16 | byte counter 8 |
position/flags 8 | pad 0.

**The key is copied into the context at init**, so the caller may clear the
source `aead_key` immediately. Copying rather than referencing is what lets the
library wipe a key while a stream is in flight, and what keeps a context
pointer-free (invariant I2).

### `aead_stream_init`

```c
aead_status aead_stream_init(aead_stream_ctx *ctx,
                             const aead_key *key,
                             aead_mode mode,
                             aead_dir dir,
                             const uint8_t *iv, size_t iv_len,
                             uint32_t flags);
```

| Item | Description |
| --- | --- |
| Parameters | `ctx` — caller storage, >= 448 bytes, 64-aligned, contents ignored on entry; `key` — initialised `aead_key`, its schedule is copied; `mode` — `AEAD_MODE_ECB`, `_CBC`, `_CFB128`, `_OFB` or `_CTR` (anything else is `AEAD_ERR_NOT_SUPPORTED`; use `aead_aead.h` for AEAD modes); `dir` — `AEAD_ENCRYPT` or `AEAD_DECRYPT` (CFB/OFB/CTR are byte-identical in both directions; the parameter exists for uniformity and is validated); `iv` — NULL only when `iv_len == 0`. Required: 0 for ECB, 16 for CBC/CFB128/OFB/CTR. For ECB, a non-NULL iv or non-zero `iv_len` is `AEAD_ERR_INVALID_ARG` (a silent ignore would hide a caller bug); `flags` — `AEAD_FLAG_NO_PADDING` / `AEAD_FLAG_CTR_LOW32`; unknown bits are `AEAD_ERR_INVALID_ARG`. Latched, never changeable afterwards |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_NOT_SUPPORTED`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_NONCE_LEN`, `AEAD_ERR_KEY_LEN`, `AEAD_ERR_STATE`, `AEAD_ERR_BACKEND_UNAVAILABLE` |
| On failure | the context is zeroised |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_stream_init_encrypt` / `aead_stream_init_decrypt`

```c
aead_status aead_stream_init_encrypt(aead_stream_ctx *ctx,
                                     const aead_key *key,
                                     aead_mode mode,
                                     const uint8_t *iv, size_t iv_len,
                                     uint32_t flags);
aead_status aead_stream_init_decrypt(aead_stream_ctx *ctx,
                                     const aead_key *key,
                                     aead_mode mode,
                                     const uint8_t *iv, size_t iv_len,
                                     uint32_t flags);
```

**Recommended** direction-in-the-name forms. Parameters, return value, error
codes, thread safety and constant-time properties are those of
`aead_stream_init` (the direction is fixed by the name).

### `aead_stream_update`

```c
aead_status aead_stream_update(aead_stream_ctx *ctx,
                               const uint8_t *in, size_t len,
                               uint8_t *out, size_t out_cap,
                               size_t *out_len);
```

| Item | Description |
| --- | --- |
| Parameters | `len` — any fragment length including 0 and non-multiples of 16; `out_cap` — must be >= `len`; `out_len` — output, **must not be NULL** |
| Returns | `AEAD_OK`. `*out_len` is always <= `len`; it is `len` except for padded ECB/CBC (holds back up to 15 bytes) and XTS (holds back up to 32) |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_STATE`, `AEAD_ERR_COUNTER_EXHAUSTED`, `AEAD_ERR_LENGTH_LIMIT` |
| `out_cap < len` | `AEAD_ERR_BUFFER_TOO_SMALL`, nothing written |
| NULL rules | `in` and `out` may be NULL only when `len == 0` |
| In-place | `in == out` supported; partial overlap is `AEAD_ERR_OVERLAP` |
| `update(0)` | pure no-op: validates, sets `*out_len = 0`, does **not** advance the phase (invariant I7) |
| Error effects | after `NULL_PTR`, `BUFFER_TOO_SMALL`, `OVERLAP` the context stays usable and the call may be retried. After `STATE`, `COUNTER_EXHAUSTED`, `LENGTH_LIMIT` it enters the failed state and every later call returns `AEAD_ERR_STATE` until cleared |
| Counter exhaustion | detected before the first byte is written, so `out` is untouched on every error |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_stream_final`

```c
aead_status aead_stream_final(aead_stream_ctx *ctx,
                              uint8_t *out, size_t out_cap,
                              size_t *out_len);
```

| Item | Description |
| --- | --- |
| Parameters | `out` — receives 0..16 trailing bytes; `out_len` — output |
| Returns | `AEAD_OK` |
| PKCS#7 encrypt | writes 1..16 padding bytes; never fails for a valid context |
| PKCS#7 decrypt | validates the pad in **constant time**; a bad pad returns `AEAD_ERR_AUTH_FAILED` and zeroises both `out` and the context |
| With `AEAD_FLAG_NO_PADDING`, or CFB/OFB/CTR | a non-zero residual returns `AEAD_ERR_INCOMPLETE_BLOCK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_STATE`, `AEAD_ERR_INCOMPLETE_BLOCK`, `AEAD_ERR_AUTH_FAILED` |
| Thread safety | safe per object |
| Constant time | yes (padding validation is constant time) |

**Padding oracle avoidance**: a bad pad returns the same error code as a MAC
failure (`AEAD_ERR_AUTH_FAILED`), so a caller cannot accidentally build a
padding oracle by distinguishing the two.

### `aead_stream_clear`

```c
void aead_stream_clear(aead_stream_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameter | `ctx` — NULL is safe |
| Returns | nothing. Wipes the context including the embedded schedule |
| Errors | none |
| Idempotence | safe on NULL, safe twice, safe on a zeroed blob |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_stream_mode`

```c
aead_mode aead_stream_mode(const aead_stream_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Returns | mode latched at init; `AEAD_MODE_NONE` for an uninitialised context |
| Errors | none |
| Thread safety | yes (read-only) |
| Constant time | yes |

### `aead_ctr_remaining`

```c
#define AEAD_CTR_REMAINING_UNLIMITED (~(uint64_t)0)
uint64_t aead_ctr_remaining(const aead_stream_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Returns | CTR: the exact remaining byte count before the counter wraps. Non-CTR: `AEAD_CTR_REMAINING_UNLIMITED`. Invalid context: 0, distinguishable because `aead_stream_mode()` returns `AEAD_MODE_NONE` |
| Errors | none |
| Thread safety | yes (read-only) |
| Constant time | yes |

---

## One-shot mode wrappers (identical signature family)

```c
typedef aead_status (*aead_mode_fn)(const aead_key *key,
                                    const uint8_t *iv, size_t iv_len,
                                    const uint8_t *in, size_t len,
                                    uint8_t *out, size_t out_cap,
                                    size_t *out_len);
```

Every one-shot mode function has
`(const aead_key *key, const uint8_t *iv, size_t iv_len, const uint8_t *in,
size_t len, uint8_t *out, size_t out_cap, size_t *out_len)`, so `aead_mode_fn`
can hold any of them.

`out_cap` must be >= `len + (padded ? 16 : 0)`. `out_len` receives the exact
number of bytes written. `*out_len` is only meaningful on `AEAD_OK`.

| Function | Description |
| --- | --- |
| `aead_ecb_encrypt` / `aead_ecb_decrypt` | ECB with PKCS#7 (unless `NO_PADDING`) |
| `aead_cbc_encrypt` / `aead_cbc_decrypt` | CBC with PKCS#7 (unless `NO_PADDING`) |
| `aead_cfb128_encrypt` / `aead_cfb128_decrypt` | CFB128 |
| `aead_ofb_crypt` | OFB (both directions) |
| `aead_ctr_crypt` | CTR (both directions) |

All share the error codes of `aead_stream_update` / `aead_stream_final`, plus
`AEAD_ERR_STATE` (mode mismatch) and `AEAD_ERR_INCOMPLETE_BLOCK` (residual block
without padding). Thread-safe (the key context is read-only) and constant time.

### `aead_mode_oneshot`

```c
aead_status aead_mode_oneshot(aead_mode mode, aead_dir dir,
                              const aead_key *key,
                              const uint8_t *iv, size_t iv_len,
                              const uint8_t *in, size_t len,
                              uint8_t *out, size_t out_cap,
                              size_t *out_len,
                              uint32_t flags);
```

| Item | Description |
| --- | --- |
| Parameters | `mode` — ECB/CBC/CFB128/OFB/CTR; `dir` — direction; `flags` — as `aead_stream_init` |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NOT_SUPPORTED` (`AEAD_MODE_XTS`, use the XTS API; AEAD modes, use `aead_aead.h`), plus the above |
| Thread safety | yes |
| Constant time | yes |

---

## XTS (IEEE 1619-2007, with ciphertext stealing)

> **XTS PROVIDES NO AUTHENTICATION.**
> A modified ciphertext decrypts to modified plaintext with **NO error**. Do not
> use XTS where integrity matters; use an AEAD.

```c
#define AEAD_XTS_CTX_BYTES          896u
#define AEAD_XTS_CTX_ALIGN          64u
#define AEAD_XTS_MIN_BYTES          16u
#define AEAD_XTS_MAX_BYTES          (16u * 1024u * 1024u)   /* 16 MiB */
```

**Context layout (896 bytes, align 64)**: header 16 | key1 schedule 384 | key2
schedule 384 | tweak (T) 16 | hold-back buffer (2 blocks) 32 | unit length 8 |
bytes processed 8 | position/flags 8 | pad 48.

### `aead_xts_init`

```c
aead_status aead_xts_init(aead_xts_ctx *ctx,
                          const aead_key *key1,
                          const aead_key *key2,
                          aead_dir dir,
                          uint64_t unit_idx, uint64_t unit_idx_high,
                          size_t unit_len,
                          uint32_t flags);
```

| Item | Description |
| --- | --- |
| Parameters | `key1`, `key2` — two independent initialised `aead_key` contexts for the same 128-bit cipher. Identical schedules are rejected with `AEAD_ERR_INVALID_ARG` (compared in constant time); using one key for both collapses XTS (IEEE 1619 5.3.5); `dir` — direction; `unit_idx` — **low 64 bits** of the 128-bit data unit number. **This IS the tweak**: it is encoded little-endian into the 16-byte tweak value. There is no opaque-tweak parameter, by design; `unit_idx_high` — **high 64 bits** of the data unit number, almost always 0; `unit_len` — total length of this data unit. Must be >= 16 and <= `AEAD_XTS_MAX_BYTES`. **Required up front** because ciphertext stealing changes the last two blocks; `flags` — must be `AEAD_FLAG_NONE` |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_DATA_UNIT_LEN`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_STATE`, `AEAD_ERR_NOT_SUPPORTED`, `AEAD_ERR_BACKEND_UNAVAILABLE` |
| On failure | the context is zeroised |
| Thread safety | safe per object |
| Constant time | the key-equality comparison is constant time |

### `aead_xts_init_encrypt` / `aead_xts_init_decrypt`

**Recommended** direction-in-the-name forms. Parameters, return value and error
codes as above (direction fixed by the name).

### `aead_xts_update`

```c
aead_status aead_xts_update(aead_xts_ctx *ctx,
                            const uint8_t *in, size_t len,
                            uint8_t *out, size_t out_cap,
                            size_t *out_len);
```

| Item | Description |
| --- | --- |
| Parameters | `len` — bytes of this data unit; `out_cap` — must be >= `len` |
| Returns | `AEAD_OK`. Output is delayed by at most 32 bytes so the final two blocks can be handled with ciphertext stealing |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_STATE`, `AEAD_ERR_DATA_UNIT_LEN` (feeding more than `unit_len`) |
| `*out_len` | <= `len` |
| In-place | `in == out` supported |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_xts_final`

```c
aead_status aead_xts_final(aead_xts_ctx *ctx,
                           uint8_t *out, size_t out_cap,
                           size_t *out_len);
```

| Item | Description |
| --- | --- |
| Parameters | `out` — receives the final 1..32 bytes |
| Returns | `AEAD_OK`. Applies ciphertext stealing when `unit_len` is not a multiple of 16 |
| Guarantee | **the sum of every `out_len` across `update()` and `final()` equals `unit_len`** |
| Errors | `AEAD_ERR_STATE` (fewer than `unit_len` bytes were fed, or `final()` was already called), `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_xts_encrypt_unit` / `aead_xts_decrypt_unit`

```c
aead_status aead_xts_encrypt_unit(const aead_key *key1,
                                  const aead_key *key2,
                                  uint64_t unit_idx,
                                  uint64_t unit_idx_high,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
aead_status aead_xts_decrypt_unit(const aead_key *key1,
                                  const aead_key *key2,
                                  uint64_t unit_idx,
                                  uint64_t unit_idx_high,
                                  const uint8_t *in, size_t len,
                                  uint8_t *out, size_t out_cap);
```

| Item | Description |
| --- | --- |
| Parameters | `len` — must satisfy the `unit_len` rules (>= 16, <= 16 MiB); `out_cap` — must be >= `len` |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_DATA_UNIT_LEN`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_OVERLAP`, `AEAD_ERR_INVALID_ARG` (identical keys) |
| In-place | `in == out` supported |
| Thread safety | yes |
| Constant time | yes |

### `aead_xts_clear`

```c
void aead_xts_clear(aead_xts_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameter | `ctx` — NULL is safe |
| Returns | nothing. Wipes both schedules and all intermediate state |
| Errors | none |
| Idempotence | safe on NULL, safe twice |
| Thread safety | safe per object |
| Constant time | yes |

---

## CMAC (NIST SP 800-38B)

```c
#define AEAD_CMAC_CTX_BYTES         448u
#define AEAD_CMAC_CTX_ALIGN         64u
```

**Context layout (448 bytes, align 64)**: header 16 | `aead_key` 384 | CBC
state 16 | buffer 16 | count 8 | flags 4 | pad 4.

K1 and K2 are computed eagerly at init (they live in the `aead_key` context), so
`final` performs no AES call beyond the last CBC step.

### `aead_cmac_init`

```c
aead_status aead_cmac_init(aead_cmac_ctx *ctx, const aead_key *key);
```

| Item | Description |
| --- | --- |
| Parameters | `key` — must be an AES or SM4 context |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE` (not AES/SM4), `AEAD_ERR_CTX_CORRUPT` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_cmac_update`

```c
aead_status aead_cmac_update(aead_cmac_ctx *ctx,
                             const uint8_t *data, size_t len);
```

| Item | Description |
| --- | --- |
| Parameters | `data` — any length including 0 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE`, `AEAD_ERR_CTX_CORRUPT` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_cmac_final`

```c
aead_status aead_cmac_final(aead_cmac_ctx *ctx,
                            uint8_t *tag, size_t tag_len);
```

| Item | Description |
| --- | --- |
| Parameters | `tag_len` — 1..16; truncation takes the leftmost bytes (SP 800-38B 6.3) |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_TAG_LEN`, `AEAD_ERR_STATE` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_cmac` (one-shot)

```c
aead_status aead_cmac(const aead_key *key,
                      const uint8_t *data, size_t len,
                      uint8_t *tag, size_t tag_len);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_TAG_LEN`, `AEAD_ERR_STATE` |
| Thread safety | yes |
| Constant time | yes |

### `aead_cmac_clear`

```c
void aead_cmac_clear(aead_cmac_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameter | NULL is safe |
| Returns | nothing |
| Errors | none |
| Idempotence | safe on NULL, safe twice |
| Constant time | yes |

---

## GHASH (SP 800-38D) and POLYVAL (RFC 8452)

```c
#define AEAD_GHASH_CTX_BYTES        320u
#define AEAD_GHASH_CTX_ALIGN        64u
#define AEAD_POLYVAL_CTX_BYTES      320u
#define AEAD_POLYVAL_CTX_ALIGN      64u
```

**Both contexts are 320 bytes, align 64**: header 16 | H 16 | 4-bit table 256 |
state 16 | length 8 | pad 8.

**The 256-byte table is 16 entries of 16 bytes**: the standard 4-bit window table
used by the table-driven soft backend and by PCLMULQDQ for short inputs. It is
filled once at init and never mutated, which is what lets GHASH be reentrant per
context.

### `aead_ghash_init`

```c
aead_status aead_ghash_init(aead_ghash_ctx *ctx, const uint8_t h[16]);
```

| Item | Description |
| --- | --- |
| Parameters | `h` — the 16-byte hash subkey |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_ghash_update`

```c
aead_status aead_ghash_update(aead_ghash_ctx *ctx,
                              const uint8_t *data, size_t len);
```

| Item | Description |
| --- | --- |
| Parameters | `data` — any length |
| Returns | `AEAD_OK`. GCM semantics: a trailing partial block is zero-padded internally and counted in the length accumulator |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE`, `AEAD_ERR_CTX_CORRUPT` |
| Thread safety | safe per object |
| Constant time | yes |

**This is the entry point GCM itself uses.** A caller that wants "GHASH of
exactly these blocks, error otherwise" must use `aead_ghash_update_strict()`,
because silent zero-padding on a primitive is how "GHASH of the wrong thing"
bugs survive.

### `aead_ghash_update_strict`

```c
aead_status aead_ghash_update_strict(aead_ghash_ctx *ctx,
                                     const uint8_t *data, size_t len);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_LENGTH_LIMIT` (`len` is not a multiple of 16, instead of zero-padding), `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_ghash_final`

```c
aead_status aead_ghash_final(aead_ghash_ctx *ctx, uint8_t out[16]);
```

| Item | Description |
| --- | --- |
| Parameters | `out` — 16-byte current GHASH value |
| Returns | `AEAD_OK`. The context stays finalised; further `update()` calls return `AEAD_ERR_STATE` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_ghash_clear`

```c
void aead_ghash_clear(aead_ghash_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameter | NULL is safe |
| Returns | nothing |
| Errors | none |
| Idempotence | safe on NULL, safe twice |
| Constant time | yes |

### `aead_ghash` (one-shot)

```c
aead_status aead_ghash(const uint8_t h[16],
                       const uint8_t *aad, size_t aad_len,
                       const uint8_t *ct, size_t ct_len,
                       uint8_t out[16]);
```

| Item | Description |
| --- | --- |
| Parameters | `aad` / `ct` — may be NULL when the length is 0 |
| Returns | `AEAD_OK`. Full GCM-style GHASH over AAD and ciphertext with the 64-bit big-endian length block |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | yes (stateless) |
| Constant time | yes |

**Performance note (current state)**: this function takes the `aead_ghash_soft()`
path in `src/modes/aead_mac_api.c`, measured at about 326 cpb. The backend
dispatch table has a GHASH entry (AVX-512/GFNI about 0.24 cpb), but this one-shot
entry point does not use it. **This is a gap in the current implementation.**

### `aead_ghash_mul`

```c
aead_status aead_ghash_mul(const uint8_t h[16], const uint8_t x[16],
                           uint8_t out[16]);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK`. Single GF(2^128) multiplication in GCM bit order: `out = X * H` |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | yes |
| Constant time | yes |

### `aead_ghash_mulx` / `aead_polyval_mulx`

```c
void aead_ghash_mulx(uint8_t block[16]);
void aead_polyval_mulx(uint8_t block[16]);
```

| Item | Description |
| --- | --- |
| Parameters | `block` — 16 bytes, operated on in place |
| Returns | nothing |
| Errors | none |
| Why public | RFC 8452 defines them normatively and test vectors exercise them directly |
| Thread safety | caller's responsibility |
| Constant time | yes |

### `aead_polyval_init` / `aead_polyval_update` / `aead_polyval_final`

```c
aead_status aead_polyval_init(aead_polyval_ctx *ctx, const uint8_t h[16]);
aead_status aead_polyval_update(aead_polyval_ctx *ctx,
                                const uint8_t *data, size_t len);
aead_status aead_polyval_final(aead_polyval_ctx *ctx, uint8_t out[16]);
void aead_polyval_clear(aead_polyval_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameters | `h` — 16-byte hash key; `data` — any length |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_STATE`, `AEAD_ERR_CTX_CORRUPT` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_polyval` (one-shot)

```c
aead_status aead_polyval(const uint8_t h[16],
                         const uint8_t *data, size_t len,
                         uint8_t out[16]);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK`. Zero-pads the final partial block (RFC 8452) |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | yes |
| Constant time | yes |

### `aead_polyval_mul`

```c
aead_status aead_polyval_mul(const uint8_t h[16], const uint8_t x[16],
                             uint8_t out[16]);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK`. Single GF(2^128) multiplication in POLYVAL order: `out = X * H` |
| Identity | `POLYVAL(H, X_1, ..., X_n) = ByteReverse(GHASH(mulX_GHASH(ByteReverse(H)), ByteReverse(X_1), ..., ByteReverse(X_n)))` |
| Common defect | **An implementation that reuses the GHASH routine for POLYVAL without the byte-reversal and mulX adjustment produces a tag that fails only against RFC 8452 vectors** |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | yes |
| Constant time | yes |

---

## PKCS#7 padding (explicit, never implicit inside a mode)

### `aead_pkcs7_pad_len`

```c
size_t aead_pkcs7_pad_len(size_t len);
```

| Item | Description |
| --- | --- |
| Returns | always 1..16: a full block is added when `len` is already a multiple of 16 |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

### `aead_pkcs7_pad`

```c
aead_status aead_pkcs7_pad(uint8_t *buf, size_t cap, size_t len,
                           size_t *out_len);
```

| Item | Description |
| --- | --- |
| Parameters | `cap` — must be >= `len + pad_len` |
| Returns | `AEAD_OK`. Writes 1..16 padding bytes |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL` |
| Thread safety | caller's responsibility |
| Constant time | yes |

### `aead_pkcs7_unpad`

```c
aead_status aead_pkcs7_unpad(const uint8_t *buf, size_t len,
                             size_t *out_len);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_OK`. Validates and strips |
| Errors | `AEAD_ERR_AUTH_FAILED` (malformed padding), `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` |
| Constant time | **yes** (with respect to the padding contents) |
| Why `AUTH_FAILED` | deliberately the **same** code as a MAC failure, so a caller cannot accidentally build a padding oracle by distinguishing the two |

---

## See also

- [`aead_aead.h`](aead_aead.en.md) — AEAD constructions
- [`aead_aes.h`](aead_aes.en.md) / [`aead_sm4.h`](aead_sm4.en.md) — block primitives
- [guide/security.en.md](../guide/security.en.md) — consequences of XTS having no authentication
