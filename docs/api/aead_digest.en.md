# `aead_digest.h` — message digests and extensible-output functions (XOFs)

English | [简体中文](aead_digest.zh.md)

---

## Functions and constants

This header is **additive**: it does not change any of the frozen 1.x headers.
All algorithms share one 512-byte context so a caller can select an algorithm at
run time, and each algorithm also has a fixed-size one-shot convenience wrapper.

Dispatched hardware acceleration is runtime-gated; a call **never** executes an
instruction the CPU does not advertise. Selection can be pinned with the
`AEAD_DIGEST_BACKEND` environment variable (`soft`, `shani`, `avx2`, `avx512`).

| Algorithm id | Output bytes | Notes |
| --- | --- | --- |
| `AEAD_DIGEST_NONE` | — | sentinel |
| `AEAD_DIGEST_MD5` | 16 | legacy |
| `AEAD_DIGEST_SHA1` | 20 | legacy |
| `AEAD_DIGEST_SHA224` | 28 | |
| `AEAD_DIGEST_SHA256` | 32 | |
| `AEAD_DIGEST_SHA384` | 48 | |
| `AEAD_DIGEST_SHA512` | 64 | |
| `AEAD_DIGEST_SHA512_224` | 28 | |
| `AEAD_DIGEST_SHA512_256` | 32 | |
| `AEAD_DIGEST_SHA3_224` | 28 | |
| `AEAD_DIGEST_SHA3_256` | 32 | |
| `AEAD_DIGEST_SHA3_384` | 48 | |
| `AEAD_DIGEST_SHA3_512` | 64 | |
| `AEAD_DIGEST_SHAKE128` | 0 (XOF) | any length |
| `AEAD_DIGEST_SHAKE256` | 0 (XOF) | any length |
| `AEAD_DIGEST_BLAKE2B` | 64 | |
| `AEAD_DIGEST_BLAKE2S` | 32 | |
| `AEAD_DIGEST_SM3` | 32 | GB/T 32905-2016 |
| `AEAD_DIGEST_ASCON_HASH256` | 32 | NIST SP 800-232 |
| `AEAD_DIGEST_COUNT` | — | sentinel |

**18 algorithms** in total (excluding sentinels).

---

## Metadata

### `aead_digest_out_bytes`

```c
size_t aead_digest_out_bytes(aead_digest_alg alg);
```

| Item | Description |
| --- | --- |
| Returns | digest output size; **0 for an XOF**; 0 for an invalid algorithm |
| Errors | none |
| Thread safety | yes. Static value |
| Constant time | yes |

**0 for an XOF is deliberate**: SHAKE's output length is chosen by the caller, so
there is no "digest size".

### `aead_digest_block_bytes`

```c
size_t aead_digest_block_bytes(aead_digest_alg alg);
```

| Item | Description |
| --- | --- |
| Returns | block size: 64 for MD5/SHA-1/SHA-224/256/SHA3-224/256/BLAKE2s; 128 for SHA-384/512/SHA-512-224/256/SHA3-384/512/BLAKE2b; 168 for SHAKE128; 136 for SHAKE256 |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

### `aead_digest_name`

```c
const char *aead_digest_name(aead_digest_alg alg);
```

| Item | Description |
| --- | --- |
| Returns | **Never NULL**: `"MD5"`, `"SHA-1"`, `"SHA-224"`, `"SHA-256"`, `"SHA-384"`, `"SHA-512"`, `"SHA-512/224"`, `"SHA-512/256"`, `"SHA3-224"`, `"SHA3-256"`, `"SHA3-384"`, `"SHA3-512"`, `"SHAKE128"`, `"SHAKE256"`, `"BLAKE2b"`, `"BLAKE2s"`, `"SM3"`, `"Ascon-Hash256"`, `"none"`, `"unknown"` |
| Errors | none |
| Thread safety | yes. Static storage |
| Constant time | not applicable |

### `aead_digest_is_legacy`

```c
int aead_digest_is_legacy(aead_digest_alg alg);
```

| Item | Description |
| --- | --- |
| Returns | 1 for MD5 or SHA-1 |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

**Why a separate function**: it lets code state explicitly "a legacy algorithm is
used here" instead of hiding that fact in a comment.

---

## Generic streaming context

```c
#define AEAD_DIGEST_CTX_BYTES   512u
#define AEAD_DIGEST_CTX_ALIGN   64u

typedef struct aead_digest_ctx {
    AEAD_ALIGN(AEAD_DIGEST_CTX_ALIGN) uint8_t opaque[AEAD_DIGEST_CTX_BYTES];
} aead_digest_ctx;
```

512 bytes is sized for the largest algorithm (SHA3-512 / SHAKE: 200-byte state
plus a 168-byte absorb buffer) with headroom.

### `aead_digest_init`

```c
aead_status aead_digest_init(aead_digest_ctx *ctx, aead_digest_alg alg);
```

| Item | Description |
| --- | --- |
| Parameters | `ctx` — caller storage; `alg` — algorithm id (**must not be an XOF**; use `aead_xof_init` for those) |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` (invalid algorithm or an XOF) |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_digest_update`

```c
aead_status aead_digest_update(aead_digest_ctx *ctx,
                               const uint8_t *data, size_t len);
```

| Item | Description |
| --- | --- |
| Parameters | `data` — any length including 0 |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_CTX_CORRUPT`, `AEAD_ERR_INVALID_ARG` (XOF context), `AEAD_ERR_STATE` |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_digest_final`

```c
aead_status aead_digest_final(aead_digest_ctx *ctx, uint8_t *out,
                              size_t out_cap, size_t *out_len);
```

| Item | Description |
| --- | --- |
| Parameters | `out` — output; `out_cap` — must be >= digest size; **`out_len` — may be NULL** (verified legal; it is written only when non-NULL) |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR` (`ctx` or `out` is NULL), `AEAD_ERR_CTX_CORRUPT`, `AEAD_ERR_STATE` (already finalised or not initialised), `AEAD_ERR_INVALID_ARG` (XOF context; use `aead_xof_squeeze`), `AEAD_ERR_BUFFER_TOO_SMALL` (`out_cap` below the digest size) |
| Fixed-output algorithms | **never accept an `out_cap` smaller than the digest** |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_digest_clear`

```c
void aead_digest_clear(aead_digest_ctx *ctx);
```

| Item | Description |
| --- | --- |
| Parameter | NULL is safe |
| Returns | nothing. Wipes the **whole** 512 bytes (not just the used part), so the context can be safely reused across algorithms |
| Errors | none |
| Idempotence | safe on NULL, safe twice |
| Thread safety | safe per object |
| Constant time | yes |

### `aead_digest` (one-shot, generic)

```c
aead_status aead_digest(aead_digest_alg alg, const uint8_t *data,
                        size_t len, uint8_t *out, size_t out_cap,
                        size_t *out_len);
```

| Item | Description |
| --- | --- |
| Parameters | `data` — may be NULL when `len == 0`; `out_cap` — must be >= digest size for a fixed-output algorithm; **for an XOF, `out_cap` is the number of bytes to squeeze** |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_BUFFER_TOO_SMALL` |
| `out_len` | may be NULL. Written with the digest size for fixed-output algorithms; with `out_cap` for an XOF |
| Thread safety | yes (the internal context is on the stack and wiped before return) |
| Constant time | yes |

---

## One-shot convenience wrappers

Each fixed-output algorithm also has a dedicated one-shot function with the
algorithm baked in, so a caller does not need an `aead_digest_alg` argument:

```c
aead_status aead_<alg>(const uint8_t *d, size_t n, uint8_t *out);
```

| Function | Output |
| --- | --- |
| `aead_md5` | 16 |
| `aead_sha1` | 20 |
| `aead_sha224` | 28 |
| `aead_sha256` | 32 |
| `aead_sha384` | 48 |
| `aead_sha512` | 64 |
| `aead_sha512_224` | 28 |
| `aead_sha512_256` | 32 |
| `aead_sha3_224` | 28 |
| `aead_sha3_256` | 32 |
| `aead_sha3_384` | 48 |
| `aead_sha3_512` | 64 |
| `aead_blake2b` | 64 |
| `aead_blake2s` | 32 |
| `aead_sm3` | 32 |
| `aead_ascon_hash256` | 32 |

The two XOFs are variable-length and therefore keep an explicit length argument:

```c
aead_status aead_shake128(const uint8_t *d, size_t n, uint8_t *out,
                          size_t out_len);
aead_status aead_shake256(const uint8_t *d, size_t n, uint8_t *out,
                          size_t out_len);
```

All of them share the generic `aead_digest` contract: `d` may be NULL when
`n == 0`, the output buffer must be at least the digest size, and the return
codes are `AEAD_OK`, `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`,
`AEAD_ERR_BUFFER_TOO_SMALL`.

---

## XOF (SHAKE)

```c
aead_status aead_xof_init(aead_digest_ctx *ctx, aead_digest_alg alg);
aead_status aead_xof_update(aead_digest_ctx *ctx,
                            const uint8_t *data, size_t len);
aead_status aead_xof_squeeze(aead_digest_ctx *ctx, uint8_t *out,
                             size_t len);
```

| Item | Description |
| --- | --- |
| `alg` | must be `AEAD_DIGEST_SHAKE128` or `AEAD_DIGEST_SHAKE256`; anything else is `AEAD_ERR_INVALID_ARG` |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG`, `AEAD_ERR_CTX_CORRUPT`, `AEAD_ERR_STATE` |
| **Multiple squeezes** | **legal**. The first squeeze finalises the absorb phase; every later squeeze continues the same stream, so the concatenation of the outputs equals one squeeze of the total length |
| Thread safety | safe per object |
| Constant time | yes |

**`len` in `aead_xof_squeeze` is the number of output bytes**, not a capacity.
This is the key difference from `aead_digest_final`'s `out_cap`.

---

## Per-algorithm one-shot convenience wrappers

Fixed-size outputs, no `out_cap` needed.

| Function | Output |
| --- | --- |
| `aead_md5(d, n, out[16])` | 16 |
| `aead_sha1(d, n, out[20])` | 20 |
| `aead_sha224(d, n, out[28])` | 28 |
| `aead_sha384(d, n, out[48])` | 48 |
| `aead_sha512(d, n, out[64])` | 64 |
| `aead_sha512_224(d, n, out[28])` | 28 |
| `aead_sha512_256(d, n, out[32])` | 32 |
| `aead_sha3_224(d, n, out[28])` | 28 |
| `aead_sha3_256(d, n, out[32])` | 32 |
| `aead_sha3_384(d, n, out[48])` | 48 |
| `aead_sha3_512(d, n, out[64])` | 64 |
| `aead_shake128(d, n, out, out_len)` | `out_len` |
| `aead_shake256(d, n, out, out_len)` | `out_len` |
| `aead_blake2b(d, n, out[64])` | 64 |
| `aead_blake2s(d, n, out[32])` | 32 |

| Item | Description |
| --- | --- |
| Parameters | `d` — input, may be NULL when `n == 0` |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR` |
| Thread safety | yes |
| Constant time | yes |

Note that `aead_sha256()` lives in `aead_kdf.h` (because HKDF needs it), not in
this header.

---

## Performance and honest limits

Measured on the reference machine (64 KiB, TSC cpb, same-process against
OpenSSL 3.0.13):

| Algorithm | Ours | OpenSSL | Ratio | Note |
| --- | --- | --- | --- | --- |
| SHA-256 | 1.07 | 1.07 | **1.00x** | level |
| SHA-224 | 1.07 | 1.08 | 1.01x | |
| **BLAKE2b** | **1.87-2.07** | **2.06-2.25** | **1.08-1.11x** | **faster than OpenSSL** |
| SHA-1 | 1.10 | 0.99 | 0.90x | |
| MD5 | 3.01 | 2.50 | 0.83x | |
| SHA-512 | 3.42-3.69 | 2.29-2.52 | **0.66-0.68x** | see below |
| SHA-384 | 3.30 | 2.20 | 0.67x | |
| SHA-512/224 | 3.30 | 2.20 | 0.67x | |
| SHA-512/256 | 3.30 | 2.19 | 0.66x | |
| SHA3-224 | 5.43 | 3.55 | 0.65x | |
| SHA3-256 | 6.36 | 3.76 | 0.59x | |
| SHA3-384 | 7.44 | 4.91 | 0.66x | |
| SHA3-512 | 12.37 | 7.01 | 0.57x | |
| SHAKE128 | 5.41 | 3.20 | 0.59x | |
| SHAKE256 | 6.64 | 3.71 | 0.56x | |
| BLAKE2s | 5.50 | 3.45 | 0.63x | |

**Why the SHA-512 family is about 0.66x OpenSSL**: the AVX2 kernel vectorises
only the message schedule, and a single stream has no second message to
interleave. Closing the gap needs multi-buffering (processing several
independent messages at once), which changes the API shape.

**SHA3/SHAKE at about 0.56–0.66x**: the Keccak round function is serial, and
only a limited part can be vectorised on the AVX-512 path.

**BLAKE2b is the only digest faster than OpenSSL** (1.03–1.10x depending on
measurement conditions), because its round function is naturally SIMD-friendly.

See [performance.md](../performance.md).

---

## See also

- [`aead_kdf.h`](aead_kdf.en.md) — SHA-256 / HMAC / HKDF
- [guide/digests.en.md](../guide/digests.en.md) — usage guide
