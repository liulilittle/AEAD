/*
 * aead_idea.h -- IDEA block cipher, 64-bit block, 128-bit key.
 *
 * IDEA (International Data Encryption Algorithm) is the Lai-Massey cipher
 * designed by Xuejia Lai and James Massey (ETH Zurich, 1991).  It has eight
 * rounds plus a final output transformation, with 52 16-bit subkeys derived
 * from the 128-bit key by 25-bit rotations.  The round arithmetic mixes
 * addition modulo 2^16, XOR, and multiplication modulo 2^16 + 1 (65537),
 * where the all-zero 16-bit word represents 65536.
 *
 * STANDARDS NOTE: the TLS/legacy use case is TLS_RSA_WITH_IDEA_CBC_SHA
 * (0x0007), and RFC 3058 profiles IDEA for CMS/S-MIME.  RFC 3058 does NOT
 * contain the algorithm definition, the decryption key schedule, or test
 * vectors -- it only wraps the primitive.  The primitive here therefore
 * follows the Lai-Massey definition as reproduced in ISO/IEC 18033-3 and the
 * original ETH reference implementation; the KATs are the published
 * ISO/IEC sample and NESSIE vectors, not anything in RFC 3058.
 *
 * DEPLOYMENT NOTE: IDEA is obsolete and patented historically (Ascom).
 * This implementation exists for interoperability with legacy TLS suites
 * and for known-answer-test compliance.  Nothing selects it automatically,
 * no mode or AEAD construction is built on it here, and it must not be used
 * for new confidential data.
 *
 * INDEPENDENT KEY CONTEXT
 * IDEA does NOT reuse `aead_key`: the `aead_cipher` enumeration is frozen and
 * has no IDEA member.  The context below holds both directions of the
 * expanded schedule (52 + 52 16-bit words), so decryption does not redo the
 * multiplicative inverses per block.  It is a plain copyable blob with no
 * pointers.
 *
 * THREAD SAFETY: a one-shot operation is read-only on its context, so one
 * context may be shared by any number of threads (same rule as aead_key).
 *
 * SIDE CHANNELS: the cipher uses no S-box and no table lookup at all; every
 * operation is arithmetic on 16-bit words.  The only variable-time operation
 * is the modular inverse in the key schedule, which runs over key material
 * once per aead_idea_init() and is not data-dependent.  The block function
 * is straight-line C with no secret-dependent branch (the compiler may
 * still emit a variable-latency multiply, which is why this remains the
 * portable fallback rather than a timing-hardened claim).
 *
 * Copyright waived (CC0-1.0).
 */

#ifndef AEAD_IDEA_H
#define AEAD_IDEA_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_IDEA_BLOCK_SIZE        8u
#define AEAD_IDEA_KEY_SIZE          16u

#define AEAD_IDEA_ROUNDS            8u
#define AEAD_IDEA_SUBKEYS           52u
#define AEAD_IDEA_RK_BYTES          (AEAD_IDEA_SUBKEYS * 2u * 2u)

/*
 * Context size: 4 magic + 1 rounds + 1 key_len + 2 reserved +
 * 52 * 2 encryption subkeys + 52 * 2 decryption subkeys = 216.
 *
 * Layout:
 *
 *   field        size  meaning
 *   magic           4  AEAD_IDEA_KEY_MAGIC after a successful init
 *   rounds          1  AEAD_IDEA_ROUNDS
 *   key_len         1  AEAD_IDEA_KEY_SIZE
 *   reserved        2  zero
 *   ek            104  encryption subkeys K1..K52, host order
 *   dk            104  decryption subkeys U1..U52, host order
 *
 * The decryption schedule is derived at init from the encryption schedule:
 * U1 = K49^-1, U2 = -K50, U3 = -K51, U4 = K52^-1, then per reverse round the
 * transformed input keys and the untouched MA keys, ending with
 * U49..U52 = K1^-1, -K2, -K3, K4^-1.  Doing it once avoids 52 modular
 * inverses per block.
 *
 * A zero-initialised context is invalid, and so is one that was never passed
 * to aead_idea_init(); both report AEAD_ERR_STATE.  The struct contains no
 * pointers and may be copied with memcpy and used at the new address
 * (invariant I2 of aead_common.h).
 */
#define AEAD_IDEA_KEY_MAGIC         0x49444541u  /* "IDEA" */
#define AEAD_IDEA_KEY_BYTES         216u

typedef struct aead_idea_key {
    uint32_t magic;
    uint8_t  rounds;
    uint8_t  key_len;
    uint8_t  reserved[2];
    uint16_t ek[AEAD_IDEA_SUBKEYS];
    uint16_t dk[AEAD_IDEA_SUBKEYS];
} aead_idea_key;

/*
 * Expand a 16-byte key into both round-key directions.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, or AEAD_ERR_KEY_LEN when key_len is
 * not 16.  On any failure the context is zeroised, so a failed init never
 * leaves a usable half-built schedule.
 */
AEAD_API aead_status aead_idea_init(aead_idea_key *ctx, const uint8_t *key,
                                    size_t key_len);

/* Wipe both schedules.  Safe on NULL and safe to call twice. */
AEAD_API void aead_idea_clear(aead_idea_key *ctx);

/*
 * Encrypt/decrypt one 8-byte block.  `in == out` is supported; partial
 * overlap is AEAD_ERR_OVERLAP.  On error `out` is untouched.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_STATE (context not
 * initialised), AEAD_ERR_OVERLAP.
 */
AEAD_API aead_status aead_idea_encrypt_block(const aead_idea_key *ctx,
                                             const uint8_t *in, uint8_t *out);
AEAD_API aead_status aead_idea_decrypt_block(const aead_idea_key *ctx,
                                             const uint8_t *in, uint8_t *out);

/*
 * Bulk blocks.  `in == out` supported; partial overlap rejected before the
 * first write; `nblocks == 0` is a successful no-op (the context is still
 * validated).  Returns AEAD_ERR_LENGTH_LIMIT when nblocks * 8 overflows
 * size_t.
 */
AEAD_API aead_status aead_idea_encrypt_blocks(const aead_idea_key *ctx,
                                              const uint8_t *in, uint8_t *out,
                                              size_t nblocks);
AEAD_API aead_status aead_idea_decrypt_blocks(const aead_idea_key *ctx,
                                              const uint8_t *in, uint8_t *out,
                                              size_t nblocks);

/*
 * ECB over `len` bytes.  `len` must be a non-zero multiple of 8:
 * AEAD_ERR_INVALID_ARG when len == 0, AEAD_ERR_INCOMPLETE_BLOCK when
 * len % 8 != 0, AEAD_ERR_BUFFER_TOO_SMALL when out_cap < len.  Provided for
 * KAT compliance and legacy interop only; ECB is not a confidentiality mode.
 */
AEAD_API aead_status aead_idea_ecb_encrypt(const aead_idea_key *ctx,
                                           const uint8_t *in, size_t len,
                                           uint8_t *out, size_t out_cap);
AEAD_API aead_status aead_idea_ecb_decrypt(const aead_idea_key *ctx,
                                           const uint8_t *in, size_t len,
                                           uint8_t *out, size_t out_cap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_IDEA_H */
