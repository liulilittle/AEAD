/*
 * aead_rc2.h -- RC2 block cipher (RFC 2268), 64-bit block.
 *
 * RC2 is a 64-bit block cipher by Ron Rivest with a variable-length key
 * (1..128 bytes) and a separate "effective key bits" parameter.  It is a
 * 16-round mixing function with two intermediate "mashing" rounds; the
 * key schedule expands the key to 64 16-bit words through the 256-byte
 * PITABLE permutation.
 *
 * DEPLOYMENT NOTE: RC2 is obsolete.  It exists here because two TLS 1.0
 * cipher suites require it:
 *
 *     TLS_RSA_EXPORT_WITH_RC2_CBC_40_MD5      (0x0006)
 *
 * and, for the record, the RSA-export suite is one of the few places where
 * a 5-byte key with 40 effective bits is legitimate.  Nothing in this
 * library selects RC2 automatically, no mode or AEAD construction is built
 * on it here, and it must not be used for new confidential data.
 *
 * EFFECTIVE KEY BITS: RFC 2268 section 2 lets a caller cap the effective
 * key length independently of the supplied key bytes.  `aead_rc2_init`
 * takes that parameter explicitly; the valid range is 1..1024.  The TLS
 * export suite above uses key_len = 5 and effective_bits = 40.  Silently
 * assuming 128 effective bits (the OpenSSL EVP default) is a
 * interoperability bug, so the parameter is mandatory rather than defaulted.
 *
 * INDEPENDENT KEY CONTEXT
 * RC2 does NOT reuse `aead_key`.  The `aead_cipher` enumeration is frozen and
 * has no RC2 member, and the expanded schedule (64 16-bit words plus the
 * effective-bit count) does not fit the AES-shaped aead_key layout.  The
 * context below is a plain copyable blob with no pointers.
 *
 * THREAD SAFETY: a one-shot operation is read-only on its context, so one
 * context may be shared by any number of threads (same rule as aead_key).
 *
 * SIDE CHANNELS: the encryption path uses only add/rotate/xor plus the
 * "mash" step, which indexes the expanded key with the low six bits of a
 * data word.  That is a data-dependent memory reference into a 128-byte
 * array.  The key schedule itself is table-driven on secret key bytes.
 * Neither is constant-time against an attacker who can observe caches; this
 * is the portable correctness fallback, and it takes no secret-dependent
 * branch.
 *
 * Copyright waived (CC0-1.0).
 */

#ifndef AEAD_RC2_H
#define AEAD_RC2_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_RC2_BLOCK_SIZE         8u
#define AEAD_RC2_MIN_KEY_SIZE       1u
#define AEAD_RC2_MAX_KEY_SIZE       128u

#define AEAD_RC2_MIN_EFFECTIVE_BITS 1u
#define AEAD_RC2_MAX_EFFECTIVE_BITS 1024u

/* TLS_RSA_EXPORT_WITH_RC2_CBC_40_MD5 (0x0006). */
#define AEAD_RC2_TLS_EXPORT_KEY_BITS 40u

/* 64 16-bit subkeys (RFC 2268 section 2: K[0]..K[63]). */
#define AEAD_RC2_RK_WORDS           64u

/*
 * Context size: 4 magic + 2 effective_bits + 1 key_len + 1 reserved +
 * 64 * 2 round-key bytes = 136.
 *
 * Layout:
 *
 *   field             size  meaning
 *   magic                4  AEAD_RC2_KEY_MAGIC after a successful init
 *   effective_bits       2  1..1024, the T1 of RFC 2268
 *   key_len              1  1..128, the T of RFC 2268
 *   reserved             1  zero
 *   rk                 128  K[0]..K[63], host order, 16 bits each
 *
 * A zero-initialised context is invalid, and so is one that was never passed
 * to aead_rc2_init(); both report AEAD_ERR_STATE.  The struct contains no
 * pointers and may be copied with memcpy and used at the new address
 * (invariant I2 of aead_common.h).
 */
#define AEAD_RC2_KEY_MAGIC          0x52433220u  /* "RC2 " */
#define AEAD_RC2_KEY_BYTES          136u

typedef struct aead_rc2_key {
    uint32_t magic;
    uint16_t effective_bits;
    uint8_t  key_len;
    uint8_t  reserved;
    uint16_t rk[AEAD_RC2_RK_WORDS];
} aead_rc2_key;

/*
 * Expand `key_len` (1..128) bytes of `key` with `effective_bits` (1..1024)
 * effective key bits into `ctx`.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, or AEAD_ERR_KEY_LEN (key_len out of
 * range, or effective_bits out of range).  On any failure `ctx` is fully
 * zeroised, so a failed init never leaves a usable half-built schedule.
 */
AEAD_API aead_status aead_rc2_init(aead_rc2_key *ctx, const uint8_t *key,
                                   size_t key_len, unsigned effective_bits);

/* Wipe the schedule.  Safe on NULL and safe to call twice. */
AEAD_API void aead_rc2_clear(aead_rc2_key *ctx);

/*
 * Encrypt/decrypt one 8-byte block.  `in == out` is supported; partial
 * overlap is AEAD_ERR_OVERLAP.  On error `out` is untouched.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_STATE (context not
 * initialised), AEAD_ERR_OVERLAP.
 */
AEAD_API aead_status aead_rc2_encrypt_block(const aead_rc2_key *ctx,
                                            const uint8_t *in, uint8_t *out);
AEAD_API aead_status aead_rc2_decrypt_block(const aead_rc2_key *ctx,
                                            const uint8_t *in, uint8_t *out);

/*
 * Bulk blocks.  `in == out` supported; partial overlap rejected before the
 * first write; `nblocks == 0` is a successful no-op (the context is still
 * validated).  Returns AEAD_ERR_LENGTH_LIMIT when nblocks * 8 overflows
 * size_t.
 */
AEAD_API aead_status aead_rc2_encrypt_blocks(const aead_rc2_key *ctx,
                                             const uint8_t *in, uint8_t *out,
                                             size_t nblocks);
AEAD_API aead_status aead_rc2_decrypt_blocks(const aead_rc2_key *ctx,
                                             const uint8_t *in, uint8_t *out,
                                             size_t nblocks);

/*
 * ECB over `len` bytes.  `len` must be a non-zero multiple of 8:
 * AEAD_ERR_INVALID_ARG when len == 0, AEAD_ERR_INCOMPLETE_BLOCK when
 * len % 8 != 0, AEAD_ERR_BUFFER_TOO_SMALL when out_cap < len.  Provided for
 * KAT compliance and legacy interop only; ECB is not a confidentiality mode.
 */
AEAD_API aead_status aead_rc2_ecb_encrypt(const aead_rc2_key *ctx,
                                          const uint8_t *in, size_t len,
                                          uint8_t *out, size_t out_cap);
AEAD_API aead_status aead_rc2_ecb_decrypt(const aead_rc2_key *ctx,
                                          const uint8_t *in, size_t len,
                                          uint8_t *out, size_t out_cap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_RC2_H */
