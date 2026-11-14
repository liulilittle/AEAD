/*
 * aead_camellia.h -- Camellia block cipher (RFC 3713), 128-bit block.
 *
 * Camellia is a 128-bit Feistel cipher with 18 rounds (128-bit key) or 24
 * rounds (192/256-bit keys), with FL/FL^-1 layers every six rounds.  It was
 * jointly designed by NTT and Mitsubishi Electric and is standardised in
 * RFC 3713, ISO/IEC 18033-3 and CRYPTREC.
 *
 * DEPLOYMENT NOTE: Camellia is not widely deployed.  It exists in TLS as a
 * small set of optional cipher suites (RFC 5932, extended by RFC 6367 for the
 * 192/256-bit and GCM/CCM suites) and in a few legacy protocols, but no
 * mainstream default configuration selects it.  This implementation exists
 * for interoperability with those suites and for known-answer-test compliance;
 * it is not a recommended default and nothing in this library selects it
 * automatically.
 *
 * INDEPENDENT KEY CONTEXT
 * Camellia does NOT reuse `aead_key`.  The `aead_cipher` enumeration is frozen
 * and has no Camellia member, and `aead_key` has no room for a 24-round
 * Camellia schedule alongside the AES/SM4 layout, so Camellia gets its own
 * context type below.  The schedule is stored as 68 bytes of key material plus
 * a small header; the struct is a plain byte blob (no pointers) so it can be
 * copied and used at the new address.
 *
 * THREAD SAFETY: a one-shot operation is read-only on its context, so one
 * context may be shared by any number of threads (same rule as aead_key).
 *
 * SIDE CHANNELS: the portable kernel is table-driven (four 256-byte S-boxes
 * derived from one shared table), so it is not constant-time against an
 * attacker who can observe cache lines.  This is the same trade-off recorded
 * for the portable SM4 path; no secret-dependent branch is taken.
 *
 * Copyright waived (CC0-1.0).
 */

#ifndef AEAD_CAMELLIA_H
#define AEAD_CAMELLIA_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_CAMELLIA_BLOCK_SIZE    16u
#define AEAD_CAMELLIA_KEY_SIZE_128  16u
#define AEAD_CAMELLIA_KEY_SIZE_192  24u
#define AEAD_CAMELLIA_KEY_SIZE_256  32u

/* Round counts: 18 for a 128-bit key, 24 for 192/256-bit keys. */
#define AEAD_CAMELLIA_ROUNDS_128    18u
#define AEAD_CAMELLIA_ROUNDS_256    24u

/*
 * Expanded schedule size.  The largest case is 24 rounds + 6 FL keys + 4
 * whitening keys = 34 64-bit subkeys = 272 bytes, plus the round count and key
 * length needed to pick the right data path.
 */
#define AEAD_CAMELLIA_RK_BYTES      272u

typedef struct aead_camellia_key {
    uint8_t  rk[AEAD_CAMELLIA_RK_BYTES]; /* 64-bit subkeys, big-endian       */
    uint8_t  rounds;                     /* 18 or 24                         */
    uint8_t  key_len;                    /* 16, 24 or 32                     */
    uint8_t  reserved[6];                /* zero                             */
} aead_camellia_key;

/*
 * Expand `key_len` (16, 24 or 32) bytes of `key` into `ctx`.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, or AEAD_ERR_KEY_LEN when key_len is not
 * one of 16/24/32.  On failure `ctx` is fully zeroised.
 */
AEAD_API aead_status aead_camellia_init(aead_camellia_key *ctx,
                                        const uint8_t *key, size_t key_len);

/* Wipe the context.  Safe on NULL and safe to call twice. */
AEAD_API void aead_camellia_clear(aead_camellia_key *ctx);

/*
 * Encrypt/decrypt one 16-byte block.  `in` and `out` may be exactly equal or
 * disjoint; partial overlap is AEAD_ERR_OVERLAP.  On error `out` is untouched.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_OVERLAP, AEAD_ERR_STATE (the
 * context was never initialised or was cleared).
 */
AEAD_API aead_status aead_camellia_encrypt_block(const aead_camellia_key *ctx,
                                                 const uint8_t *in,
                                                 uint8_t *out);
AEAD_API aead_status aead_camellia_decrypt_block(const aead_camellia_key *ctx,
                                                 const uint8_t *in,
                                                 uint8_t *out);

/*
 * Bulk blocks.  `in == out` supported, partial overlap rejected, nblocks == 0
 * is a successful no-op (the context is still validated).
 *
 * Returns AEAD_ERR_LENGTH_LIMIT when nblocks * 16 overflows size_t.
 */
AEAD_API aead_status aead_camellia_encrypt_blocks(
    const aead_camellia_key *ctx, const uint8_t *in, uint8_t *out,
    size_t nblocks);
AEAD_API aead_status aead_camellia_decrypt_blocks(
    const aead_camellia_key *ctx, const uint8_t *in, uint8_t *out,
    size_t nblocks);

/*
 * ECB over `len` bytes.  `len` must be a non-zero multiple of 16:
 * AEAD_ERR_INCOMPLETE_BLOCK when len % 16 != 0, AEAD_ERR_INVALID_ARG when
 * len == 0.  `out_cap` must be >= len.  Provided for KAT compliance and legacy
 * interop only; ECB is not a confidentiality mode.
 */
AEAD_API aead_status aead_camellia_ecb_encrypt(const aead_camellia_key *ctx,
                                               const uint8_t *in, size_t len,
                                               uint8_t *out, size_t out_cap);
AEAD_API aead_status aead_camellia_ecb_decrypt(const aead_camellia_key *ctx,
                                               const uint8_t *in, size_t len,
                                               uint8_t *out, size_t out_cap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_CAMELLIA_H */
