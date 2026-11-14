/*
 * aead_rc4.h -- RC4 (deprecated, compatibility only).
 *
 * ===========================================================================
 *  DEPRECATED AND INSECURE.  DO NOT USE RC4 IN NEW PROTOCOLS.
 * ===========================================================================
 *
 * RC4 is provided ONLY so that legacy formats can be read and written for
 * interoperability.  It is not a general-purpose cipher and this library never
 * selects it on any default path.
 *
 *   - RFC 7465 prohibits the use of RC4 in TLS.  All RC4 cipher suites were
 *     removed from TLS by RFC 7465 (and subsequently from TLS 1.3).
 *   - The keystream has strong statistical biases.  Fluhrer-McGrew
 *     (FMS) discovered long-term correlations between key bytes and output
 *     bytes; Mantin and Shamir found a significant bias of the second output
 *     byte toward zero.  These biases have been used to attack WEP, WPA
 *     (TKIP) and TLS records.
 *   - Related-key and key-collision weaknesses are well documented; keys
 *     whose bytes are related produce related initial states.
 *   - RC4 has no authentication.  Ciphertext modification is undetectable.
 *
 * RC4-drop-n discards the first n keystream bytes to avoid the worst
 * key-schedule biases.  It is a mitigation, not a repair: the cipher remains
 * broken, and n=768/3072 do not make it safe.  Use AES-GCM, ChaCha20-Poly1305,
 * AES-GCM-SIV or AES-SIV instead.
 *
 * This is a byte-oriented stream cipher: encrypt and decrypt are the same
 * operation, and reusing a key with two different messages reveals the XOR of
 * the plaintexts.  Nonce/IV discipline is the caller's responsibility and RC4
 * has no nonce at all.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_RC4_H
#define AEAD_RC4_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Largest supported key is 256 bytes; 1..256 is accepted. */
#define AEAD_RC4_MAX_KEY_BYTES 256u
#define AEAD_RC4_STATE_BYTES   258u

/* Opaque streaming state.  Copyable; no pointers inside. */
typedef struct aead_rc4_ctx {
    uint8_t s[256];
    uint8_t i;
    uint8_t j;
} aead_rc4_ctx;

/* Initialise without dropping keystream bytes.  */
AEAD_API aead_status aead_rc4_init(aead_rc4_ctx *ctx, const uint8_t *key,
                                   size_t key_len);

/* Initialise and discard the first `drop` keystream bytes (RC4-drop-n).
 * drop == 768 and drop == 3072 are the conventional values.  drop must fit in
 * 32 bits; the cost is O(drop). */
AEAD_API aead_status aead_rc4_init_drop(aead_rc4_ctx *ctx, const uint8_t *key,
                                        size_t key_len, uint32_t drop);

/* XOR `len` bytes of keystream into `in`, writing `out`.  Exact in-place
 * (out == in) is supported; partial overlap is AEAD_ERR_OVERLAP. */
AEAD_API aead_status aead_rc4_crypt(aead_rc4_ctx *ctx, const uint8_t *in,
                                    size_t len, uint8_t *out);

/* Write `len` raw keystream bytes to `out`. */
AEAD_API aead_status aead_rc4_keystream(aead_rc4_ctx *ctx, uint8_t *out,
                                        size_t len);

/* Wipe the state.  Safe on NULL and safe twice. */
AEAD_API void aead_rc4_clear(aead_rc4_ctx *ctx);

/* One-shot convenience wrapper (init, XOR, wipe).  DEPRECATED AND INSECURE. */
AEAD_API aead_status aead_rc4(const uint8_t *key, size_t key_len,
                              uint32_t drop, const uint8_t *in, size_t len,
                              uint8_t *out);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_RC4_H */
