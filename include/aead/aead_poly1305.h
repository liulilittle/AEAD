/*
 * aead_poly1305.h -- merged contract: Poly1305 one-time authenticator.
 *
 * Poly1305 is a one-time MAC: a key must never authenticate two messages.  The
 * API makes that structural: the key is required at init, `final` finalises the
 * context, and any later `update` returns AEAD_ERR_STATE.  There is no way to
 * authenticate a second message without an explicit re-init.
 */

#ifndef AEAD_POLY1305_H
#define AEAD_POLY1305_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_POLY1305_KEY_SIZE      32u
#define AEAD_POLY1305_TAG_SIZE      16u

/*
 * Context layout, 192 bytes, align 64:
 *   header                    16
 *   r (radix 2^26, 5 limbs)   20  padded to 24
 *   h (radix 2^26, 5 limbs)   20  padded to 24
 *   pad s (4 x u32)           16
 *   AVX2 r (44/44/42)         24
 *   AVX2 h (44/44/42)         24
 *   partial block buffer      16
 *   buffered length            4
 *   finalised flag             4
 *   pad                       44
 *
 * Both the portable radix-2^26 and the AVX2 44/44/42 representations are
 * resident, so a context can be handed to either backend without a conversion
 * step.  That costs 48 bytes and removes a whole class of "converted on one
 * path, forgot on the other" bugs.
 */
#define AEAD_POLY1305_CTX_BYTES     192u
#define AEAD_POLY1305_CTX_ALIGN     64u

typedef struct aead_poly1305_ctx {
    AEAD_ALIGN(AEAD_POLY1305_CTX_ALIGN) uint8_t opaque[AEAD_POLY1305_CTX_BYTES];
} aead_poly1305_ctx;

/* Initialise with a 32-byte one-time key (r clamped, s retained). */
AEAD_API aead_status aead_poly1305_init(aead_poly1305_ctx *ctx,
                                        const uint8_t key[AEAD_POLY1305_KEY_SIZE]);

/* Absorb `len` bytes; any number of calls before final().  After final() this
 * returns AEAD_ERR_STATE. */
AEAD_API aead_status aead_poly1305_update(aead_poly1305_ctx *ctx,
                                          const uint8_t *data, size_t len);

/* Write the 16-byte tag and finalise.  The context is NOT wiped, so the caller
 * can compare the tag and then call clear(). */
AEAD_API aead_status aead_poly1305_final(aead_poly1305_ctx *ctx,
                                         uint8_t tag[AEAD_POLY1305_TAG_SIZE]);

/* One-shot: tag = Poly1305(key, data, len).  `data` may be NULL when len == 0. */
AEAD_API aead_status aead_poly1305(const uint8_t key[AEAD_POLY1305_KEY_SIZE],
                                   const uint8_t *data, size_t len,
                                   uint8_t tag[AEAD_POLY1305_TAG_SIZE]);

/* Constant-time verification.  Returns AEAD_OK or AEAD_ERR_AUTH_FAILED. */
AEAD_API aead_status aead_poly1305_verify(const uint8_t key[AEAD_POLY1305_KEY_SIZE],
                                          const uint8_t *data, size_t len,
                                          const uint8_t tag[AEAD_POLY1305_TAG_SIZE]);

/* Wipe the context.  Safe on NULL and safe twice. */
AEAD_API void aead_poly1305_clear(aead_poly1305_ctx *ctx);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_POLY1305_H */
