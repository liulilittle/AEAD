# `aead_common.h` — core types, status codes, key context

English | [简体中文](aead_common.zh.md)

---

## Functions and constants

This header defines the **contractual foundation** of the library: status codes,
flags, identity enums, the key context (`aead_key`), byte spans (`aead_buf`),
memory helpers and context introspection.

**It depends on no other public header** (`aead_common.h` is the root of the
include graph). Every other public header is self-contained.

### Design invariants

These ten invariants are **testable contract**, not implementation detail:

| # | Statement |
| --- | --- |
| I1 | No allocation in the cryptographic core. Every context is a fixed published size. The optional transport layer (`src/net`, enabled by `AEAD_BUILD_ASIO`, not part of these headers) allocates its reactor objects and is outside this invariant. |
| I2 | No pointer inside a public context; a context may be `memcpy`'d and used at the new address. |
| I3 | Context sizes are identical on ILP32, LP64 and LLP64. |
| I4 | No `restrict`; exact in-place (`out == in`) is supported; partial overlap is `AEAD_ERR_OVERLAP`. |
| I5 | Every failure is a distinct negative `aead_status`. No `errno`, no error queue, no `abort`, no `exit`. |
| I6 | Flags are latched at init and **never** change ciphertext, tag or keystream; they affect error-path behaviour only. |
| I7 | `update(len == 0)` is a pure no-op: it does not advance the phase. |
| I8 | A one-shot operation is read-only on its key context, so one key context may be shared by any number of threads. |
| I9 | On `AEAD_ERR_AUTH_FAILED` a one-shot decrypt zeroises the caller's **whole** out buffer. |
| I10 | No weak-key or nonce-reuse detection; both are the caller's job and are stated as such. |

---

## Status codes `aead_status`

`AEAD_OK` is 0 and every error is a distinct negative value, so `st != AEAD_OK`
and `st < 0` are equivalent. Values are frozen for the whole 1.x ABI and are
appended to only.

| Value | Name | Meaning |
| --- | --- | --- |
| 0 | `AEAD_OK` | success |
| -1 | `AEAD_ERR_INVALID_ARG` | value out of range for a parameter |
| -2 | `AEAD_ERR_NULL_PTR` | a required pointer is NULL |
| -3 | `AEAD_ERR_BUFFER_TOO_SMALL` | `out_cap` / `tag_cap` insufficient |
| -4 | `AEAD_ERR_STATE` | call out of order, or wrong direction |
| -5 | `AEAD_ERR_OVERLAP` | illegal partial overlap |
| -6 | `AEAD_ERR_NOT_SUPPORTED` | not built in, or not offered by this build |
| -7 | `AEAD_ERR_BACKEND_UNAVAILABLE` | a forced backend is unusable on this CPU |
| -8 | `AEAD_ERR_KEY_LEN` | key length invalid for the cipher |
| -9 | `AEAD_ERR_NONCE_LEN` | nonce length invalid for the mode |
| -10 | `AEAD_ERR_TAG_LEN` | tag length invalid for the mode |
| -11 | `AEAD_ERR_LENGTH_LIMIT` | message or AAD beyond the algorithm bound |
| -12 | `AEAD_ERR_INCOMPLETE_BLOCK` | `final()` with a residual block |
| -13 | `AEAD_ERR_DATA_UNIT_LEN` | XTS unit < 16 B or > 16 MiB |
| -14 | `AEAD_ERR_COUNTER_EXHAUSTED` | keystream counter domain used up |
| -15 | `AEAD_ERR_AUTH_FAILED` | tag or padding mismatch; **out was zeroised** |
| -16 | `AEAD_ERR_INTERNAL` | invariant violated; report a bug |
| -17 | `AEAD_ERR_CTX_CORRUPT` | context magic/kind mismatch |
| -18 | `AEAD_ERR_ABI_MISMATCH` | context ABI revision differs |
| -19 | `AEAD_ERR_AD_COUNT` | SIV AD components > 126 |

**`AEAD_ERR_AUTH_FAILED` versus `AEAD_ERR_CTX_CORRUPT`**: the former means "the
data is untrustworthy but structurally valid"; the latter means "this is not a
valid context at all". Confusing them turns a forgery rejection into an
internal error, or vice versa.

### `aead_status_str`

```c
const char *aead_status_str(aead_status status);
```

| Item | Description |
| --- | --- |
| Parameter | `status` — any `aead_status` value, including out-of-range |
| Returns | **Never NULL**. A stable English description for known values; `"unknown status"` otherwise |
| Errors | none (no status is returned) |
| Thread safety | yes. Static storage, never freed |
| Constant time | not applicable (diagnostic output only) |

---

## Operation flags

Flags are validated at init, latched in the context header, and never change
afterwards (invariant I6).

| Value | Name | Effect |
| --- | --- | --- |
| `0x00000000` | `AEAD_FLAG_NONE` | no flags |
| `0x00000001` | `AEAD_FLAG_NO_PADDING` | ECB/CBC: do not add or remove PKCS#7 padding |
| `0x00000002` | `AEAD_FLAG_CTR_LOW32` | CTR: increment only the low 32 bits and report exhaustion on wrap |
| `0x00000010` | `AEAD_FLAG_VERIFY_ONLY` | one-shot decrypt: verify the tag without producing plaintext |
| `0x00000020` | `AEAD_FLAG_ALLOW_COUNTER_OVERFLOW` | test hook only; `AEAD_ERR_INVALID_ARG` in a default build |

`AEAD_FLAG_ALL_MASK` is `0x33`. Unknown bits are `AEAD_ERR_INVALID_ARG`.

---

## Identity enums

### `aead_dir`

`AEAD_ENCRYPT = 0`, `AEAD_DECRYPT = 1`.

**Note**: 0 is encrypt, so a transposed argument silently turns an encryptor
into a decryptor. That is why every streaming init also has a
**direction-in-the-name** form (`*_init_encrypt` / `*_init_decrypt`); prefer it.

### `aead_cipher`

| Value | Name |
| --- | --- |
| 0 | `AEAD_CIPHER_NONE` |
| 1 | `AEAD_CIPHER_AES_128` |
| 2 | `AEAD_CIPHER_AES_192` |
| 3 | `AEAD_CIPHER_AES_256` |
| 4 | `AEAD_CIPHER_SM4` |
| 5 | `AEAD_CIPHER_CHACHA20` |
| 6 | `AEAD_CIPHER_COUNT` (sentinel, never valid) |

### `aead_mode`

`NONE`, `ECB`, `CBC`, `CFB128`, `OFB`, `CTR`, `XTS`, `CMAC`, `GCM`, `CCM`,
`EAX`, `OCB`, `SIV`, `GCM_SIV`, `CHACHA20_POLY1305`, `XCHACHA20_POLY1305`,
with sentinel `AEAD_MODE_COUNT`.

`AEAD_MODE_COUNT` is never a valid mode. `aead_alg_get()` enumerates the
(cipher, mode) pairs a build **actually offers**.

### `aead_backend`

| Value | Name | Notes |
| --- | --- | --- |
| 0 | `AEAD_BACKEND_AUTO` | **request value only**; a context always latches a concrete id |
| 1 | `AEAD_BACKEND_SOFT` | portable C99, always available |
| 2 | `AEAD_BACKEND_AESNI` | x86-64: AES-NI + PCLMUL + SSE4.1 |
| 3 | `AEAD_BACKEND_AVX2` | x86-64: + AVX2 |
| 4 | `AEAD_BACKEND_VAES` | x86-64: + VAES + VPCLMUL |
| 5 | `AEAD_BACKEND_AVX512` | x86-64: + AVX-512F/VL/BW |
| 6 | `AEAD_BACKEND_GFNI` | x86-64: + GFNI |
| 7 | `AEAD_BACKEND_NEON` | AArch64: crypto extensions + NEON |
| 8 | `AEAD_BACKEND_COUNT` | sentinel |

### `aead_ctx_kind`

For diagnostics and the header kind check: `FREE`, `KEY`, `SIV_KEY`, `STREAM`,
`XTS`, `CMAC`, `GHASH`, `POLYVAL`, `CHACHA20`, `POLY1305`, `SHA256`,
`HMAC_SHA256`, `HKDF_SHA256`, `GCM_STREAM`, `CCM_STREAM`, `EAX_STREAM`,
`OCB_STREAM`, `CCP_STREAM`, `ANY_STREAM`, `COUNT`.

### `aead_state`

`FREE`, `READY`, `AAD`, `DATA`, `FINAL`.

---

## Key context `aead_key`

```c
#define AEAD_KEY_BYTES  384u
#define AEAD_KEY_ALIGN  64u

typedef struct aead_key {
    AEAD_ALIGN(AEAD_KEY_ALIGN) uint8_t opaque[AEAD_KEY_BYTES];
} aead_key;
```

One key context serves **every mode and every AEAD construction** for one
cipher. It is 64-byte aligned.

**Layout (384 bytes = 6 x 64):**

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 16 | header (magic, abi, kind, phase, flags, cipher, backend, rounds, key_len) |
| 16 | 240 | AES round keys, 15 x 16 (SM4 uses the first 128 bytes) |
| 256 | 16 | GCM / SM4-GCM hash subkey `H = E(K, 0^128)` |
| 272 | 16 | OCB `L_* = dbl(E(K, 0^128))` |
| 288 | 16 | OCB `L_$ = dbl(L_*)` |
| 304 | 16 | CMAC K1 |
| 320 | 16 | CMAC K2 |
| 336 | 48 | reserved / tail padding |

**Every per-key mode constant (H, L_*, L_$, K1, K2) is computed eagerly at
init, never lazily.** That is what makes a `const aead_key *` genuinely
immutable and therefore shareable across threads.

**There is no 960-byte AVX-512 pre-broadcast cache.** The 15 broadcast round
keys fit in 15 of the 32 ZMM registers alongside 8 data registers and 4
bookkeeping registers (27 of 32), so the AVX-512 kernel broadcasts once per
kernel invocation. For a 1 MiB message that is 15 broadcasts instead of
229 376, and it saves 960 bytes on every key context -- including the SM4 and
ChaCha20 cases that never use AES at all.

### `aead_cipher_key_len_ok`

```c
int aead_cipher_key_len_ok(aead_cipher cipher, size_t key_len);
```

| Item | Description |
| --- | --- |
| Parameters | `cipher` — cipher id; `key_len` — bytes to check |
| Returns | 1 when `key_len` is valid for the cipher, 0 otherwise |
| Errors | none (a boolean is returned, not a status) |
| Thread safety | yes (pure function) |
| Constant time | yes (lengths are not secret) |

### `aead_cipher_block_size`

```c
size_t aead_cipher_block_size(aead_cipher cipher);
```

| Item | Description |
| --- | --- |
| Returns | 16 for AES/SM4, 64 for ChaCha20, 0 for `AEAD_CIPHER_NONE` or out of range |
| Errors | none. **Never negative, never faults** |
| Thread safety | yes |
| Constant time | yes |

### `aead_cipher_key_size`

```c
size_t aead_cipher_key_size(aead_cipher cipher);
```

| Item | Description |
| --- | --- |
| Returns | 16/24/32 for AES-128/192/256, 16 for SM4, 32 for ChaCha20, 0 otherwise |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

**This is the length to *generate***, not merely a length that happens to pass
`aead_cipher_key_len_ok()`.

### `aead_cipher_name`

```c
const char *aead_cipher_name(aead_cipher cipher);
```

| Item | Description |
| --- | --- |
| Returns | **Never NULL**: `"AES-128"`, `"AES-192"`, `"AES-256"`, `"SM4"`, `"ChaCha20"`, `"none"`, `"unknown"` |
| Errors | none |
| Thread safety | yes. Static storage, never freed |
| Constant time | not applicable |

### `aead_key_init` / `aead_key_init_ex`

```c
aead_status aead_key_init(aead_key *key_ctx, aead_cipher cipher,
                          const uint8_t *key, size_t key_len);
aead_status aead_key_init_ex(aead_key *key_ctx, aead_cipher cipher,
                             const uint8_t *key, size_t key_len,
                             aead_backend backend);
```

| Item | Description |
| --- | --- |
| Parameters | `key_ctx` — caller storage, >= 384 bytes, 64-byte aligned, contents ignored; `cipher` — cipher id; `key` — key bytes; `key_len` — byte count; `backend` — explicit backend, `AEAD_BACKEND_AUTO` allowed |
| Returns | `AEAD_OK` or the errors below |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` (cipher out of range, or `AEAD_CIPHER_CHACHA20`, which has no key schedule), `AEAD_ERR_KEY_LEN`, `AEAD_ERR_NOT_SUPPORTED` (cipher not built in), `AEAD_ERR_BACKEND_UNAVAILABLE` |
| On failure | the context is **fully zeroised** |
| Thread safety | safe per context object; distinct objects on distinct threads are safe |
| Constant time | key expansion runs in time depending only on `cipher` and `key_len`, never on key bytes |

`aead_key_init()` is `aead_key_init_ex(..., AEAD_BACKEND_AUTO)`.

### `aead_key_clear`

```c
void aead_key_clear(aead_key *key_ctx);
```

| Item | Description |
| --- | --- |
| Parameter | `key_ctx` — NULL is safe |
| Returns | nothing |
| Errors | none |
| Idempotence | safe on NULL, safe twice, safe on a zeroed blob |
| Thread safety | concurrent use of the *same* object is not safe; distinct objects are |
| Constant time | yes (`aead_secure_zero` uses volatile stores) |

### `aead_key_cipher` / `aead_key_backend` / `aead_key_rounds`

```c
aead_cipher  aead_key_cipher(const aead_key *key_ctx);
aead_backend aead_key_backend(const aead_key *key_ctx);
unsigned     aead_key_rounds(const aead_key *key_ctx);
```

| Item | Description |
| --- | --- |
| Returns | `cipher`: latched at init; `AEAD_CIPHER_NONE` for an uninitialised context. `backend`: latched at init; `AEAD_BACKEND_AUTO` for uninitialised. `rounds`: AES 10/12/14; 0 for non-AES or uninitialised |
| Errors | none |
| Thread safety | yes (read-only) |
| Constant time | yes |

---

## Byte span `aead_buf`

```c
typedef struct aead_buf {
    const uint8_t *ptr;
    size_t         len;
} aead_buf;
```

A non-owning (pointer, length) pair. `ptr` may be NULL only when `len` is zero.
Used for SIV's ordered AD components and for the generic AEAD parameter struct.

---

## Memory helpers

### `aead_secure_zero`

```c
void aead_secure_zero(void *ptr, size_t len);
```

| Item | Description |
| --- | --- |
| Parameters | `ptr` — buffer to zeroise; `len` — byte count |
| Returns | nothing |
| Errors | none. `NULL` + `0` is a no-op |
| Thread safety | caller's responsibility (distinct buffers are safe) |
| Constant time | uses volatile stores the optimiser **cannot** elide |

### `aead_ct_memcmp`

```c
int aead_ct_memcmp(const void *a, const void *b, size_t len);
```

| Item | Description |
| --- | --- |
| Parameters | `a`, `b` — buffers to compare; `len` — byte count |
| Returns | **memcmp polarity**: 0 when equal, 1 when different |
| Errors | none |
| Thread safety | yes (read-only) |
| Constant time | **yes**. Running time depends only on `len`, never on contents |

**Polarity warning**: 0 means "equal". That matches `memcmp` and is the opposite
of the common "0 means failure" macro convention. A mechanical
`memcmp`-to-this substitution is therefore safe; the reverse polarity would turn
a forgery acceptance into the default outcome.

### `aead_memxor`

```c
void aead_memxor(uint8_t *dst, const uint8_t *src, size_t len);
```

| Item | Description |
| --- | --- |
| Parameters | `dst` — target; `src` — source; `len` — byte count |
| Returns | nothing. Performs `dst ^= src` |
| Errors | none. `dst` and `src` **must not overlap** |
| Thread safety | caller's responsibility |
| Constant time | yes |

### `aead_ranges_overlap`

```c
int aead_ranges_overlap(const void *p, size_t len,
                        const void *q, size_t len2);
```

| Item | Description |
| --- | --- |
| Returns | 1 when `[p, p+len)` and `[q, q+len2)` partially overlap; **1 for exact equality too** |
| Errors | none |
| Thread safety | yes |
| Constant time | yes (addresses and lengths only) |

---

## Context introspection (diagnostics; never needed for correct use)

### `aead_ctx_bytes` / `aead_ctx_align`

```c
size_t aead_ctx_bytes(aead_ctx_kind kind);
size_t aead_ctx_align(aead_ctx_kind kind);
```

| Item | Description |
| --- | --- |
| Returns | runtime size / alignment requirement for the kind; 0 for an unknown kind |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

### `aead_ctx_kind_of` / `aead_ctx_state`

```c
aead_ctx_kind aead_ctx_kind_of(const void *ctx);
aead_state    aead_ctx_state(const void *ctx);
```

| Item | Description |
| --- | --- |
| Returns | kind / phase recorded in the context; `AEAD_CTX_KIND_FREE` / `AEAD_STATE_FREE` when invalid |
| Errors | none. **Never reads past the context header** (the header carries an abi field, so a context allocated by an older header is reported as a mismatch instead of being read out of bounds) |
| Thread safety | yes |
| Constant time | yes |

### `aead_mode_name`

```c
const char *aead_mode_name(aead_mode mode);
```

| Item | Description |
| --- | --- |
| Returns | **Never NULL**: `"ECB"`, `"CBC"`, `"CFB128"`, `"OFB"`, `"CTR"`, `"XTS"`, `"CMAC"`, `"GCM"`, `"CCM"`, `"EAX"`, `"OCB"`, `"SIV"`, `"GCM-SIV"`, `"ChaCha20-Poly1305"`, `"XChaCha20-Poly1305"`, `"none"`, `"unknown"` |
| Errors | none |
| Thread safety | yes. Static storage, never freed |
| Constant time | not applicable |

---

## See also

- [`aead.h`](aead.en.md) — umbrella header, algorithm registry, C++ RAII contract
- [`aead_version.h`](aead_version.en.md) — version and ABI check
- [guide/security.en.md](../guide/security.en.md) — security model and zeroisation
