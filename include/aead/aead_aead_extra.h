/*
 * aead_aead_extra.h -- AEAD algorithms outside the frozen 1.x set.
 *
 * This header is additive: it changes no existing declaration and includes only
 * aead_common.h, so a consumer that does not use these algorithms pays nothing.
 *
 * Algorithms (IANA "AEAD Algorithms" registry ids in brackets):
 *
 *   AEAD_AEGIS128L     [32]  RFC 10032, 16-byte key, 16-byte nonce,
 *                            1024-bit state, 256-bit rate, tag 16 or 32 bytes
 *   AEAD_AEGIS256      [33]  RFC 10032, 32-byte key, 32-byte nonce,
 *                            768-bit state, 128-bit rate, tag 16 or 32 bytes
 *   AEAD_AEGIS128X2    [34]  RFC 10032, parallel AEGIS-128L, D = 2
 *   AEAD_AEGIS128X4    [35]  RFC 10032, parallel AEGIS-128L, D = 4
 *   AEAD_AEGIS256X2    [36]  RFC 10032, parallel AEGIS-256,  D = 2
 *   AEAD_AEGIS256X4    [37]  RFC 10032, parallel AEGIS-256,  D = 4
 *   AEAD_XAES_256_GCM  [39]  C2SP XAES-256-GCM: 32-byte key, 24-byte nonce,
 *                            12-byte GCM nonce derived per message
 *   Ascon-AEAD128            NIST SP 800-232 (final, 2025-08):
 *                            16-byte key, 16-byte nonce, rate 128,
 *                            capacity 192, p[12], tag 16 bytes
 *
 * ERROR CONTRACT (identical to the frozen AEAD entry points):
 *   - Every argument and length check happens before the first write, so any
 *     error other than AEAD_ERR_AUTH_FAILED leaves `out` untouched.
 *   - AEAD_ERR_AUTH_FAILED (-15) from open() zeroises the whole
 *     out[0 .. out_cap) range before returning (unless `out` is NULL, which
 *     selects verify-only and writes nothing).
 *   - Tag comparison is constant time.
 *
 * NONCE RULES (fixed, never guessed):
 *   128L / 128X2 / 128X4    exactly 16 bytes
 *   256 / 256X2 / 256X4     exactly 32 bytes
 *   XAES-256-GCM            exactly 24 bytes
 *   Ascon-AEAD128           exactly 16 bytes
 *
 * TAG RULES:
 *   AEGIS variants          tag_len 16 or 32 (RFC 10032 section 3.9/4.9/5.4.7)
 *   XAES-256-GCM            16 only
 *   Ascon-AEAD128           16 only
 *
 * ALIASING: out == in is supported by every function; partial overlap is
 * AEAD_ERR_OVERLAP.  No alignment is required for any buffer.
 *
 * Copyright waived (CC0-1.0).
 */

#ifndef AEAD_AEAD_EXTRA_H
#define AEAD_AEAD_EXTRA_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Algorithm ids.  Appended to only; AEAD_EXTRA_COUNT is the sentinel and is
 * never a valid algorithm. */
typedef enum aead_extra_alg {
    AEAD_EXTRA_NONE = 0,
    AEAD_EXTRA_AEGIS128L,
    AEAD_EXTRA_AEGIS256,
    AEAD_EXTRA_AEGIS128X2,
    AEAD_EXTRA_AEGIS128X4,
    AEAD_EXTRA_AEGIS256X2,
    AEAD_EXTRA_AEGIS256X4,
    AEAD_EXTRA_XAES_256_GCM,
    AEAD_EXTRA_ASCON_AEAD128,
    AEAD_EXTRA_COUNT
} aead_extra_alg;

/* Metadata: never NULL, static storage; 0 for an unknown id. */
AEAD_API size_t      aead_extra_key_bytes(aead_extra_alg a);
AEAD_API size_t      aead_extra_nonce_bytes(aead_extra_alg a);
AEAD_API size_t      aead_extra_tag_bytes(aead_extra_alg a);
AEAD_API const char *aead_extra_name(aead_extra_alg a);

/*
 * One-shot authenticated encryption.
 *
 *   key_len    must equal aead_extra_key_bytes(a)
 *   nonce_len  must equal aead_extra_nonce_bytes(a)
 *   aad        may be NULL when aad_len == 0
 *   in         may be NULL when in_len == 0
 *   out        must have room for in_len bytes; NULL is rejected
 *   tag        must have room for tag_len bytes
 *   tag_len    16 or 32 for the AEGIS variants, otherwise exactly
 *              aead_extra_tag_bytes(a)
 *
 * Returns AEAD_OK, or one of the aead_status errors described above.
 */
AEAD_API aead_status aead_extra_seal(aead_extra_alg a,
    const uint8_t *key, size_t key_len,
    const uint8_t *nonce, size_t nonce_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    uint8_t *out, size_t out_cap,
    uint8_t *tag, size_t tag_len);

/*
 * One-shot authenticated decryption.  Same length rules as aead_extra_seal().
 *
 * `out` may be NULL with in_len > 0, which selects verify-only: the tag is
 * checked and nothing is written.  Otherwise out_cap must be >= in_len and on
 * AEAD_ERR_AUTH_FAILED the whole out[0 .. out_cap) range is zeroised.
 */
AEAD_API aead_status aead_extra_open(aead_extra_alg a,
    const uint8_t *key, size_t key_len,
    const uint8_t *nonce, size_t nonce_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    uint8_t *out, size_t out_cap,
    const uint8_t *tag, size_t tag_len);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_AEAD_EXTRA_H */
