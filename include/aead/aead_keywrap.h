/*
 * aead_keywrap.h -- AES Key Wrap (RFC 3394) and Key Wrap with Padding
 * (RFC 5649).
 *
 * Both algorithms wrap a key (or any opaque secret) under a Key Encryption
 * Key (KEK).  The KEK is an AES key of 128, 192 or 256 bits; the wrapped data
 * may be any length the respective RFC allows.
 *
 *   RFC 3394 KW   plaintext length must be a multiple of 8 bytes and at
 *                 least 16 bytes.  Output is in_len + 8 bytes.
 *   RFC 5649 KWP  plaintext length may be 1 .. 2^32-1 bytes.  Output is
 *                 in_len + 8 rounded up to the next multiple of 8 bytes,
 *                 i.e. 8 * (ceil(in_len / 8) + 1).
 *
 * The integrity check of the unwrap is mandatory: a modified ciphertext, a
 * wrong KEK and a wrong length are all reported as AEAD_ERR_AUTH_FAILED, and
 * `out` is zeroised over its whole capacity before returning.  The three
 * cases are indistinguishable to the caller.
 *
 * These are deterministic, unauthenticated-key-wrap primitives: there is no
 * nonce and no associated data.  Reusing a KEK for unrelated purposes, or
 * wrapping attacker-chosen data, is out of scope here.
 *
 * BUFFER RULES (all four entry points)
 * ------------------------------------
 *   - `kek_len` must be 16, 24 or 32; anything else is AEAD_ERR_KEY_LEN.
 *   - `out_cap` must be at least the wrapped length computed above, else
 *     AEAD_ERR_BUFFER_TOO_SMALL and `out` is untouched.
 *   - exact in-place (in == out) is supported; partial overlap is
 *     AEAD_ERR_OVERLAP.
 *   - on success `*out_len` is the number of bytes written.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_KEYWRAP_H
#define AEAD_KEYWRAP_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Wrapped length for RFC 3394 KW, or 0 when `in_len` is not wrapable
 * (not a multiple of 8, or less than 16). */
AEAD_API size_t aead_aes_kw_wrapped_len(size_t in_len);

/* Wrapped length for RFC 5649 KWP, or 0 when `in_len` is 0 or exceeds
 * 0xFFFFFFFF. */
AEAD_API size_t aead_aes_kwp_wrapped_len(size_t in_len);

/*
 * RFC 3394 section 2.2.1 (wrap) and 2.2.2 (unwrap).
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_KEY_LEN, AEAD_ERR_INVALID_ARG
 * (unwrappable length), AEAD_ERR_BUFFER_TOO_SMALL, AEAD_ERR_OVERLAP,
 * AEAD_ERR_AUTH_FAILED (unwrap only), or a backend error from
 * aead_key_init()/the block primitive.
 */
AEAD_API aead_status aead_aes_kw_wrap(const uint8_t *kek, size_t kek_len,
                                      const uint8_t *in, size_t in_len,
                                      uint8_t *out, size_t out_cap,
                                      size_t *out_len);

AEAD_API aead_status aead_aes_kw_unwrap(const uint8_t *kek, size_t kek_len,
                                        const uint8_t *in, size_t in_len,
                                        uint8_t *out, size_t out_cap,
                                        size_t *out_len);

/*
 * RFC 5649 section 4.1 (wrap) and 4.2 (unwrap).  For inputs that are a
 * multiple of 8 bytes and at least 16 bytes the ciphertext is identical to
 * RFC 3394 KW with the alternative initial value; the two entry points are
 * interchangeable there and the tests pin that.
 */
AEAD_API aead_status aead_aes_kwp_wrap(const uint8_t *kek, size_t kek_len,
                                       const uint8_t *in, size_t in_len,
                                       uint8_t *out, size_t out_cap,
                                       size_t *out_len);

AEAD_API aead_status aead_aes_kwp_unwrap(const uint8_t *kek, size_t kek_len,
                                         const uint8_t *in, size_t in_len,
                                         uint8_t *out, size_t out_cap,
                                         size_t *out_len);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_KEYWRAP_H */
