/*
 * aead_aead.h -- merged contract: authenticated encryption with associated data.
 *
 * Constructions: AES-GCM (SP 800-38D), AES-CCM (SP 800-38C), AES-EAX,
 * AES-OCB (RFC 7253), AES-SIV (RFC 5297), AES-GCM-SIV (RFC 8452), SM4-GCM,
 * SM4-CCM, ChaCha20-Poly1305 and XChaCha20-Poly1305 (RFC 8439).
 *
 * ---------------------------------------------------------------------------
 * THREE LAYERS
 * ---------------------------------------------------------------------------
 *   1. aead_seal() / aead_open() with a parameter struct: one signature for
 *      every mode, including the two-key SIV constructions.  This is the entry
 *      point for generic code and for a protocol engine that selects the AEAD
 *      at run time.
 *   2. aead_<alg>_seal() / aead_<alg>_open(): a uniform 11-argument shape, so
 *      one function-pointer typedef describes a whole family and a transposed
 *      argument is a compile error in most cases.
 *   3. Per-mode streaming contexts, because a 4 GiB message cannot be held in
 *      one buffer.  Each mode has its own context type sized for that mode
 *      (512/512/576/512/256 bytes), NOT one union sized for the worst case:
 *      a GCM stream costs 512 bytes, not 3648.
 *
 * SIV and GCM-SIV are one-shot only.  Both compute the tag from the entire
 * plaintext, so an incremental API would have to buffer the whole message,
 * contradicting the allocation-free design.  Absence of the streaming function
 * is the honest way to express that.
 *
 * ---------------------------------------------------------------------------
 * NONCE RULES (per algorithm, enforced, never guessed)
 * ---------------------------------------------------------------------------
 *   AES-GCM / SM4-GCM   1 .. 2^32-1 bytes; 12 is the fast path (no GHASH pass)
 *   AES-CCM / SM4-CCM   7 .. 13 bytes (L = 15 - nonce_len, so 2 <= L <= 8)
 *   AES-EAX             1 .. 2^32-1 bytes
 *   AES-OCB             1 .. 15 bytes (RFC 7253: at most 120 bits)
 *   AES-SIV             any length including 0 (the nonce is the last AD
 *                       component; 0 means deterministic SIV)
 *   AES-GCM-SIV         exactly 12 bytes (RFC 8452 fixes N_MIN = N_MAX = 12)
 *   ChaCha20-Poly1305   exactly 12 bytes
 *   XChaCha20-Poly1305  exactly 24 bytes
 *
 * ---------------------------------------------------------------------------
 * TAG RULES (structural validity only; see the safety note below)
 * ---------------------------------------------------------------------------
 *   GCM / SM4-GCM   4, 8, 12, 13, 14, 15, 16
 *   CCM / SM4-CCM   4, 6, 8, 10, 12, 14, 16
 *   EAX             1 .. 16
 *   OCB             8 .. 16
 *   SIV             16 only
 *   GCM-SIV         16 only
 *   ChaCha20-P1305  16 only
 *
 * The GCM set is EXACTLY SP 800-38D section 5.2.1.2.  Plan A accepted 4..16,
 * which admits 5-, 6-, 7-, 9-, 10- and 11-byte tags that no conforming peer
 * accepts (audit finding C17).
 *
 * STRUCTURALLY VALID IS NOT SAFE.  aead_tag_len_valid() answers "does the
 * algorithm define this length", not "is this length a good idea".  A tag of T
 * bytes gives at most 2^(-8T) forgery probability per attempt.  For GCM tags
 * below 12 bytes, SP 800-38D section 8.3 additionally requires the caller to
 * cap failed verification attempts, cap the message length, and cap the number
 * of invocations per key.  Those obligations are the caller's, because this
 * library is stateless.  aead_tag_len_safe() reports the recommendation.
 *
 * ---------------------------------------------------------------------------
 * OUTPUT BUFFER STATE ON FAILURE
 * ---------------------------------------------------------------------------
 *   - AEAD_ERR_AUTH_FAILED from a one-shot decrypt: the caller's ENTIRE
 *     out[0 .. out_cap) range is zeroised before returning (unless
 *     AEAD_FLAG_VERIFY_ONLY, where nothing was written).  Zeroising out_cap
 *     rather than in_len also clears stale plaintext from a previous operation
 *     in the same buffer, which an observer could otherwise recover.
 *   - Any other error: `out` is untouched and no byte is written, because all
 *     argument and limit validation happens before the first write.
 *   - Streaming decrypt CANNOT zeroise what it already emitted.  Its final
 *     call is authoritative; the caller must discard the plaintext on failure.
 *     For a bounded-memory safe path use per-record tags (one-shot per record)
 *     or the two-pass AEAD_FLAG_VERIFY_ONLY recipe described in
 *     MERGE_PROPOSAL_B.md section 6 (shared defect S4).
 *
 * ---------------------------------------------------------------------------
 * ALIASING AND ALIGNMENT
 * ---------------------------------------------------------------------------
 *   - out == in is supported by every one-shot function (invariant I4).
 *   - Partial overlap is AEAD_ERR_OVERLAP, detected before any write.
 *   - AAD may overlap `in` (both are read-only) but MUST NOT overlap `out` or
 *     `tag`; that is checked (audit finding C9).
 *   - `tag` must point to at least tag_len readable bytes on decrypt and
 *     tag_len writable bytes on seal, and must not overlap `out` (X3).
 *   - NO alignment is required for key, nonce, AAD, input, output or tag
 *     buffers.  Every backend uses unaligned loads for data; only CONTEXTS are
 *     aligned (audit finding C10).
 */

#ifndef AEAD_AEAD_H
#define AEAD_AEAD_H

#include "aead_common.h"
#include "aead_cpu.h"
#include "aead_modes.h"
#include "aead_chacha20.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Two-key context for SIV and GCM-SIV                                 */
/* ------------------------------------------------------------------ */

/*
 * Layout, 832 bytes, align 64:
 *   header 16 | schedule 1 (MAC/S2V key) 384 | schedule 2 (CTR key) 384 |
 *   pad 48
 */
#define AEAD_SIV_KEY_BYTES          832u
#define AEAD_SIV_KEY_ALIGN          64u

typedef struct aead_siv_key {
    AEAD_ALIGN(AEAD_SIV_KEY_ALIGN) uint8_t opaque[AEAD_SIV_KEY_BYTES];
} aead_siv_key;

/*
 *   cipher    AEAD_CIPHER_AES_128/_192/_256.  SM4 is AEAD_ERR_NOT_SUPPORTED
 *             (no standardised SM4-SIV).
 *   key_len   exactly 2 * key size: 32, 48 or 64.
 *   key       key[0..n-1] is the MAC/S2V key, key[n..2n-1] is the CTR key
 *             (RFC 5297 section 2.4, RFC 8452 section 4).
 *
 * For AES-GCM-SIV pass cipher = AEAD_CIPHER_AES_128 and key_len = 32 (or
 * AES_256 with key_len 64).
 */
AEAD_API aead_status aead_siv_key_init(aead_siv_key *key_ctx,
                                       aead_cipher cipher,
                                       const uint8_t *key, size_t key_len);
AEAD_API aead_status aead_siv_key_init_ex(aead_siv_key *key_ctx,
                                          aead_cipher cipher,
                                          const uint8_t *key, size_t key_len,
                                          aead_backend backend);
AEAD_API void aead_siv_key_clear(aead_siv_key *key_ctx);

/* ------------------------------------------------------------------ */
/* Parameters for the generic one-shot pair                            */
/* ------------------------------------------------------------------ */

/*
 * Covers every mode, including the two-key constructions.
 *
 *   mode       any AEAD_MODE_* (GCM, CCM, EAX, OCB, SIV, GCM-SIV,
 *              CHACHA20_POLY1305, XCHACHA20_POLY1305)
 *   key        single-key modes (GCM/CCM/EAX/OCB); NULL for SIV/GCM-SIV
 *   siv_key    SIV and GCM-SIV; NULL otherwise
 *   raw_key    ChaCha20-Poly1305 / XChaCha20-Poly1305 (32 bytes); NULL
 *              otherwise.  A dedicated field rather than overloading `key`
 *              because ChaCha20 has no key schedule (Plan A had no such field
 *              and therefore could not reach ChaCha20 through aead_seal at all
 *              -- audit finding A's own aead_aead.h:298-302).
 *   nonce      per the nonce table above; NULL allowed only when nonce_len == 0
 *              and the mode permits it (SIV only)
 *   ad         ordered AD components.  For every mode except SIV the components
 *              are concatenated in order.  RFC 5297 distinguishes them, and the
 *              SIV path preserves that distinction.
 *   ad_count   0 when there is no AAD; > 126 is AEAD_ERR_AD_COUNT (SIV only)
 *   in, in_len, out, out_cap
 *              out_cap must be >= in_len (AEAD_ERR_BUFFER_TOO_SMALL otherwise)
 *   tag        seal: output; open: input.  Must not overlap `out`.
 *   tag_len    per the tag table
 *   flags      AEAD_FLAG_VERIFY_ONLY, or 0.  Unknown bits are
 *              AEAD_ERR_INVALID_ARG.  Latched for the duration of the call.
 *
 * There is no SIZE_MAX sentinel anywhere in this struct (audit finding X2):
 * every length is a plain value, and "unknown" is expressed by the streaming
 * initialisers that take an explicit `len_known` argument instead.
 */
typedef struct aead_aead_params {
    aead_mode           mode;
    const aead_key     *key;
    const aead_siv_key *siv_key;
    const uint8_t      *raw_key;
    const uint8_t      *nonce;
    size_t              nonce_len;
    const aead_buf     *ad;
    size_t              ad_count;
    const uint8_t      *in;
    size_t              in_len;
    uint8_t            *out;
    size_t              out_cap;
    uint8_t            *tag;
    size_t              tag_len;
    uint32_t            flags;
} aead_aead_params;

/*
 * One-shot authenticated encryption.  Writes in_len bytes to `out` and tag_len
 * bytes to `tag`.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_INVALID_ARG,
 * AEAD_ERR_NOT_SUPPORTED, AEAD_ERR_BACKEND_UNAVAILABLE, AEAD_ERR_KEY_LEN,
 * AEAD_ERR_NONCE_LEN, AEAD_ERR_TAG_LEN, AEAD_ERR_LENGTH_LIMIT,
 * AEAD_ERR_BUFFER_TOO_SMALL, AEAD_ERR_OVERLAP, AEAD_ERR_COUNTER_EXHAUSTED,
 * AEAD_ERR_AD_COUNT, AEAD_ERR_CTX_CORRUPT, AEAD_ERR_ABI_MISMATCH.
 */
AEAD_API aead_status aead_seal(const aead_aead_params *params);

/*
 * One-shot authenticated decryption.  On AEAD_OK `out` holds in_len bytes.
 * On AEAD_ERR_AUTH_FAILED the whole out[0 .. out_cap) range is zeroised.
 *
 * With AEAD_FLAG_VERIFY_ONLY, `out` may be NULL and out_cap 0; only the tag is
 * checked.  That is the first pass of the two-pass safe-decrypt recipe.
 */
AEAD_API aead_status aead_open(const aead_aead_params *params);

/* ------------------------------------------------------------------ */
/* Per-algorithm one-shot: uniform 11-argument shape                   */
/* ------------------------------------------------------------------ */

/*
 *   aead_status <alg>_seal(const <keytype> *key,
 *                          const uint8_t *nonce, size_t nonce_len,
 *                          const uint8_t *aad,   size_t aad_len,
 *                          const uint8_t *in,    size_t in_len,
 *                          uint8_t *out, size_t out_cap,
 *                          uint8_t *tag, size_t tag_len);
 *
 *   aead_status <alg>_open(... same, with `const uint8_t *tag` ...);
 *
 * seal and open differ only in the tag pointer's constness, so the machine
 * calling convention is identical and a single typedef can hold either.
 * `aad` may be NULL when aad_len == 0.  out_cap must be >= in_len.
 */
typedef aead_status (*aead_seal_fn)(const aead_key *key,
                                    const uint8_t *nonce, size_t nonce_len,
                                    const uint8_t *aad, size_t aad_len,
                                    const uint8_t *in, size_t in_len,
                                    uint8_t *out, size_t out_cap,
                                    uint8_t *tag, size_t tag_len);

typedef aead_status (*aead_open_fn)(const aead_key *key,
                                    const uint8_t *nonce, size_t nonce_len,
                                    const uint8_t *aad, size_t aad_len,
                                    const uint8_t *in, size_t in_len,
                                    uint8_t *out, size_t out_cap,
                                    const uint8_t *tag, size_t tag_len);

/* AES-GCM.  nonce 1..2^32-1; tag 4/8/12..16. */
AEAD_API aead_status aead_gcm_seal(const aead_key *key,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_gcm_open(const aead_key *key,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   const uint8_t *tag, size_t tag_len);

/* AES-CCM.  nonce 7..13; tag 4/6/8/10/12/14/16. */
AEAD_API aead_status aead_ccm_seal(const aead_key *key,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_ccm_open(const aead_key *key,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   const uint8_t *tag, size_t tag_len);

/* AES-EAX.  nonce 1..2^32-1; tag 1..16. */
AEAD_API aead_status aead_eax_seal(const aead_key *key,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_eax_open(const aead_key *key,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   const uint8_t *tag, size_t tag_len);

/* AES-OCB.  nonce 1..15; tag 8..16. */
AEAD_API aead_status aead_ocb_seal(const aead_key *key,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_ocb_open(const aead_key *key,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   const uint8_t *tag, size_t tag_len);

/* SM4-GCM and SM4-CCM.  The key must have been initialised with
 * AEAD_CIPHER_SM4, otherwise AEAD_ERR_STATE. */
AEAD_API aead_status aead_sm4_gcm_seal(const aead_key *key,
                                       const uint8_t *nonce, size_t nonce_len,
                                       const uint8_t *aad, size_t aad_len,
                                       const uint8_t *in, size_t in_len,
                                       uint8_t *out, size_t out_cap,
                                       uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_sm4_gcm_open(const aead_key *key,
                                       const uint8_t *nonce, size_t nonce_len,
                                       const uint8_t *aad, size_t aad_len,
                                       const uint8_t *in, size_t in_len,
                                       uint8_t *out, size_t out_cap,
                                       const uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_sm4_ccm_seal(const aead_key *key,
                                       const uint8_t *nonce, size_t nonce_len,
                                       const uint8_t *aad, size_t aad_len,
                                       const uint8_t *in, size_t in_len,
                                       uint8_t *out, size_t out_cap,
                                       uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_sm4_ccm_open(const aead_key *key,
                                       const uint8_t *nonce, size_t nonce_len,
                                       const uint8_t *aad, size_t aad_len,
                                       const uint8_t *in, size_t in_len,
                                       uint8_t *out, size_t out_cap,
                                       const uint8_t *tag, size_t tag_len);

/* ------------------------------------------------------------------ */
/* AES-SIV (RFC 5297)                                                  */
/* ------------------------------------------------------------------ */

/*
 * SIV is deterministic: the tag is a function of (AD..., plaintext), so
 * nonce reuse degrades confidentiality for identical messages only and NEVER
 * authenticity.  That is why SIV is the recommended construction whenever
 * nonce uniqueness cannot be guaranteed (RFC 5297 section 1.3.2).
 *
 * At most 126 AD components (RFC 5297 section 2.6); more is AEAD_ERR_AD_COUNT.
 * tag_len must be 16 (AEAD_ERR_TAG_LEN otherwise).  nonce_len may be 0.
 */
#define AEAD_SIV_MAX_AD             126u

AEAD_API aead_status aead_siv_seal(const aead_siv_key *key,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_siv_open(const aead_siv_key *key,
                                   const uint8_t *nonce, size_t nonce_len,
                                   const uint8_t *aad, size_t aad_len,
                                   const uint8_t *in, size_t in_len,
                                   uint8_t *out, size_t out_cap,
                                   const uint8_t *tag, size_t tag_len);

/* Full RFC 5297 form: ad[0..ad_count-1] are the AD components in order. */
AEAD_API aead_status aead_siv_seal_ad(const aead_siv_key *key,
                                      const aead_buf *ad, size_t ad_count,
                                      const uint8_t *in, size_t in_len,
                                      uint8_t *out, size_t out_cap,
                                      uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_siv_open_ad(const aead_siv_key *key,
                                      const aead_buf *ad, size_t ad_count,
                                      const uint8_t *in, size_t in_len,
                                      uint8_t *out, size_t out_cap,
                                      const uint8_t *tag, size_t tag_len);

/* ------------------------------------------------------------------ */
/* AES-GCM-SIV (RFC 8452)                                              */
/* ------------------------------------------------------------------ */

/*
 * nonce exactly 12 bytes; tag exactly 16.  Plaintext and AAD are each limited
 * to 2^36 bytes (RFC 8452 section 4) and are checked SEPARATELY: an
 * implementation that checks only one lets the other exceed the bound, after
 * which the security proof no longer applies (audit finding C23).
 */
#define AEAD_GCM_SIV_NONCE_BYTES    12u
#define AEAD_GCM_SIV_TAG_BYTES      16u
#define AEAD_GCM_SIV_MAX_BYTES      (((uint64_t)1) << 36)

AEAD_API aead_status aead_gcm_siv_seal(const aead_siv_key *key,
                                       const uint8_t *nonce, size_t nonce_len,
                                       const uint8_t *aad, size_t aad_len,
                                       const uint8_t *in, size_t in_len,
                                       uint8_t *out, size_t out_cap,
                                       uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_gcm_siv_open(const aead_siv_key *key,
                                       const uint8_t *nonce, size_t nonce_len,
                                       const uint8_t *aad, size_t aad_len,
                                       const uint8_t *in, size_t in_len,
                                       uint8_t *out, size_t out_cap,
                                       const uint8_t *tag, size_t tag_len);

/* ------------------------------------------------------------------ */
/* ChaCha20-Poly1305 and XChaCha20-Poly1305 (RFC 8439)                 */
/* ------------------------------------------------------------------ */

/*
 * nonce 12 (ChaCha20) or 24 (XChaCha20); tag exactly 16.  The key is a raw
 * 32-byte value, not an aead_key, because ChaCha20 has no key schedule.
 * out_cap must be >= in_len; in-place supported.
 */
AEAD_API aead_status aead_chacha20_poly1305_seal(
    const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
    const uint8_t *nonce, size_t nonce_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    uint8_t *out, size_t out_cap,
    uint8_t *tag, size_t tag_len);

AEAD_API aead_status aead_chacha20_poly1305_open(
    const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
    const uint8_t *nonce, size_t nonce_len,
    const uint8_t *aad, size_t aad_len,
    const uint8_t *in, size_t in_len,
    uint8_t *out, size_t out_cap,
    const uint8_t *tag, size_t tag_len);

/* ------------------------------------------------------------------ */
/* Streaming AEAD contexts (one type per mode, sized for that mode)     */
/* ------------------------------------------------------------------ */

/*
 * MERGED DECISION (audit finding B-A1): each mode gets its own context sized
 * for itself, not one union sized for the worst case.  A GCM stream costs
 * 512 bytes; Plan A's single aead_aead_ctx costs 3648 for every mode.
 *
 * Layouts (all 64-byte aligned):
 *
 *   GCM  512: hdr 16 | key 384 | H 16 | J0 16 | E(K,J0) 16 | Y 16 |
 *             aad_len 8 | msg_len 8 | tag_len 4 | dir_phase 4 | pad 24
 *   CCM  512: hdr 16 | key 384 | B0 16 | CTR 16 | MAC 16 | buf 16 |
 *             buflen 4 | tag_len 4 | L 4 | msg_len 8 | processed 8 |
 *             dir_phase 4 | pad 16
 *   EAX  576: hdr 16 | key 384 | nonce_mac 16 | hdr_mac 16 | msg_mac 16 |
 *             ctr 16 | omac 16 | buf 16 | buflen 4 | tag_len 4 |
 *             dir_phase 4 | pad 64
 *   OCB  576: hdr 16 | key 384 | L_0 16 | L_* 16 | L_$ 16 | Offset 16 |
 *             Checksum 16 | buf 16 | buflen 4 | tag_len 4 | dir_phase 4 |
 *             blocks 8 | pad 64
 *   CCP  256: hdr 16 | key 32 | nonce 12 | poly_key 32 | r 24 | h 24 |
 *             pad 16 | buflen 4 | buf 16 | counter 4 | tag_len 4 |
 *             dir_phase 4 | aad_len 8 | msg_len 8 | consumed 8 | pad 40
 *
 * `dir_phase` packs direction in the low 16 bits and phase in the high 16, so
 * one word carries both and every context lands on a 64-byte boundary.
 *
 * Every stream context COPIES the key schedule, so the caller may clear the
 * source aead_key immediately and the stream is unaffected by a key wipe.
 */
#define AEAD_GCM_STREAM_BYTES       512u
#define AEAD_CCM_STREAM_BYTES       512u
#define AEAD_EAX_STREAM_BYTES       576u
#define AEAD_OCB_STREAM_BYTES       576u
#define AEAD_CCP_STREAM_BYTES       256u
#define AEAD_ANY_STREAM_BYTES       576u   /* largest; for runtime dispatch */
#define AEAD_STREAM_ALIGN           64u

typedef struct aead_gcm_stream {
    AEAD_ALIGN(AEAD_STREAM_ALIGN) uint8_t opaque[AEAD_GCM_STREAM_BYTES];
} aead_gcm_stream;

typedef struct aead_ccm_stream {
    AEAD_ALIGN(AEAD_STREAM_ALIGN) uint8_t opaque[AEAD_CCM_STREAM_BYTES];
} aead_ccm_stream;

typedef struct aead_eax_stream {
    AEAD_ALIGN(AEAD_STREAM_ALIGN) uint8_t opaque[AEAD_EAX_STREAM_BYTES];
} aead_eax_stream;

typedef struct aead_ocb_stream {
    AEAD_ALIGN(AEAD_STREAM_ALIGN) uint8_t opaque[AEAD_OCB_STREAM_BYTES];
} aead_ocb_stream;

typedef struct aead_ccp_stream {
    AEAD_ALIGN(AEAD_STREAM_ALIGN) uint8_t opaque[AEAD_CCP_STREAM_BYTES];
} aead_ccp_stream;

/*
 * Union for callers that select the AEAD at run time.  It is the largest
 * per-mode stream (576), not the sum of them, so the generic path costs 576
 * bytes rather than 3648.
 */
typedef struct aead_any_stream {
    AEAD_ALIGN(AEAD_STREAM_ALIGN) uint8_t opaque[AEAD_ANY_STREAM_BYTES];
} aead_any_stream;

/*
 * Runtime-dispatched streaming: the mode is a parameter, the context is the
 * 576-byte union.  This is the one place where a mode parameter is unavoidable,
 * because the whole point is that the caller does not know the mode at compile
 * time.  The direction is still in the name.
 *
 * `st` may be an aead_any_stream or any per-mode stream context, because they
 * share the same alignment and the union is the largest.  Passing a smaller
 * context is AEAD_ERR_BUFFER_TOO_SMALL.
 *
 * The per-mode functions remain the recommended path: they are type-checked
 * against the right context and cannot be called with a mismatched mode.
 */
AEAD_API aead_status aead_any_stream_init(aead_any_stream *st,
                                          aead_mode mode,
                                          const aead_key *key,
                                          const uint8_t *nonce, size_t nonce_len,
                                          size_t aad_len, int aad_len_known,
                                          size_t msg_len, int msg_len_known,
                                          size_t tag_len);
AEAD_API aead_status aead_any_stream_init_decrypt(aead_any_stream *st,
                                                  aead_mode mode,
                                                  const aead_key *key,
                                                  const uint8_t *nonce, size_t nonce_len,
                                                  size_t aad_len, int aad_len_known,
                                                  size_t msg_len, int msg_len_known,
                                                  size_t tag_len);
AEAD_API aead_status aead_any_stream_aad(aead_any_stream *st,
                                         const uint8_t *aad, size_t len);
AEAD_API aead_status aead_any_stream_update(aead_any_stream *st,
                                            const uint8_t *in, size_t len,
                                            uint8_t *out, size_t out_cap,
                                            size_t *out_len);
AEAD_API aead_status aead_any_stream_final_encrypt(aead_any_stream *st,
                                                   uint8_t *out, size_t out_cap,
                                                   size_t *out_len,
                                                   uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_any_stream_final_decrypt(aead_any_stream *st,
                                                   uint8_t *out, size_t out_cap,
                                                   size_t *out_len,
                                                   const uint8_t *tag, size_t tag_len);
AEAD_API void aead_any_stream_clear(aead_any_stream *st);

/* Mode latched at init; AEAD_MODE_NONE for an uninitialised context. */
AEAD_API aead_mode aead_any_stream_mode(const aead_any_stream *st);

/*
 * Streaming initialisation, one pair per mode.  The direction is in the NAME,
 * never a boolean or enum parameter (audit finding C52): AEAD_ENCRYPT is 0 and
 * AEAD_DECRYPT is 1, so a transposed argument would silently turn an encryptor
 * into a decryptor.
 *
 * `aad_len` / `msg_len` are the TOTAL lengths.  When the total is not known in
 * advance, pass len_known = 0 and the value 0; the implementation then cannot
 * pre-check the algorithm's length bound and will instead detect an overrun
 * when it happens (AEAD_ERR_LENGTH_LIMIT).  CCM and GCM-SIV REQUIRE the lengths
 * up front (their first MAC block encodes them), so for those modes
 * len_known must be 1: AEAD_ERR_INVALID_ARG otherwise.  This replaces Plan A's
 * SIZE_MAX in-band sentinel, which a legitimate SIZE_MAX length could trigger
 * (audit finding X2).
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_INVALID_ARG,
 * AEAD_ERR_NONCE_LEN, AEAD_ERR_TAG_LEN, AEAD_ERR_KEY_LEN, AEAD_ERR_STATE,
 * AEAD_ERR_LENGTH_LIMIT, AEAD_ERR_NOT_SUPPORTED, AEAD_ERR_BACKEND_UNAVAILABLE.
 * On error the context is zeroised.
 */
AEAD_API aead_status aead_gcm_stream_init(aead_gcm_stream *st,
                                          const aead_key *key,
                                          const uint8_t *nonce, size_t nonce_len,
                                          size_t aad_len, int aad_len_known,
                                          size_t msg_len, int msg_len_known,
                                          size_t tag_len);
AEAD_API aead_status aead_gcm_stream_init_decrypt(aead_gcm_stream *st,
                                                  const aead_key *key,
                                                  const uint8_t *nonce, size_t nonce_len,
                                                  size_t aad_len, int aad_len_known,
                                                  size_t msg_len, int msg_len_known,
                                                  size_t tag_len);

AEAD_API aead_status aead_ccm_stream_init(aead_ccm_stream *st,
                                          const aead_key *key,
                                          const uint8_t *nonce, size_t nonce_len,
                                          size_t aad_len, size_t msg_len,
                                          size_t tag_len);
AEAD_API aead_status aead_ccm_stream_init_decrypt(aead_ccm_stream *st,
                                                  const aead_key *key,
                                                  const uint8_t *nonce, size_t nonce_len,
                                                  size_t aad_len, size_t msg_len,
                                                  size_t tag_len);

AEAD_API aead_status aead_eax_stream_init(aead_eax_stream *st,
                                          const aead_key *key,
                                          const uint8_t *nonce, size_t nonce_len,
                                          size_t aad_len, int aad_len_known,
                                          size_t msg_len, int msg_len_known,
                                          size_t tag_len);
AEAD_API aead_status aead_eax_stream_init_decrypt(aead_eax_stream *st,
                                                  const aead_key *key,
                                                  const uint8_t *nonce, size_t nonce_len,
                                                  size_t aad_len, int aad_len_known,
                                                  size_t msg_len, int msg_len_known,
                                                  size_t tag_len);

AEAD_API aead_status aead_ocb_stream_init(aead_ocb_stream *st,
                                          const aead_key *key,
                                          const uint8_t *nonce, size_t nonce_len,
                                          size_t aad_len, int aad_len_known,
                                          size_t msg_len, int msg_len_known,
                                          size_t tag_len);
AEAD_API aead_status aead_ocb_stream_init_decrypt(aead_ocb_stream *st,
                                                  const aead_key *key,
                                                  const uint8_t *nonce, size_t nonce_len,
                                                  size_t aad_len, int aad_len_known,
                                                  size_t msg_len, int msg_len_known,
                                                  size_t tag_len);

AEAD_API aead_status aead_chacha20_poly1305_stream_init(
        aead_ccp_stream *st,
        const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
        const uint8_t *nonce, size_t nonce_len,
        size_t aad_len, int aad_len_known,
        size_t msg_len, int msg_len_known);
AEAD_API aead_status aead_chacha20_poly1305_stream_init_decrypt(
        aead_ccp_stream *st,
        const uint8_t key[AEAD_CHACHA20_KEY_SIZE],
        const uint8_t *nonce, size_t nonce_len,
        size_t aad_len, int aad_len_known,
        size_t msg_len, int msg_len_known);

/*
 * Absorb associated data.  Any number of calls before the first update().
 * Any fragment length including 0.  AAD after data is AEAD_ERR_STATE, because
 * GCM's tag covers AAD before ciphertext and accepting late AAD would require
 * buffering the whole message.
 */
AEAD_API aead_status aead_gcm_stream_aad(aead_gcm_stream *st,
                                         const uint8_t *aad, size_t len);
AEAD_API aead_status aead_ccm_stream_aad(aead_ccm_stream *st,
                                         const uint8_t *aad, size_t len);
AEAD_API aead_status aead_eax_stream_aad(aead_eax_stream *st,
                                         const uint8_t *aad, size_t len);
AEAD_API aead_status aead_ocb_stream_aad(aead_ocb_stream *st,
                                         const uint8_t *aad, size_t len);
AEAD_API aead_status aead_chacha20_poly1305_stream_aad(aead_ccp_stream *st,
                                                       const uint8_t *aad, size_t len);

/*
 * Process `len` bytes.  `*out_len` <= len and may be 0.
 *
 *   - GCM, CCM, EAX, ChaCha20-Poly1305: *out_len == len on every call.
 *   - OCB: *out_len may be up to 15 less than len, because the final partial
 *     plaintext block uses Offset_* which is only known once the message ends.
 *     The remainder is emitted by the final call.
 *
 * A caller must never assume *out_len == len.  `in == out` is supported.
 * update(len == 0) is a pure no-op and does NOT leave the AAD phase
 * (invariant I7, shared defect S2).
 *
 * DECRYPT: emitted bytes are tentative.  The caller must not act on them until
 * the final call returns AEAD_OK.  Use aead_open() when the plaintext must
 * never be observable on failure.
 */
AEAD_API aead_status aead_gcm_stream_update(aead_gcm_stream *st,
                                            const uint8_t *in, size_t len,
                                            uint8_t *out, size_t out_cap,
                                            size_t *out_len);
AEAD_API aead_status aead_ccm_stream_update(aead_ccm_stream *st,
                                            const uint8_t *in, size_t len,
                                            uint8_t *out, size_t out_cap,
                                            size_t *out_len);
AEAD_API aead_status aead_eax_stream_update(aead_eax_stream *st,
                                            const uint8_t *in, size_t len,
                                            uint8_t *out, size_t out_cap,
                                            size_t *out_len);
AEAD_API aead_status aead_ocb_stream_update(aead_ocb_stream *st,
                                            const uint8_t *in, size_t len,
                                            uint8_t *out, size_t out_cap,
                                            size_t *out_len);
AEAD_API aead_status aead_chacha20_poly1305_stream_update(aead_ccp_stream *st,
                                                          const uint8_t *in, size_t len,
                                                          uint8_t *out, size_t out_cap,
                                                          size_t *out_len);

/*
 * Finalise.  Emits 0..15 trailing bytes (OCB only), then produces or verifies
 * the tag.
 *
 *   encrypt  `tag` is an output buffer of tag_len bytes.
 *   decrypt  `tag` is the received tag; on mismatch the trailing bytes written
 *            by THIS call are zeroised and AEAD_ERR_AUTH_FAILED is returned.
 *
 * AEAD_FLAG_VERIFY_ONLY may be passed to the *_final_decrypt forms to verify
 * without emitting trailing plaintext.
 */
AEAD_API aead_status aead_gcm_stream_final_encrypt(aead_gcm_stream *st,
                                                   uint8_t *out, size_t out_cap,
                                                   size_t *out_len,
                                                   uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_gcm_stream_final_decrypt(aead_gcm_stream *st,
                                                   uint8_t *out, size_t out_cap,
                                                   size_t *out_len,
                                                   const uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_ccm_stream_final_encrypt(aead_ccm_stream *st,
                                                   uint8_t *out, size_t out_cap,
                                                   size_t *out_len,
                                                   uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_ccm_stream_final_decrypt(aead_ccm_stream *st,
                                                   uint8_t *out, size_t out_cap,
                                                   size_t *out_len,
                                                   const uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_eax_stream_final_encrypt(aead_eax_stream *st,
                                                   uint8_t *out, size_t out_cap,
                                                   size_t *out_len,
                                                   uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_eax_stream_final_decrypt(aead_eax_stream *st,
                                                   uint8_t *out, size_t out_cap,
                                                   size_t *out_len,
                                                   const uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_ocb_stream_final_encrypt(aead_ocb_stream *st,
                                                   uint8_t *out, size_t out_cap,
                                                   size_t *out_len,
                                                   uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_ocb_stream_final_decrypt(aead_ocb_stream *st,
                                                   uint8_t *out, size_t out_cap,
                                                   size_t *out_len,
                                                   const uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_chacha20_poly1305_stream_final_encrypt(
        aead_ccp_stream *st, uint8_t *out, size_t out_cap, size_t *out_len,
        uint8_t *tag, size_t tag_len);
AEAD_API aead_status aead_chacha20_poly1305_stream_final_decrypt(
        aead_ccp_stream *st, uint8_t *out, size_t out_cap, size_t *out_len,
        const uint8_t *tag, size_t tag_len);

AEAD_API void aead_gcm_stream_clear(aead_gcm_stream *st);
AEAD_API void aead_ccm_stream_clear(aead_ccm_stream *st);
AEAD_API void aead_eax_stream_clear(aead_eax_stream *st);
AEAD_API void aead_ocb_stream_clear(aead_ocb_stream *st);
AEAD_API void aead_chacha20_poly1305_stream_clear(aead_ccp_stream *st);

/* ------------------------------------------------------------------ */
/* Limits and introspection                                            */
/* ------------------------------------------------------------------ */

#define AEAD_GCM_MAX_BLOCKS         ((((uint64_t)1) << 32) - 2u)
#define AEAD_GCM_MAX_BYTES          ((((uint64_t)1) << 36) - 32u)  /* 2^39-256 bits */

/*
 * OCB has TWO different limits (RFC 7253 section 5, not section 4.1 as Plan A
 * cited).  Conflating them is a bug in one direction or the other:
 *   - per MESSAGE: never near or beyond 2^64 blocks (the length encoding is
 *     64 bits), which is the hard ceiling;
 *   - per KEY: at most 2^48 blocks (4 PiB), so the s^2/2^128 advantage stays
 *     small.  This is a usage budget the caller owns, because the library does
 *     not track per-key usage.
 */
#define AEAD_OCB_MAX_BLOCKS         (~(uint64_t)0)
#define AEAD_OCB_KEY_BLOCK_BUDGET   ((((uint64_t)1) << 48) - 1u)
#define AEAD_OCB_MAX_NONCE_BYTES    15u

#define AEAD_SIV_MAX_BYTES          ((((uint64_t)1) << 36) - 16u)  /* RFC 5297 s2.6 */
#define AEAD_CCM_MAX_BYTES          (~(uint64_t)0)
#define AEAD_CCM_MAX_BYTES_FOR_L(L) \
    ((~(uint64_t)0) >> (64u - 8u * (unsigned)(L)))
#define AEAD_CCP_MAX_BYTES          ((((uint64_t)1) << 38) - 64u)

/* 1 when tag_len is structurally allowed for mode. */
AEAD_API int aead_tag_len_valid(aead_mode mode, size_t tag_len);

/*
 * 1 when tag_len meets this library's safety recommendation: >= 12 bytes, or
 * the full length for a fixed-tag mode.  A shorter tag is structurally legal
 * for GCM/CCM/EAX/OCB but carries the SP 800-38D section 8.3 obligations
 * named in the file comment.  This is a separate call from
 * aead_tag_len_valid() so that the distinction cannot be missed.
 */
AEAD_API int aead_tag_len_safe(aead_mode mode, size_t tag_len);

/* 1 when nonce_len is allowed for mode. */
AEAD_API int aead_nonce_len_valid(aead_mode mode, size_t nonce_len);

/* 1 when mode is an AEAD construction in this build. */
AEAD_API int aead_mode_is_aead(aead_mode mode);

/* Ciphertext overhead (the tag) in bytes. */
AEAD_API size_t aead_ciphertext_overhead(aead_mode mode, size_t tag_len);

/* Maximum plaintext bytes this mode accepts in one message. */
AEAD_API uint64_t aead_max_message_bytes(aead_mode mode);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_AEAD_H */
