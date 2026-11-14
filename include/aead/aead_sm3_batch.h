/*
 * aead_sm3_batch.h -- multi-message SM3 batch API (additive, GB/T 32905-2016).
 *
 * WHY THIS EXISTS
 * ---------------
 * A single SM3 stream is a serial Merkle-Damgard chain: the compression of
 * block N feeds block N+1, so one message cannot be split across SIMD lanes.
 * But N *independent* messages have no such dependency between them.  Hashing
 * those N messages together -- one SIMD lane per message -- is the only way to
 * get x86 acceleration out of SM3, which has no SHA-NI-style extension.
 *
 * This header adds that capability without touching the frozen 1.x API:
 *
 *   - aead_sm3_batch(msgs, lens, n, outs) is the high-throughput entry point.
 *     It processes the common full-block prefix of all n messages in one
 *     multi-lane x86 kernel (8 lanes with AVX2, 16 with AVX-512), then the
 *     per-message tails.  The one-shot single-message aead_sm3() contract is
 *     unchanged; aead_sm3_batch(msgs, lens, 1, outs) is bit-identical to it.
 *
 *   - aead_sm3_batch_*_ctx is a streaming form for callers that must feed the
 *     messages incrementally.  It is correct on every platform and uses the
 *     same portable kernel as aead_sm3().
 *
 * Backend selection is runtime-gated exactly like aead_digest.h: a call never
 * executes an instruction the CPU does not advertise, and when no x86 kernel
 * is usable the call falls back to the portable kernel.  AEAD_DIGEST_BACKEND is
 * honoured, so a test can force the portable path and prove the batch agrees.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_SM3_BATCH_H
#define AEAD_SM3_BATCH_H

#include "aead_common.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum number of independent messages per batch call.  32 covers one
 * AVX-512 pass (16 lanes) plus the next pass, and keeps the streaming context
 * below 4 KiB. */
#define AEAD_SM3_BATCH_MAX       32u

/* Streaming context: opaque, 64-byte aligned. */
#define AEAD_SM3_BATCH_CTX_BYTES 4096u
#define AEAD_SM3_BATCH_CTX_ALIGN 64u

/*
 * Hash `n` independent messages with SM3.  `n` must be in [1,
 * AEAD_SM3_BATCH_MAX]; `msgs[i]` points at the i-th message and `lens[i]` is its
 * length (a NULL pointer is legal only when lens[i] is 0).  `outs` must point
 * at n * 32 contiguous bytes; the i-th digest is written to outs + 32 * i.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, or AEAD_ERR_INVALID_ARG.
 */
AEAD_API aead_status aead_sm3_batch(const uint8_t *const *msgs,
                                    const size_t *lens, size_t n,
                                    uint8_t *outs);

typedef struct aead_sm3_batch_ctx {
    AEAD_ALIGN(AEAD_SM3_BATCH_CTX_ALIGN) uint8_t opaque[AEAD_SM3_BATCH_CTX_BYTES];
} aead_sm3_batch_ctx;

/* Initialise a batch context for exactly `n` independent streams (1 <= n <=
 * AEAD_SM3_BATCH_MAX). */
AEAD_API aead_status aead_sm3_batch_init(aead_sm3_batch_ctx *ctx, size_t n);

/* Absorb `len` bytes into stream `lane` (0 <= lane < n from init). */
AEAD_API aead_status aead_sm3_batch_update(aead_sm3_batch_ctx *ctx, size_t lane,
                                           const uint8_t *data, size_t len);

/* Write the 32-byte digest of stream `lane` into `out` and mark the stream
 * finalised.  Streams finalise independently; the others stay absorbable. */
AEAD_API aead_status aead_sm3_batch_final(aead_sm3_batch_ctx *ctx, size_t lane,
                                          uint8_t out[32]);

/* Zero the context. */
AEAD_API void aead_sm3_batch_clear(aead_sm3_batch_ctx *ctx);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_SM3_BATCH_H */
