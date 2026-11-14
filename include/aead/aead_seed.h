/*
 * aead_seed.h -- SEED block cipher (RFC 4269 / KISA TTAS.KO-12.0004).
 *
 * SEED is the 128-bit block / 128-bit key block cipher that is the national
 * standard of the Republic of Korea.  It has a 16-round Feistel structure and
 * a round function built from two 8x8 S-boxes.  RFC 4162 defines the TLS
 * cipher suites that use it (SEED-SHA, ECDHE-SHA etc.); RFC 4269 is the
 * algorithm specification, and TTAS.KO-12.0004 is the original Korean
 * standard it documents.
 *
 * KEY CONTEXT: unlike AES/SM4, SEED does NOT use aead_key.  aead_key is
 * sized and laid out for the AES schedule and the per-key mode constants of
 * aead_modes.h, and its header carries an aead_cipher tag that has no SEED
 * member (the aead_cipher enum is frozen for the 1.x ABI).  Reusing it would
 * mean either widening a frozen enum or stashing an untagged schedule in a
 * blob whose documented interpretation is AES.  aead_seed_key is therefore a
 * separate, self-describing context.  It holds only the 16 round keys, is
 * freely copyable, and may be shared read-only between threads once
 * aead_seed_init() has returned.
 *
 * This header is additive: it changes no frozen 1.x declaration.
 *
 * Copyright waived (CC0-1.0).
 */

#ifndef AEAD_SEED_H
#define AEAD_SEED_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_SEED_BLOCK_SIZE        16u
#define AEAD_SEED_KEY_SIZE          16u
#define AEAD_SEED_ROUNDS            16u

/* Round keys: 16 rounds x two 32-bit subkeys (Ki0, Ki1). */
#define AEAD_SEED_ROUND_KEYS        32u
#define AEAD_SEED_RK_BYTES          128u

/*
 * Expanded key.  `magic` distinguishes an initialised context from a zeroed or
 * uninitialised one; `rk` is the schedule in host order (Ki0, Ki1, Ki0, ...),
 * which is never serialised, so host order is the right choice.
 *
 * The struct is copyable and contains no pointers.  Do not inspect `rk`
 * directly; it is an implementation detail and may change layout.
 */
typedef struct aead_seed_key {
    uint32_t magic;
    uint32_t rk[AEAD_SEED_ROUND_KEYS];
} aead_seed_key;

/*
 * Expand a 16-byte key.  `key_len` must be AEAD_SEED_KEY_SIZE; any other
 * value is AEAD_ERR_KEY_LEN (there is no SEED-192/256).
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, or AEAD_ERR_KEY_LEN.  On failure the
 * context is fully zeroised, so a later block call reports AEAD_ERR_CTX_CORRUPT
 * rather than using a half-built schedule.
 */
AEAD_API aead_status aead_seed_init(aead_seed_key *ctx, const uint8_t *key,
                                    size_t key_len);

/* Wipe the schedule.  Safe on NULL, safe twice, safe on a zeroed context. */
AEAD_API void aead_seed_clear(aead_seed_key *ctx);

/*
 * Encrypt/decrypt one 16-byte block.  `in == out` is supported; partial
 * overlap is AEAD_ERR_OVERLAP and leaves `out` untouched, as does every other
 * error.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR (any NULL pointer argument, including
 * `ctx` -- the same code AES and SM4 return), AEAD_ERR_CTX_CORRUPT (`ctx` is
 * non-NULL but was never initialised or was cleared), AEAD_ERR_OVERLAP.
 */
AEAD_API aead_status aead_seed_encrypt_block(const aead_seed_key *ctx,
                                             const uint8_t *in, uint8_t *out);
AEAD_API aead_status aead_seed_decrypt_block(const aead_seed_key *ctx,
                                             const uint8_t *in, uint8_t *out);

/*
 * Bulk blocks.  `in == out` supported, partial overlap rejected before the
 * first write, `nblocks == 0` is a successful no-op that still validates the
 * context (NULL `ctx` is AEAD_ERR_NULL_PTR, an uninitialised one is
 * AEAD_ERR_CTX_CORRUPT) and needs no buffers.
 * AEAD_ERR_LENGTH_LIMIT when nblocks * 16 overflows size_t.
 */
AEAD_API aead_status aead_seed_encrypt_blocks(const aead_seed_key *ctx,
                                              const uint8_t *in, uint8_t *out,
                                              size_t nblocks);
AEAD_API aead_status aead_seed_decrypt_blocks(const aead_seed_key *ctx,
                                              const uint8_t *in, uint8_t *out,
                                              size_t nblocks);

/*
 * ECB over `len` bytes.  `len` must be a non-zero multiple of 16:
 * AEAD_ERR_INVALID_ARG when len == 0, AEAD_ERR_INCOMPLETE_BLOCK when
 * len % 16 != 0, AEAD_ERR_BUFFER_TOO_SMALL when out_cap < len.
 *
 * ECB is deterministic and leaks block equality; it exists for KAT
 * compliance and legacy interop only, never for new confidential data.
 */
AEAD_API aead_status aead_seed_ecb_encrypt(const aead_seed_key *ctx,
                                           const uint8_t *in, size_t len,
                                           uint8_t *out, size_t out_cap);
AEAD_API aead_status aead_seed_ecb_decrypt(const aead_seed_key *ctx,
                                           const uint8_t *in, size_t len,
                                           uint8_t *out, size_t out_cap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_SEED_H */
