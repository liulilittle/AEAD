/*
 * aead_modes.h -- merged contract: block modes, XTS, CMAC, GHASH, POLYVAL.
 *
 * Covers, for AES-128/192/256 and SM4: ECB, CBC, CFB128, OFB, CTR, XTS, plus
 * CMAC, GHASH and POLYVAL.
 *
 * MERGED DECISIONS
 *   - One streaming context serves ECB/CBC/CFB128/OFB/CTR for any 128-bit
 *     cipher (Plan A's model): the mode and direction are latched at init, so
 *     generic code selects a mode as data.
 *   - Direction-carrying names are ALSO provided (Plan B's argument): a
 *     transposed aead_dir enum compiles silently, a name cannot be transposed.
 *     The enum form is kept for the runtime-dispatched path.
 *   - `out_cap` on every output-writing function (Plan A), which turns a
 *     caller buffer-size mismatch into AEAD_ERR_BUFFER_TOO_SMALL instead of an
 *     overflow.
 *   - No implicit padding: ECB/CBC without AEAD_FLAG_NO_PADDING use PKCS#7,
 *     and the padding oracle is avoided by returning AEAD_ERR_AUTH_FAILED with
 *     a constant-time check.  With the flag, a residual block is
 *     AEAD_ERR_INCOMPLETE_BLOCK.
 *   - XTS takes a 128-bit data-unit index only.  The opaque 16-byte tweak path
 *     is gone (audit finding C26): a caller-supplied tweak invites reuse across
 *     data units, which leaks plaintext equality between sectors.
 */

#ifndef AEAD_MODES_H
#define AEAD_MODES_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Streaming context: ECB / CBC / CFB128 / OFB / CTR                  */
/* ------------------------------------------------------------------ */

/*
 * Layout, 1472 bytes, align 64:
 *   header                    16
 *   embedded aead_key       1408
 *   IV / feedback register    16
 *   partial-block buffer      16
 *   byte counter               8
 *   position / flags           8
 *   pad                        0
 *
 * The key is COPIED into the context at init, so the caller may clear the
 * source aead_key immediately.  Copying rather than referencing is what lets
 * the library wipe a key while a stream is in flight, and what keeps a context
 * pointer-free (invariant I2).
 */
#define AEAD_STREAM_CTX_BYTES       448u
#define AEAD_STREAM_CTX_ALIGN       64u

typedef struct aead_stream_ctx {
    AEAD_ALIGN(AEAD_STREAM_CTX_ALIGN) uint8_t opaque[AEAD_STREAM_CTX_BYTES];
} aead_stream_ctx;

/*
 * Initialise a streaming operation.
 *
 *   ctx     caller storage, >= AEAD_STREAM_CTX_BYTES, aligned to
 *           AEAD_STREAM_CTX_ALIGN.  Contents on entry are ignored.
 *   key     initialised aead_key; its schedule is copied.
 *   mode    AEAD_MODE_ECB, _CBC, _CFB128, _OFB or _CTR.  Anything else is
 *           AEAD_ERR_NOT_SUPPORTED (use aead_aead.h for AEAD modes).
 *   dir     AEAD_ENCRYPT or AEAD_DECRYPT.  CFB/OFB/CTR are byte-identical in
 *           both directions; the parameter exists for uniformity and is
 *           validated.
 *   iv      NULL only when iv_len == 0.  Required: 0 for ECB, 16 for
 *           CBC/CFB128/OFB/CTR.  For ECB, a non-NULL iv or non-zero iv_len is
 *           AEAD_ERR_INVALID_ARG (a silent ignore would hide a caller bug).
 *   flags   AEAD_FLAG_NO_PADDING / AEAD_FLAG_CTR_LOW32; unknown bits are
 *           AEAD_ERR_INVALID_ARG.  Latched, never changeable afterwards.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_NOT_SUPPORTED,
 * AEAD_ERR_INVALID_ARG, AEAD_ERR_NONCE_LEN, AEAD_ERR_KEY_LEN, AEAD_ERR_STATE,
 * AEAD_ERR_BACKEND_UNAVAILABLE.  On error the context is zeroised.
 */
AEAD_API aead_status aead_stream_init(aead_stream_ctx *ctx,
                                      const aead_key *key,
                                      aead_mode mode,
                                      aead_dir dir,
                                      const uint8_t *iv, size_t iv_len,
                                      uint32_t flags);

/* Direction-carrying forms of aead_stream_init().  RECOMMENDED. */
AEAD_API aead_status aead_stream_init_encrypt(aead_stream_ctx *ctx,
                                              const aead_key *key,
                                              aead_mode mode,
                                              const uint8_t *iv, size_t iv_len,
                                              uint32_t flags);
AEAD_API aead_status aead_stream_init_decrypt(aead_stream_ctx *ctx,
                                              const aead_key *key,
                                              aead_mode mode,
                                              const uint8_t *iv, size_t iv_len,
                                              uint32_t flags);

/*
 * Process `len` bytes.  Any fragment length including 0 and non-multiples of
 * 16.  `*out_len` is always <= len; it is len except for padded ECB/CBC, which
 * may hold back up to 15 bytes, and XTS, which holds back up to 32.
 *
 *   out_cap must be >= len.  out_cap < len is AEAD_ERR_BUFFER_TOO_SMALL with
 *   nothing written.
 *   `in` and `out` may be NULL only when len == 0.  `out_len` must not be NULL.
 *   in == out is supported.  Partial overlap is AEAD_ERR_OVERLAP.
 *
 * update(len == 0) is a pure no-op: it validates, sets *out_len = 0, and does
 * NOT advance the phase (invariant I7, shared defect S2).
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_BUFFER_TOO_SMALL,
 * AEAD_ERR_OVERLAP, AEAD_ERR_STATE, AEAD_ERR_COUNTER_EXHAUSTED,
 * AEAD_ERR_LENGTH_LIMIT.
 *
 * Error effects: NULL_PTR, BUFFER_TOO_SMALL and OVERLAP leave the context
 * usable, so the call may be retried.  STATE, COUNTER_EXHAUSTED and
 * LENGTH_LIMIT leave it in the failed state: every later call returns
 * AEAD_ERR_STATE until it is cleared.  Counter exhaustion is detected before
 * the first byte is written, so `out` is untouched on every error.
 */
AEAD_API aead_status aead_stream_update(aead_stream_ctx *ctx,
                                        const uint8_t *in, size_t len,
                                        uint8_t *out, size_t out_cap,
                                        size_t *out_len);

/*
 * Finish the operation.  Writes 0..16 trailing bytes into `out`.
 *
 * With PKCS#7 (ECB/CBC, no AEAD_FLAG_NO_PADDING):
 *   encrypt  writes 1..16 padding bytes; never fails for a valid context
 *   decrypt  validates the pad in constant time; a bad pad returns
 *            AEAD_ERR_AUTH_FAILED and zeroises both `out` and the context
 * With AEAD_FLAG_NO_PADDING, or for CFB/OFB/CTR:
 *   a non-zero residual returns AEAD_ERR_INCOMPLETE_BLOCK
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_BUFFER_TOO_SMALL,
 * AEAD_ERR_STATE, AEAD_ERR_INCOMPLETE_BLOCK, AEAD_ERR_AUTH_FAILED.
 */
AEAD_API aead_status aead_stream_final(aead_stream_ctx *ctx,
                                       uint8_t *out, size_t out_cap,
                                       size_t *out_len);

/* Wipe the context, including the embedded schedule.  Safe on NULL, twice, and
 * on a zeroed context. */
AEAD_API void aead_stream_clear(aead_stream_ctx *ctx);

/* Mode latched at init; AEAD_MODE_NONE for an uninitialised context. */
AEAD_API aead_mode aead_stream_mode(const aead_stream_ctx *ctx);

/* Bytes of keystream left before the CTR counter wraps.
 * CTR: the exact remaining byte count.  Non-CTR: AEAD_CTR_REMAINING_UNLIMITED.
 * Invalid context: 0, distinguishable because aead_stream_mode() returns
 * AEAD_MODE_NONE. */
#define AEAD_CTR_REMAINING_UNLIMITED (~(uint64_t)0)
AEAD_API uint64_t aead_ctr_remaining(const aead_stream_ctx *ctx);

/* ------------------------------------------------------------------ */
/* One-shot mode wrappers (identical signature family)                 */
/* ------------------------------------------------------------------ */

/*
 * Every one-shot mode function has
 *     (const aead_key *key, const uint8_t *iv, size_t iv_len,
 *      const uint8_t *in, size_t len,
 *      uint8_t *out, size_t out_cap, size_t *out_len)
 * so aead_mode_fn can hold any of them.
 *
 * `out_cap` must be >= len + (padded ? 16 : 0).  `out_len` receives the exact
 * number of bytes written.  `*out_len` is only meaningful on AEAD_OK.
 */
typedef aead_status (*aead_mode_fn)(const aead_key *key,
                                    const uint8_t *iv, size_t iv_len,
                                    const uint8_t *in, size_t len,
                                    uint8_t *out, size_t out_cap,
                                    size_t *out_len);

AEAD_API aead_status aead_ecb_encrypt(const aead_key *key,
                                      const uint8_t *iv, size_t iv_len,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap,
                                      size_t *out_len);
AEAD_API aead_status aead_ecb_decrypt(const aead_key *key,
                                      const uint8_t *iv, size_t iv_len,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap,
                                      size_t *out_len);
AEAD_API aead_status aead_cbc_encrypt(const aead_key *key,
                                      const uint8_t *iv, size_t iv_len,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap,
                                      size_t *out_len);
AEAD_API aead_status aead_cbc_decrypt(const aead_key *key,
                                      const uint8_t *iv, size_t iv_len,
                                      const uint8_t *in, size_t len,
                                      uint8_t *out, size_t out_cap,
                                      size_t *out_len);
AEAD_API aead_status aead_cfb128_encrypt(const aead_key *key,
                                         const uint8_t *iv, size_t iv_len,
                                         const uint8_t *in, size_t len,
                                         uint8_t *out, size_t out_cap,
                                         size_t *out_len);
AEAD_API aead_status aead_cfb128_decrypt(const aead_key *key,
                                         const uint8_t *iv, size_t iv_len,
                                         const uint8_t *in, size_t len,
                                         uint8_t *out, size_t out_cap,
                                         size_t *out_len);
AEAD_API aead_status aead_ofb_crypt(const aead_key *key,
                                    const uint8_t *iv, size_t iv_len,
                                    const uint8_t *in, size_t len,
                                    uint8_t *out, size_t out_cap,
                                    size_t *out_len);
AEAD_API aead_status aead_ctr_crypt(const aead_key *key,
                                    const uint8_t *iv, size_t iv_len,
                                    const uint8_t *in, size_t len,
                                    uint8_t *out, size_t out_cap,
                                    size_t *out_len);

/*
 * Generic dispatcher with the same shape plus mode and flags.  Returns
 * AEAD_ERR_NOT_SUPPORTED for AEAD_MODE_XTS (use the XTS API) and for AEAD
 * modes (use aead_aead.h).
 */
AEAD_API aead_status aead_mode_oneshot(aead_mode mode, aead_dir dir,
                                       const aead_key *key,
                                       const uint8_t *iv, size_t iv_len,
                                       const uint8_t *in, size_t len,
                                       uint8_t *out, size_t out_cap,
                                       size_t *out_len,
                                       uint32_t flags);

/* ------------------------------------------------------------------ */
/* XTS (IEEE 1619-2007, with ciphertext stealing)                      */
/* ------------------------------------------------------------------ */

/*
 * *** XTS PROVIDES NO AUTHENTICATION. ***
 * A modified ciphertext decrypts to modified plaintext with NO error.  Do not
 * use XTS where integrity matters; use an AEAD.  This warning is here, in the
 * header a caller reads, because its absence in Plan A was a security-relevant
 * omission (audit finding C25).
 *
 * Layout, 2752 bytes, align 64:
 *   header                    16
 *   key1 schedule           1408
 *   key2 schedule           1408
 *   tweak (T)                 16
 *   hold-back buffer (2 blk)  32
 *   unit length                8
 *   bytes processed            8
 *   position / flags           8
 *   pad                       48
 */
#define AEAD_XTS_CTX_BYTES          896u
#define AEAD_XTS_CTX_ALIGN          64u
#define AEAD_XTS_MIN_BYTES          16u
#define AEAD_XTS_MAX_BYTES          (16u * 1024u * 1024u)   /* 16 MiB */

typedef struct aead_xts_ctx {
    AEAD_ALIGN(AEAD_XTS_CTX_ALIGN) uint8_t opaque[AEAD_XTS_CTX_BYTES];
} aead_xts_ctx;

/*
 * Initialise a data-unit stream.
 *
 *   key1, key2  two independent initialised aead_key contexts for the same
 *               128-bit cipher.  Identical schedules are rejected with
 *               AEAD_ERR_INVALID_ARG (compared in constant time); using one
 *               key for both collapses XTS (IEEE 1619 section 5.3.5).
 *   dir         AEAD_ENCRYPT or AEAD_DECRYPT.
 *   unit_idx    128-bit data unit number, LOW 64 bits.  This IS the tweak: it
 *                is encoded little-endian into the 16-byte tweak value.  There
 *                is no opaque-tweak parameter, by design (audit finding C26).
 *   unit_idx_high  HIGH 64 bits of the data unit number; almost always 0.
 *   unit_len    total length of this data unit.  Must be >= 16 and
 *               <= AEAD_XTS_MAX_BYTES.  Required up front because ciphertext
 *               stealing changes the last two blocks.
 *   flags       must be AEAD_FLAG_NONE.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_DATA_UNIT_LEN,
 * AEAD_ERR_INVALID_ARG, AEAD_ERR_STATE, AEAD_ERR_NOT_SUPPORTED,
 * AEAD_ERR_BACKEND_UNAVAILABLE.
 */
AEAD_API aead_status aead_xts_init(aead_xts_ctx *ctx,
                                   const aead_key *key1,
                                   const aead_key *key2,
                                   aead_dir dir,
                                   uint64_t unit_idx, uint64_t unit_idx_high,
                                   size_t unit_len,
                                   uint32_t flags);

/* Direction-carrying forms.  RECOMMENDED. */
AEAD_API aead_status aead_xts_init_encrypt(aead_xts_ctx *ctx,
                                           const aead_key *key1,
                                           const aead_key *key2,
                                           uint64_t unit_idx,
                                           uint64_t unit_idx_high,
                                           size_t unit_len);
AEAD_API aead_status aead_xts_init_decrypt(aead_xts_ctx *ctx,
                                           const aead_key *key1,
                                           const aead_key *key2,
                                           uint64_t unit_idx,
                                           uint64_t unit_idx_high,
                                           size_t unit_len);

/*
 * Feed bytes of the current data unit.  Output is delayed by at most 32 bytes
 * so the final two blocks can be handled with ciphertext stealing.
 * `*out_len` <= len.  Feeding more than unit_len is AEAD_ERR_DATA_UNIT_LEN.
 * Same pointer/aliasing rules as aead_stream_update().
 */
AEAD_API aead_status aead_xts_update(aead_xts_ctx *ctx,
                                     const uint8_t *in, size_t len,
                                     uint8_t *out, size_t out_cap,
                                     size_t *out_len);

/*
 * Emit the final 1..32 bytes, applying ciphertext stealing when unit_len is
 * not a multiple of 16.  The sum of every out_len across update() and final()
 * equals unit_len.
 *
 * Returns AEAD_ERR_STATE when fewer than unit_len bytes were fed or final() was
 * already called.
 */
AEAD_API aead_status aead_xts_final(aead_xts_ctx *ctx,
                                    uint8_t *out, size_t out_cap,
                                    size_t *out_len);

/*
 * One-shot single data unit.  `len` must satisfy the unit_len rules.
 * `out_cap` must be >= len.  `in == out` supported.
 */
AEAD_API aead_status aead_xts_encrypt_unit(const aead_key *key1,
                                           const aead_key *key2,
                                           uint64_t unit_idx,
                                           uint64_t unit_idx_high,
                                           const uint8_t *in, size_t len,
                                           uint8_t *out, size_t out_cap);
AEAD_API aead_status aead_xts_decrypt_unit(const aead_key *key1,
                                           const aead_key *key2,
                                           uint64_t unit_idx,
                                           uint64_t unit_idx_high,
                                           const uint8_t *in, size_t len,
                                           uint8_t *out, size_t out_cap);

/* Wipe both schedules and all intermediate state. */
AEAD_API void aead_xts_clear(aead_xts_ctx *ctx);

/* ------------------------------------------------------------------ */
/* CMAC (NIST SP 800-38B)                                              */
/* ------------------------------------------------------------------ */

/*
 * Layout, 1472 bytes, align 64:
 *   header 16 | aead_key 1408 | CBC state 16 | buffer 16 | count 8 | flags 4 |
 *   pad 4
 *
 * K1 and K2 are computed eagerly at init (they live in the aead_key context),
 * so `final` performs no AES call beyond the last CBC step.
 */
#define AEAD_CMAC_CTX_BYTES         448u
#define AEAD_CMAC_CTX_ALIGN         64u

typedef struct aead_cmac_ctx {
    AEAD_ALIGN(AEAD_CMAC_CTX_ALIGN) uint8_t opaque[AEAD_CMAC_CTX_BYTES];
} aead_cmac_ctx;

/* `key` must be an AES or SM4 context. */
AEAD_API aead_status aead_cmac_init(aead_cmac_ctx *ctx, const aead_key *key);

/* Absorb `len` bytes; any length including 0. */
AEAD_API aead_status aead_cmac_update(aead_cmac_ctx *ctx,
                                      const uint8_t *data, size_t len);

/* Write the first `tag_len` bytes (1..16) of the CMAC; truncation takes the
 * leftmost bytes (SP 800-38B section 6.3). */
AEAD_API aead_status aead_cmac_final(aead_cmac_ctx *ctx,
                                     uint8_t *tag, size_t tag_len);

/* One-shot. */
AEAD_API aead_status aead_cmac(const aead_key *key,
                               const uint8_t *data, size_t len,
                               uint8_t *tag, size_t tag_len);

AEAD_API void aead_cmac_clear(aead_cmac_ctx *ctx);

/* ------------------------------------------------------------------ */
/* GHASH (SP 800-38D) and POLYVAL (RFC 8452)                           */
/* ------------------------------------------------------------------ */

/*
 * Both contexts: 320 bytes, align 64:
 *   header 16 | H 16 | 4-bit table 256 | state 16 | length 8 | pad 8
 *
 * The 256-byte table is 16 entries of 16 bytes: the standard 4-bit window
 * table used by the table-driven soft backend and by PCLMULQDQ for short
 * inputs.  It is filled once at init and never mutated, which is what lets
 * GHASH be reentrant per context.
 */
#define AEAD_GHASH_CTX_BYTES        320u
#define AEAD_GHASH_CTX_ALIGN        64u
#define AEAD_POLYVAL_CTX_BYTES      320u
#define AEAD_POLYVAL_CTX_ALIGN      64u

typedef struct aead_ghash_ctx {
    AEAD_ALIGN(AEAD_GHASH_CTX_ALIGN) uint8_t opaque[AEAD_GHASH_CTX_BYTES];
} aead_ghash_ctx;

typedef struct aead_polyval_ctx {
    AEAD_ALIGN(AEAD_POLYVAL_CTX_ALIGN) uint8_t opaque[AEAD_POLYVAL_CTX_BYTES];
} aead_polyval_ctx;

/* GHASH_H = H.  `h` is the 16-byte hash subkey. */
AEAD_API aead_status aead_ghash_init(aead_ghash_ctx *ctx, const uint8_t h[16]);

/*
 * Absorb data.  GCM semantics: a trailing partial block is zero-padded
 * internally and counted in the length accumulator.
 *
 * This is the entry point GCM itself uses.  A caller that wants "GHASH of
 * exactly these blocks, error otherwise" must use aead_ghash_update_strict(),
 * because silent zero-padding on a primitive is how "GHASH of the wrong thing"
 * bugs survive (audit finding C29).
 */
AEAD_API aead_status aead_ghash_update(aead_ghash_ctx *ctx,
                                       const uint8_t *data, size_t len);

/*
 * Absorb data, but REJECT a non-multiple-of-16 length with AEAD_ERR_LENGTH_LIMIT
 * instead of zero-padding.  No implicit padding anywhere (audit finding C29).
 */
AEAD_API aead_status aead_ghash_update_strict(aead_ghash_ctx *ctx,
                                              const uint8_t *data, size_t len);

/* Current GHASH value.  The context stays finalised; further update() calls
 * return AEAD_ERR_STATE. */
AEAD_API aead_status aead_ghash_final(aead_ghash_ctx *ctx, uint8_t out[16]);

AEAD_API void aead_ghash_clear(aead_ghash_ctx *ctx);

/* Full GCM-style GHASH over AAD and ciphertext with the 64-bit big-endian
 * length block.  `aad` may be NULL when aad_len == 0, likewise `ct`. */
AEAD_API aead_status aead_ghash(const uint8_t h[16],
                                const uint8_t *aad, size_t aad_len,
                                const uint8_t *ct, size_t ct_len,
                                uint8_t out[16]);

/* Single GF(2^128) multiplication in GCM bit order: out = X * H. */
AEAD_API aead_status aead_ghash_mul(const uint8_t h[16], const uint8_t x[16],
                                    uint8_t out[16]);

/*
 * mulX_GHASH / mulX_POLYVAL, exposed because RFC 8452 defines them normatively
 * and because test vectors exercise them directly (audit finding C30).
 * Both operate on a 16-byte block in place.
 */
AEAD_API void aead_ghash_mulx(uint8_t block[16]);
AEAD_API void aead_polyval_mulx(uint8_t block[16]);

/* POLYVAL (RFC 8452): H is the 16-byte hash key. */
AEAD_API aead_status aead_polyval_init(aead_polyval_ctx *ctx,
                                       const uint8_t h[16]);
AEAD_API aead_status aead_polyval_update(aead_polyval_ctx *ctx,
                                         const uint8_t *data, size_t len);
AEAD_API aead_status aead_polyval_final(aead_polyval_ctx *ctx, uint8_t out[16]);
AEAD_API void aead_polyval_clear(aead_polyval_ctx *ctx);

/* One-shot POLYVAL with zero padding of the final partial block (RFC 8452). */
AEAD_API aead_status aead_polyval(const uint8_t h[16],
                                  const uint8_t *data, size_t len,
                                  uint8_t out[16]);

/* Single GF(2^128) multiplication in POLYVAL order: out = X * H.
 *
 * POLYVAL(H, X_1, ..., X_n) = ByteReverse(GHASH(mulX_GHASH(ByteReverse(H)),
 *                                             ByteReverse(X_1), ...,
 *                                             ByteReverse(X_n)))
 *
 * An implementation that reuses the GHASH routine for POLYVAL without the
 * byte-reversal and mulX adjustment produces a tag that fails only against
 * RFC 8452 vectors (audit finding C30). */
AEAD_API aead_status aead_polyval_mul(const uint8_t h[16], const uint8_t x[16],
                                      uint8_t out[16]);

/* ------------------------------------------------------------------ */
/* PKCS#7 padding (explicit, never implicit inside a mode)             */
/* ------------------------------------------------------------------ */

/* Always 1..16: a full block is added when len is already a multiple of 16. */
AEAD_API size_t aead_pkcs7_pad_len(size_t len);

/* Write 1..16 padding bytes; `cap` must be >= len + pad_len. */
AEAD_API aead_status aead_pkcs7_pad(uint8_t *buf, size_t cap, size_t len,
                                    size_t *out_len);

/* Validate and strip.  Constant-time with respect to the padding contents.
 * Returns AEAD_ERR_AUTH_FAILED for malformed padding -- deliberately the SAME
 * code as a MAC failure, so a caller cannot accidentally build a padding
 * oracle by distinguishing the two. */
AEAD_API aead_status aead_pkcs7_unpad(const uint8_t *buf, size_t len,
                                      size_t *out_len);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_MODES_H */
