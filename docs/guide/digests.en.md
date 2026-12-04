# Digests and XOFs

English | [简体中文](digests.zh.md)

---

## Two entry points

### 1. Generic context (algorithm is a run-time value)

```c
#include <aead/aead.h>
#include <aead/aead_digest.h>

aead_digest_ctx ctx;
uint8_t out[64];
size_t out_len = 0;

aead_digest_init(&ctx, AEAD_DIGEST_SHA256);
aead_digest_update(&ctx, part1, part1_len);
aead_digest_update(&ctx, part2, part2_len);
aead_digest_final(&ctx, out, sizeof(out), &out_len);
aead_digest_clear(&ctx);
```

**Advantage**: the algorithm can be a variable; one code path serves 16
algorithms.
**Context size**: a fixed 512 bytes (`AEAD_DIGEST_CTX_BYTES`).

### 2. Fixed-size convenience wrappers

```c
uint8_t digest[64];
aead_sha512(data, len, digest);        /* fixed 64-byte output, no out_cap */
aead_blake2b(data, len, digest);       /* fixed 64 bytes */
```

**Advantage**: no `out_cap` argument; the output size is in the type system.
**Disadvantage**: the algorithm is fixed at compile time.

Note that `aead_sha256()` lives in `aead_kdf.h` (because HKDF needs it), not in
`aead_digest.h`.

---

## The 18 algorithms

| Algorithm | Output | Block | Legacy | vs OpenSSL |
| --- | --- | --- | --- | --- |
| MD5 | 16 | 64 | **yes** | 0.83x |
| SHA-1 | 20 | 64 | **yes** | 0.90x |
| SHA-224 | 28 | 64 | | 1.01x |
| SHA-256 | 32 | 64 | | **1.00x** |
| SHA-384 | 48 | 128 | | 0.67x |
| SHA-512 | 64 | 128 | | 0.66x |
| SHA-512/224 | 28 | 128 | | 0.67x |
| SHA-512/256 | 32 | 128 | | 0.66x |
| SHA3-224 | 28 | 144 | | 0.65x |
| SHA3-256 | 32 | 136 | | 0.59x |
| SHA3-384 | 48 | 104 | | 0.66x |
| SHA3-512 | 64 | 72 | | 0.57x |
| SHAKE128 | XOF | 168 | | 0.59x |
| SHAKE256 | XOF | 136 | | 0.56x |
| **BLAKE2b** | 64 | 128 | | **1.08-1.11x** |
| BLAKE2s | 32 | 64 | | 0.63x |
| SM3 | 32 | 64 | | — |
| Ascon-Hash256 | 32 | 8 | | — |

The `—` entries have no OpenSSL counterpart to compare against.

**Only BLAKE2b and SHA-256 reach or exceed OpenSSL.** The rest are slower; the
reasons follow.

### Why the SHA-512 family is slow (0.66-0.68x)

The AVX2 kernel vectorises only the message schedule, and a single stream has no
second message to interleave. SHA-512 has 80 rounds per block, each depending on
the previous one, so a single stream is serial. Closing the gap needs
**multi-buffering** (processing several independent messages at once), which
changes the API shape.

### Why SHA3/SHAKE is slow (0.56–0.66x)

The Keccak round function is serial, and only a limited part can be vectorised on
the AVX-512 path. SHA3-512 is especially slow (0.57x) because it has the lowest
absorb rate (72 bytes per permutation).

### Why BLAKE2b is fast (1.03x)

BLAKE2b's round function is naturally SIMD-friendly: the G function operates
independently on each 64-bit word and can run in parallel.

---

## Marking legacy algorithms

```c
if (aead_digest_is_legacy(alg)) {
    /* MD5 or SHA-1: state explicitly that a legacy algorithm is used here */
}
```

**Why a separate function**: it lets code state explicitly "I know this is a
legacy algorithm", instead of hiding that fact in a comment. Neither MD5 nor SHA-1
belongs in a new protocol.

---

## XOF (SHAKE)

An XOF is an **extensible-output function**: absorb once, then squeeze any number
of bytes.

```c
aead_digest_ctx ctx;
uint8_t out[64];

aead_xof_init(&ctx, AEAD_DIGEST_SHAKE256);
aead_xof_update(&ctx, data, data_len);

/* Squeeze in two parts: the concatenation equals one 64-byte squeeze */
aead_xof_squeeze(&ctx, out, 32);
aead_xof_squeeze(&ctx, out + 32, 32);

aead_digest_clear(&ctx);
```

**Key difference**: `len` in `aead_xof_squeeze` is the **number of output bytes**,
not a capacity. This is the opposite of `aead_digest_final`'s `out_cap`.

### Multiple squeezes are legal

The first squeeze finalises the absorb phase; every later squeeze continues the
same stream. So:

```c
aead_xof_squeeze(&ctx, a, 16);
aead_xof_squeeze(&ctx, b, 16);
/* a || b == one 32-byte squeeze */
```

Compilable example: `docs/snippets/snippet_digests.c`.

### How `aead_digest()` behaves for an XOF

```c
uint8_t out[100];
size_t out_len = 0;
/* For an XOF, out_cap is the number of bytes to squeeze */
aead_digest(AEAD_DIGEST_SHAKE128, data, data_len, out, sizeof(out), &out_len);
assert(out_len == 100);
```

---

## `out_len` may be NULL

```c
/* Legal: no need to know how many bytes were written */
aead_digest_final(&ctx, out, sizeof(out), NULL);
```

The C API explicitly allows this (verified). The C++ wrapper provides two
overloads:

```cpp
h.final(out, sizeof(out), &n);   /* report the length */
h.final(out, sizeof(out));       /* do not */
```

---

## Clearing a context

```c
aead_digest_clear(&ctx);
```

It wipes the **whole 512 bytes**, not just the used part. That way the context can
be safely reused across algorithms: residual state from the previous algorithm
cannot leak into the next.

---

## Hex output (C++ wrapper)

```cpp
aead::hash h;
h.init(AEAD_DIGEST_SHA256);
h.update(data, len);

char hex[65];              /* 32 bytes x 2 + NUL */
h.hexdigest(hex, sizeof(hex));
/* hex == "fdeab9ac..." */
```

`hexdigest()` uses a temporary buffer internally and zeroises it immediately after
producing the output.

---

## MACs

Three MAC constructions, all with streaming and one-shot forms:

### HMAC-SHA256

```c
uint8_t mac[32];
aead_hmac_sha256(key, key_len, data, data_len, mac);

/* constant-time verification */
if (aead_hmac_sha256_verify(key, key_len, data, data_len, mac) == AEAD_OK) {
    /* match */
}
```

Any key length; keys longer than 64 bytes are hashed first (RFC 2104).

### CMAC-AES / CMAC-SM4

```c
uint8_t mac[16];
aead_cmac(&key, data, data_len, mac, 16);   /* full length */

/* truncated to 8 bytes */
aead_cmac(&key, data, data_len, mac, 8);    /* leftmost 8 bytes */
```

`tag_len` is 1..16. Truncation takes the leftmost bytes (SP 800-38B 6.3).

### Poly1305

```c
uint8_t mac[16];
aead_poly1305(one_time_key, data, data_len, mac);

if (aead_poly1305_verify(one_time_key, data, data_len, mac) == AEAD_OK) {
    /* match */
}
```

**One-time key**: the same key must never authenticate two messages. The library
enforces this structurally (`update` after `final` returns `AEAD_ERR_STATE`), but
it does **not** stop you from re-initialising with the same key bytes. That
remains a caller error.

---

## How the performance was measured

To reproduce the tables yourself:

```sh
cmake --build <build-dir> --target bench_digest
./<build-dir>/tests/digest/bench_digest
```

Methodology:
- TSC cycles/byte, and nothing else
- same process, A/B/B/A interleaved, median of at least 9
- 64 KiB buffer (1 KiB is dominated by EVP init overhead and is banned)
- 3-second busy-wait warm-up
- **the timed region contains only update**; EVP context creation and init happen
  outside the timer (otherwise context creation is charged to OpenSSL and inflates
  the ratio by about 20%)

---

## See also

- [`aead_digest.h`](../api/aead_digest.en.md) — full reference
- [`aead_kdf.h`](../api/aead_kdf.en.md) — SHA-256 / HMAC / HKDF
- [`aead_modes.h`](../api/aead_modes.en.md) — CMAC / GHASH / POLYVAL
- `docs/snippets/snippet_digests.c` — compilable example
