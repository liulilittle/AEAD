/*
 * aead_sm4.h -- merged contract: SM4 block primitives (GB/T 32907-2016).
 *
 * SM4 is a 128-bit block cipher with a 128-bit key and 32 rounds.  The schedule
 * lives in aead_key, so one aead_key_init() serves every SM4 mode and both SM4
 * AEAD constructions.
 *
 * KEY REQUIREMENT: `key` must have been initialised with AEAD_CIPHER_SM4.
 * Any other cipher yields AEAD_ERR_STATE.
 */

#ifndef AEAD_SM4_H
#define AEAD_SM4_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_SM4_BLOCK_SIZE         16u
#define AEAD_SM4_ROUNDS             32u
#define AEAD_SM4_KEY_SIZE           16u

/* Encrypt/decrypt one 16-byte block.  in-place supported; partial overlap is
 * AEAD_ERR_OVERLAP.  On error `out` is untouched. */
AEAD_API aead_status aead_sm4_encrypt_block(const aead_key *key,
                                            const uint8_t *in, uint8_t *out);
AEAD_API aead_status aead_sm4_decrypt_block(const aead_key *key,
                                            const uint8_t *in, uint8_t *out);

/* Bulk blocks; in-place supported, partial overlap rejected, 0 is a no-op. */
AEAD_API aead_status aead_sm4_encrypt_blocks(const aead_key *key,
                                             const uint8_t *in, uint8_t *out,
                                             size_t nblocks);
AEAD_API aead_status aead_sm4_decrypt_blocks(const aead_key *key,
                                             const uint8_t *in, uint8_t *out,
                                             size_t nblocks);

/* ECB over `len` bytes; len must be a non-zero multiple of 16.  KAT only. */
AEAD_API aead_status aead_sm4_ecb_encrypt(const aead_key *key,
                                          const uint8_t *in, size_t len,
                                          uint8_t *out, size_t out_cap);
AEAD_API aead_status aead_sm4_ecb_decrypt(const aead_key *key,
                                          const uint8_t *in, size_t len,
                                          uint8_t *out, size_t out_cap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_SM4_H */
