/*
 * aead_des.h -- DES and Triple-DES (EDE2 / EDE3) block primitives.
 *
 * DES is the 64-bit block / 56-bit effective key Feistel cipher of FIPS 46-3.
 * Triple-DES is the EDE construction of SP 800-67: three DES invocations,
 * encrypt-decrypt-encrypt, with either two independent keys (EDE2, 112-bit
 * effective) or three (EDE3, 168-bit effective).
 *
 * SECURITY: 56-bit DES is broken by exhaustive search and 112-bit two-key
 * 3DES is below the 2^112 boundary that current guidance treats as the
 * minimum (SP 800-131A restricts 3DES to legacy use; NIST has withdrawn it
 * for new data).  This implementation exists ONLY so that legacy TLS/SSL
 * cipher suites (DES-CBC-SHA, DES-CBC3-SHA, and the export suites) and NIST
 * KAT compliance can be served from this library.  It must not be selected
 * for new confidential data, and it is not wired into aead_key or the
 * aead_cipher enum, which are frozen for the 1.x ABI.
 *
 * KEY CONTEXT: like aead_seed_key and unlike aead_key, DES has its own
 * self-describing contexts.  aead_key is laid out for the AES schedule and
 * its header carries an aead_cipher tag that has no DES member, so reusing it
 * would mean either widening a frozen enum or stashing an untagged schedule
 * in a blob documented as AES.  Each context holds the expanded 16-round
 * schedule (not the raw key), is freely copyable, contains no pointer, and
 * may be shared read-only between threads once init has returned.
 *
 * KEY ORDER (important): for `key` = K1 || K2 || K3 the EDE3 ciphertext is
 *
 *     C = E_{K3}( D_{K2}( E_{K1}(P) ) )
 *
 * which is the NIST CAVP and OpenSSL convention (EVP_des_ede3_ecb with the
 * 24-byte key in that order).  Equivalently K1 is the innermost key.  EDE2
 * is EDE3 with K3 = K1, so
 *
 *     C = E_{K1}( D_{K2}( E_{K1}(P) ) )
 *
 * and aead_des_ede3_* with key K1||K2||K1 is bit-identical to
 * aead_des_ede2_* with key K1||K2.
 *
 * This header is additive: it changes no frozen 1.x declaration.  It is not
 * pulled in by the frozen umbrella aead.h; include it explicitly.
 *
 * Copyright waived (CC0-1.0).
 */

#ifndef AEAD_DES_H
#define AEAD_DES_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_DES_BLOCK_SIZE         8u
#define AEAD_DES_KEY_SIZE           8u
#define AEAD_DES_EDE2_KEY_SIZE      16u
#define AEAD_DES_EDE3_KEY_SIZE      24u
#define AEAD_DES_ROUNDS             16u

/* Round keys are 48-bit subkeys held in one uint64_t each. */
#define AEAD_DES_RK_WORDS           16u

/*
 * Expanded key.  `magic` distinguishes an initialised context from a zeroed
 * or uninitialised one.  The struct is copyable and holds no pointers; do not
 * inspect `rk` directly, it is an implementation detail.
 */
typedef struct aead_des_key {
    uint32_t magic;
    uint32_t reserved;
    uint64_t rk[AEAD_DES_RK_WORDS];
} aead_des_key;

/* Two-key 3DES: rk1 is K1 (and K3), rk2 is K2. */
typedef struct aead_des_ede2_key {
    uint32_t magic;
    uint32_t reserved;
    uint64_t rk1[AEAD_DES_RK_WORDS];
    uint64_t rk2[AEAD_DES_RK_WORDS];
} aead_des_ede2_key;

/* Three-key 3DES: rk1/rk2/rk3 are K1/K2/K3 in key-material order. */
typedef struct aead_des_ede3_key {
    uint32_t magic;
    uint32_t reserved;
    uint64_t rk1[AEAD_DES_RK_WORDS];
    uint64_t rk2[AEAD_DES_RK_WORDS];
    uint64_t rk3[AEAD_DES_RK_WORDS];
} aead_des_ede3_key;

/*
 * Expand a key.  `key_len` must equal the context's key size
 * (AEAD_DES_KEY_SIZE / _EDE2_ / _EDE3_); any other value is AEAD_ERR_KEY_LEN
 * and the context is fully zeroised, so a later block call reports
 * AEAD_ERR_CTX_CORRUPT rather than using a half-built schedule.
 *
 * WEAK KEYS ARE NOT REJECTED.  DES has four weak keys (E is an involution) and
 * twelve semi-weak pairs (E_K1 == D_K2); 3DES degenerates to single DES when
 * K1 == K2 == K3.  FIPS 46-3 does not forbid them, OpenSSL does not reject
 * them by default, and rejecting them here would silently change ciphertext
 * compatibility with every legacy peer.  Detecting them is the caller's job
 * (invariant I10 in aead_common.h).
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, or AEAD_ERR_KEY_LEN.
 */
AEAD_API aead_status aead_des_init(aead_des_key *ctx, const uint8_t *key,
                                   size_t key_len);
AEAD_API aead_status aead_des_ede2_init(aead_des_ede2_key *ctx,
                                        const uint8_t *key, size_t key_len);
AEAD_API aead_status aead_des_ede3_init(aead_des_ede3_key *ctx,
                                        const uint8_t *key, size_t key_len);

/* Wipe the schedule.  Safe on NULL, safe twice, safe on a zeroed context. */
AEAD_API void aead_des_clear(aead_des_key *ctx);
AEAD_API void aead_des_ede2_clear(aead_des_ede2_key *ctx);
AEAD_API void aead_des_ede3_clear(aead_des_ede3_key *ctx);

/*
 * Encrypt/decrypt one 8-byte block.  `in == out` is supported; partial
 * overlap is AEAD_ERR_OVERLAP and leaves `out` untouched, as does every other
 * error.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_CTX_CORRUPT (ctx was never
 * initialised or was cleared), AEAD_ERR_OVERLAP.
 */
AEAD_API aead_status aead_des_encrypt_block(const aead_des_key *ctx,
                                            const uint8_t *in, uint8_t *out);
AEAD_API aead_status aead_des_decrypt_block(const aead_des_key *ctx,
                                            const uint8_t *in, uint8_t *out);

AEAD_API aead_status aead_des_ede2_encrypt_block(const aead_des_ede2_key *ctx,
                                                 const uint8_t *in,
                                                 uint8_t *out);
AEAD_API aead_status aead_des_ede2_decrypt_block(const aead_des_ede2_key *ctx,
                                                 const uint8_t *in,
                                                 uint8_t *out);

AEAD_API aead_status aead_des_ede3_encrypt_block(const aead_des_ede3_key *ctx,
                                                 const uint8_t *in,
                                                 uint8_t *out);
AEAD_API aead_status aead_des_ede3_decrypt_block(const aead_des_ede3_key *ctx,
                                                 const uint8_t *in,
                                                 uint8_t *out);

/*
 * Bulk blocks (EDE3).  `in == out` supported, partial overlap rejected before
 * the first write, `nblocks == 0` is a successful no-op that still validates
 * the context.  AEAD_ERR_LENGTH_LIMIT when nblocks * 8 overflows size_t.
 */
AEAD_API aead_status aead_des_ede3_encrypt_blocks(
    const aead_des_ede3_key *ctx, const uint8_t *in, uint8_t *out,
    size_t nblocks);
AEAD_API aead_status aead_des_ede3_decrypt_blocks(
    const aead_des_ede3_key *ctx, const uint8_t *in, uint8_t *out,
    size_t nblocks);

/*
 * ECB over `len` bytes.  `len` must be a non-zero multiple of 8:
 * AEAD_ERR_INVALID_ARG when len == 0, AEAD_ERR_INCOMPLETE_BLOCK when
 * len % 8 != 0, AEAD_ERR_BUFFER_TOO_SMALL when out_cap < len.
 *
 * ECB is deterministic and leaks block equality; it exists for KAT compliance
 * and legacy interop only, never for new confidential data.
 */
AEAD_API aead_status aead_des_ede3_ecb_encrypt(const aead_des_ede3_key *ctx,
                                               const uint8_t *in, size_t len,
                                               uint8_t *out, size_t out_cap);
AEAD_API aead_status aead_des_ede3_ecb_decrypt(const aead_des_ede3_key *ctx,
                                               const uint8_t *in, size_t len,
                                               uint8_t *out, size_t out_cap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_DES_H */
