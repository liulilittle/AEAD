/*
 * aead_aria.h -- ARIA block cipher (RFC 5794), 128-bit block, 128/192/256-bit
 * keys.
 *
 * ARIA is the Korean national block cipher, standardised as KS X 1213:2004 and
 * described normatively for IETF use in RFC 5794.  It is offered in TLS through
 * the cipher suites of RFC 6209 (TLS_RSA_WITH_ARIA_128_CBC_SHA256 and
 * relatives), and it is the block cipher behind ARIA-GCM, ARIA-CCM and
 * ARIA-CMAC in PKCS #11.
 *
 * SCOPE: this header is the block primitive only.  No ARIA mode, AEAD
 * construction or key-wrap is exposed here, and ARIA is deliberately NOT part
 * of the `aead_cipher` enum: that enum is frozen, and adding ARIA to it would
 * have changed the ABI of every existing mode.  ARIA therefore carries its own
 * key context instead of reusing `aead_key`.
 *
 * SECURITY NOTE (same ruling as sm4_soft.c): the portable kernel is
 * table-driven.  It has no secret-dependent branch and no secret-dependent
 * memory index other than four 256-byte S-box tables, so a cache-timing
 * attacker who can observe cache lines learns something about the data being
 * encrypted.  That is recorded rather than glossed over; a constant-time ARIA
 * would need a bitsliced round function with its own KAT and timing evidence.
 *
 * Copyright waived (CC0-1.0).
 */

#ifndef AEAD_ARIA_H
#define AEAD_ARIA_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AEAD_ARIA_BLOCK_SIZE        16u

#define AEAD_ARIA_KEY_SIZE_128      16u
#define AEAD_ARIA_KEY_SIZE_192      24u
#define AEAD_ARIA_KEY_SIZE_256      32u
#define AEAD_ARIA_MIN_KEY_SIZE      AEAD_ARIA_KEY_SIZE_128
#define AEAD_ARIA_MAX_KEY_SIZE      AEAD_ARIA_KEY_SIZE_256

/* Rounds: 12 for a 128-bit key, 14 for 192, 16 for 256 (RFC 5794 2.2).  The
 * extra key-addition layer in the last round means rounds+1 round keys. */
#define AEAD_ARIA_MAX_ROUNDS        16u
#define AEAD_ARIA_MAX_ROUND_KEYS    17u
#define AEAD_ARIA_RK_BYTES          (AEAD_ARIA_MAX_ROUND_KEYS * AEAD_ARIA_BLOCK_SIZE)

#define AEAD_ARIA_KEY_ALIGN         16u
/*
 * Size of the struct below, INCLUDING the explicit trailing pad declared in it.
 *
 * This was a real cross-compiler ABI defect, found by building with MSVC: for
 *
 *     typedef struct { ... } __attribute__((aligned(16))) S;   <- GCC/Clang
 *     typedef struct { ... } __declspec(align(16)) S;          <- MSVC
 *
 * GCC and Clang round sizeof() up to the alignment (552 -> 560), while MSVC
 * does NOT (552 stays 552).  The same header therefore described two different
 * structs, and a context allocated by a library built with one compiler and
 * used by a caller built with the other would have been 8 bytes short -- a
 * silent buffer overrun, not a compile error.  The static assert in
 * aead_soft_internal.h is what caught it (MSVC C2118/C2148: negative array
 * bound).
 *
 * The fix is an explicit pad field so the natural size is 560 on every
 * compiler, and the alignment attribute then adds nothing anywhere.  This is
 * the only way to make sizeof() agree without compiler-specific special cases.
 */
#define AEAD_ARIA_KEY_BYTES         560u
/* 552 bytes of fields + this pad = 560 = AEAD_ARIA_KEY_ALIGN * 35. */
#define AEAD_ARIA_KEY_PAD_BYTES     8u

/*
 * Independent key context.  This is NOT an aead_key and is not interchangeable
 * with one: ARIA is not in the frozen aead_cipher enum, so it cannot share that
 * context's dispatch header.
 *
 * Layout:
 *
 *   field     size  meaning
 *   magic       4   AEAD_ARIA_KEY_MAGIC after a successful init, 0 when free
 *   rounds      1   12/14/16 after a successful init, 0 when free
 *   key_len     1   16/24/32 after a successful init, 0 when free
 *   reserved    2   zero
 *   ek        272   encryption round keys ek1..ek17 (16 bytes each)
 *   dk        272   decryption round keys dk1..dk17 (16 bytes each)
 *   ---------------------------------------------------------------
 *   tail_pad    8   explicit alignment tail pad (see AEAD_ARIA_KEY_BYTES)
 *   ---------------------------------------------------------------
 *   560 total, identical on GCC, Clang and MSVC
 *
 * Both directions are precomputed at init.  The dk recipe (RFC 5794 2.2) is
 * dk1 = ek(n+1), dk(i) = A(ek(n+1-i)), dk(n+1) = ek1; doing it once at init
 * costs one A() per round key and saves an A() per block on every decrypt.
 *
 * The round keys are public fields, not hidden behind an opaque blob, because
 * RFC 5794 Appendix A.1 publishes e1..e13 and the unit test compares them byte
 * for byte: a key schedule can be wrong in a way that a single-block KAT hides,
 * and only the published intermediate values catch that.
 *
 * A zero-initialised context is invalid, and so is a context that was never
 * passed to aead_aria_init(); both are reported as AEAD_ERR_STATE.  The struct
 * contains no pointers and may be copied with memcpy and used at the new
 * address (invariant I2 of aead_common.h).
 */
#define AEAD_ARIA_KEY_MAGIC         0xA71A2026u

typedef struct aead_aria_key {
    uint32_t magic;
    uint8_t  rounds;
    uint8_t  key_len;
    uint8_t  reserved[2];
    uint8_t  ek[AEAD_ARIA_RK_BYTES];
    uint8_t  dk[AEAD_ARIA_RK_BYTES];
    /* Explicit tail pad: GCC/Clang would add this implicitly through
     * __attribute__((aligned)), MSVC would not.  Declaring it makes sizeof()
     * identical on both (see AEAD_ARIA_KEY_BYTES). */
    uint8_t  tail_pad[AEAD_ARIA_KEY_PAD_BYTES];
} AEAD_ALIGN(AEAD_ARIA_KEY_ALIGN) aead_aria_key;

/*
 * Expand `key_len` (16, 24 or 32) bytes into both round-key directions.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, or AEAD_ERR_KEY_LEN.  On any failure the
 * context is zeroised, so a failed init never leaves a half-built schedule
 * behind.
 */
AEAD_API aead_status aead_aria_init(aead_aria_key *key,
                                    const uint8_t *key_bytes, size_t key_len);

/* Wipe the schedule.  Safe on NULL and safe to call twice. */
AEAD_API void aead_aria_clear(aead_aria_key *key);

/*
 * Encrypt/decrypt one 16-byte block.  Exact in-place (in == out) is supported;
 * partial overlap is AEAD_ERR_OVERLAP.  On error `out` is untouched.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_STATE (context not initialised),
 * AEAD_ERR_OVERLAP.
 */
AEAD_API aead_status aead_aria_encrypt_block(const aead_aria_key *key,
                                             const uint8_t *in, uint8_t *out);
AEAD_API aead_status aead_aria_decrypt_block(const aead_aria_key *key,
                                             const uint8_t *in, uint8_t *out);

/*
 * Bulk blocks.  in == out supported, partial overlap rejected before the first
 * write, nblocks == 0 is a successful no-op.  Returns AEAD_ERR_LENGTH_LIMIT
 * when nblocks * 16 overflows size_t.
 */
AEAD_API aead_status aead_aria_encrypt_blocks(const aead_aria_key *key,
                                              const uint8_t *in, uint8_t *out,
                                              size_t nblocks);
AEAD_API aead_status aead_aria_decrypt_blocks(const aead_aria_key *key,
                                              const uint8_t *in, uint8_t *out,
                                              size_t nblocks);

/*
 * ECB over `len` bytes.  `len` must be a non-zero multiple of 16:
 * AEAD_ERR_INVALID_ARG when len == 0, AEAD_ERR_INCOMPLETE_BLOCK when
 * len % 16 != 0.  `out_cap` must be >= len.  Provided for KAT compliance and
 * legacy interop only; ECB is not a confidentiality mode.
 */
AEAD_API aead_status aead_aria_ecb_encrypt(const aead_aria_key *key,
                                           const uint8_t *in, size_t len,
                                           uint8_t *out, size_t out_cap);
AEAD_API aead_status aead_aria_ecb_decrypt(const aead_aria_key *key,
                                           const uint8_t *in, size_t len,
                                           uint8_t *out, size_t out_cap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_ARIA_H */
