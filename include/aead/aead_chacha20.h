/*
 * aead_chacha20.h -- merged contract: ChaCha20 and XChaCha20 (RFC 8439).
 *
 * Three nonce forms in one context (Plan A's capability, adopted):
 *   8  bytes  original DJB layout: 64-bit counter, 64-bit nonce
 *   12 bytes  IETF layout: 32-bit counter, 96-bit nonce
 *   24 bytes  XChaCha20: HChaCha20 subkey from the first 16 bytes, then the
 *             IETF layout with the remaining 8 bytes prefixed with four zeros
 *
 * The counter is the low 32 bits for the 12/24-byte forms and the low 64 bits
 * for the 8-byte form.  Exhaustion is always reported, never wrapped.
 *
 * `aead_chacha20_remaining()` returns uint64_t, not size_t, so it cannot
 * saturate on a 32-bit platform (audit finding M22 in A's proposal).
 */

#ifndef AEAD_CHACHA20_H
#define AEAD_CHACHA20_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_CHACHA20_KEY_SIZE      32u
#define AEAD_CHACHA20_BLOCK_SIZE    64u
#define AEAD_CHACHA20_NONCE_IETF    12u
#define AEAD_CHACHA20_NONCE_DJB     8u
#define AEAD_CHACHA20_NONCE_X       24u

/*
 * Context layout, 192 bytes, align 64:
 *   header            16
 *   state[16] u32     64
 *   keystream block   64
 *   HChaCha20 subkey  32
 *   block position     4
 *   flags              4
 *   pad                8
 */
#define AEAD_CHACHA20_CTX_BYTES     192u
#define AEAD_CHACHA20_CTX_ALIGN     64u

typedef struct aead_chacha20_ctx {
    AEAD_ALIGN(AEAD_CHACHA20_CTX_ALIGN) uint8_t opaque[AEAD_CHACHA20_CTX_BYTES];
} aead_chacha20_ctx;

/*
 * Initialise the stream.
 *   key      32 bytes, required
 *   nonce    8, 12 or 24 bytes; NULL only when nonce_len == 0, which is
 *            rejected because every ChaCha20 layout needs a nonce
 *   counter  initial block counter; must fit the nonce form's counter width
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_NONCE_LEN,
 * AEAD_ERR_COUNTER_EXHAUSTED (counter out of range for the form),
 * AEAD_ERR_NOT_SUPPORTED, AEAD_ERR_BACKEND_UNAVAILABLE.
 * On failure the context is zeroised.  The context does not retain key/nonce.
 */
AEAD_API aead_status aead_chacha20_init(aead_chacha20_ctx *ctx,
                                        const uint8_t *key,
                                        const uint8_t *nonce, size_t nonce_len,
                                        uint64_t counter);

/* Raw keystream (not XORed).  `out_cap` must be >= len. */
AEAD_API aead_status aead_chacha20_keystream(aead_chacha20_ctx *ctx,
                                             uint8_t *out, size_t len,
                                             size_t out_cap);

/*
 * XOR the keystream into `in` producing `out`.  Any fragment length including 0.
 * `in == out` supported; partial overlap is AEAD_ERR_OVERLAP.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_BUFFER_TOO_SMALL,
 * AEAD_ERR_OVERLAP, AEAD_ERR_STATE, AEAD_ERR_COUNTER_EXHAUSTED.
 * On any error `out` is untouched.
 */
AEAD_API aead_status aead_chacha20_update(aead_chacha20_ctx *ctx,
                                          const uint8_t *in, size_t len,
                                          uint8_t *out, size_t out_cap);

/* Bytes still available before the counter domain is exhausted. */
AEAD_API uint64_t aead_chacha20_remaining(const aead_chacha20_ctx *ctx);

/* Bytes already consumed. */
AEAD_API uint64_t aead_chacha20_consumed(const aead_chacha20_ctx *ctx);

/* Wipe the context, including the key state and buffered keystream. */
AEAD_API void aead_chacha20_clear(aead_chacha20_ctx *ctx);

/*
 * HChaCha20 (RFC 8439 section 2.3): 32-byte subkey from a 32-byte key and a
 * 16-byte nonce.  Standalone so XChaCha20-Poly1305 can be built without a
 * stream context.  `subkey` must not overlap `key` or `nonce16`.
 */
AEAD_API aead_status aead_hchacha20(const uint8_t *key, const uint8_t *nonce16,
                                    uint8_t *subkey);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_CHACHA20_H */
