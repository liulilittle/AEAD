/*
 * aead_aes.h -- merged contract: AES-128/192/256 block primitives.
 *
 * The schedule lives in aead_key (aead_common.h), so one aead_key_init() serves
 * every AES mode and every AES-based AEAD.  Functions here are pure block
 * operations; modes are in aead_modes.h and AEAD constructions in aead_aead.h.
 *
 * KEY REQUIREMENT: `key` must have been initialised with AEAD_CIPHER_AES_128,
 * _192 or _256.  Any other cipher yields AEAD_ERR_STATE.
 */

#ifndef AEAD_AES_H
#define AEAD_AES_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_AES_BLOCK_SIZE         16u
#define AEAD_AES_MAX_ROUNDS         14u
#define AEAD_AES_MAX_ROUND_KEYS     15u

/*
 * Encrypt/decrypt one 16-byte block.  `in` and `out` may be exactly equal or
 * disjoint; partial overlap is AEAD_ERR_OVERLAP.  On error `out` is untouched.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_OVERLAP, AEAD_ERR_STATE,
 * AEAD_ERR_CTX_CORRUPT, AEAD_ERR_ABI_MISMATCH, AEAD_ERR_BACKEND_UNAVAILABLE.
 */
AEAD_API aead_status aead_aes_encrypt_block(const aead_key *key,
                                            const uint8_t *in, uint8_t *out);
AEAD_API aead_status aead_aes_decrypt_block(const aead_key *key,
                                            const uint8_t *in, uint8_t *out);

/*
 * Bulk blocks.  This is the parallel entry point: AVX2/VAES/AVX-512 and ARM CE
 * process several blocks per iteration here.  `in == out` supported, partial
 * overlap rejected, nblocks == 0 is a successful no-op.
 *
 * Returns AEAD_ERR_LENGTH_LIMIT when nblocks * 16 overflows size_t.
 */
AEAD_API aead_status aead_aes_encrypt_blocks(const aead_key *key,
                                             const uint8_t *in, uint8_t *out,
                                             size_t nblocks);
AEAD_API aead_status aead_aes_decrypt_blocks(const aead_key *key,
                                             const uint8_t *in, uint8_t *out,
                                             size_t nblocks);

/*
 * ECB over `len` bytes.  `len` must be a non-zero multiple of 16:
 * AEAD_ERR_INCOMPLETE_BLOCK when len % 16 != 0, AEAD_ERR_INVALID_ARG when
 * len == 0.  `out_cap` must be >= len.  Provided for KAT compliance and legacy
 * interop only; ECB is not a confidentiality mode.
 */
AEAD_API aead_status aead_aes_ecb_encrypt(const aead_key *key,
                                          const uint8_t *in, size_t len,
                                          uint8_t *out, size_t out_cap);
AEAD_API aead_status aead_aes_ecb_decrypt(const aead_key *key,
                                          const uint8_t *in, size_t len,
                                          uint8_t *out, size_t out_cap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_AES_H */
