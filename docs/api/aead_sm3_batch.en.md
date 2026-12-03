# `aead_sm3_batch.h` — multi-message SM3 batch API (GB/T 32905-2016)

English | [简体中文](aead_sm3_batch.zh.md)

---

## Functions and constants

This header is **additive**: it does not change any of the frozen 1.x headers.
It hashes **n independent messages together**, one SIMD lane per message, which
is the only way to accelerate SM3 on x86 (SM3 has no SHA-NI-style extension).

A single SM3 stream is a serial Merkle-Damgard chain — the compression of block
N feeds block N+1 — so one message cannot be split across lanes. N *independent*
messages have no such dependency, so their common full-block prefix is processed
in one multi-lane kernel (8 lanes with AVX2, 16 with AVX-512), then the
per-message tails.

The one-shot single-message `aead_sm3()` contract is unchanged:
`aead_sm3_batch(msgs, lens, 1, outs)` is bit-identical to it.

Backend selection is runtime-gated exactly like `aead_digest.h`: a call **never**
executes an instruction the CPU does not advertise, and when no x86 kernel is
usable the call falls back to the portable kernel. `AEAD_DIGEST_BACKEND` is
honoured, so a test can force the portable path and prove the batch agrees.

---

## Constants

| Constant | Value | Meaning |
| --- | --- | --- |
| `AEAD_SM3_BATCH_MAX` | `32u` | maximum independent messages per batch call |
| `AEAD_SM3_BATCH_CTX_BYTES` | `4096u` | streaming context size |
| `AEAD_SM3_BATCH_CTX_ALIGN` | `64u` | streaming context alignment |

`AEAD_SM3_BATCH_MAX` = 32 covers one AVX-512 pass (16 lanes) plus the next pass,
and keeps the streaming context below 4 KiB.

---

## One-shot

### `aead_sm3_batch`

```c
aead_status aead_sm3_batch(const uint8_t *const *msgs,
                           const size_t *lens, size_t n,
                           uint8_t *outs);
```

| Item | Description |
| --- | --- |
| `n` | must be in `[1, AEAD_SM3_BATCH_MAX]` |
| `msgs[i]` | points at the i-th message (NULL legal only when `lens[i]` is 0) |
| `lens[i]` | length of the i-th message |
| `outs` | `n * 32` contiguous bytes; digest i is written to `outs + 32 * i` |
| Returns | `AEAD_OK`, `AEAD_ERR_NULL_PTR`, or `AEAD_ERR_INVALID_ARG` |
| Thread safety | yes (no shared state) |
| Constant time | no — message length is data-dependent |

---

## Streaming

### `aead_sm3_batch_init`

```c
aead_status aead_sm3_batch_init(aead_sm3_batch_ctx *ctx, size_t n);
```

Initialise a batch context for exactly `n` independent streams
(`1 <= n <= AEAD_SM3_BATCH_MAX`).

### `aead_sm3_batch_update`

```c
aead_status aead_sm3_batch_update(aead_sm3_batch_ctx *ctx, size_t lane,
                                  const uint8_t *data, size_t len);
```

Absorb `len` bytes into stream `lane` (`0 <= lane < n` from init).

### `aead_sm3_batch_final`

```c
aead_status aead_sm3_batch_final(aead_sm3_batch_ctx *ctx, size_t lane,
                                 uint8_t out[32]);
```

Write the 32-byte digest of stream `lane` into `out` and mark the stream
finalised. Streams finalise independently; the others stay absorbable.

### `aead_sm3_batch_clear`

```c
void aead_sm3_batch_clear(aead_sm3_batch_ctx *ctx);
```

Zero the context.

---

## Streaming context

```c
typedef struct aead_sm3_batch_ctx {
    AEAD_ALIGN(AEAD_SM3_BATCH_CTX_ALIGN) uint8_t opaque[AEAD_SM3_BATCH_CTX_BYTES];
} aead_sm3_batch_ctx;
```

Opaque, 64-byte aligned, 4096 bytes. Allocate on the heap or as a static; never
inspect the contents.

---

## Example

```c
const uint8_t *msgs[2] = { a, b };
size_t lens[2] = { sizeof a, sizeof b };
uint8_t digests[64];

aead_status st = aead_sm3_batch(msgs, lens, 2, digests);
/* digests[0..31]  = SM3(a) */
/* digests[32..63] = SM3(b) */
```

---

## See also

- [`aead_digest.h`](aead_digest.en.md) — single-stream digests and XOFs
- `tests/digest/test_digest_sm3_batch.c` — batch KAT and differential tests
