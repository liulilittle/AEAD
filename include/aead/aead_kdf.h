/*
 * aead_kdf.h -- merged contract: SHA-256, HMAC-SHA256, HKDF-SHA256, CMAC-AES.
 *
 * SHA-256 is included because HKDF-SHA256 cannot exist without it, and because
 * every AEAD consumer that derives keys needs one digest.  Exposing it is what
 * keeps the library at zero dependencies: a caller that needed a hash would
 * otherwise link a second crypto library.
 */

#ifndef AEAD_KDF_H
#define AEAD_KDF_H

#include "aead_common.h"
/* aead_digest_alg must be visible here: the generic HMAC / HKDF / PRF
 * additions below take one as a parameter. */
#include "aead_digest.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* SHA-256 (FIPS 180-4)                                                */
/* ------------------------------------------------------------------ */

/*
 * Layout, 192 bytes, align 64:
 *   header 16 | state 32 | bit counter 8 | buffer 128 | pad 8
 *
 * The 128-byte buffer is twice the block size because the SHA-NI path processes
 * two blocks per iteration and needs both resident.
 */
#define AEAD_SHA256_CTX_BYTES       192u
#define AEAD_SHA256_CTX_ALIGN       64u

typedef struct aead_sha256_ctx {
    AEAD_ALIGN(AEAD_SHA256_CTX_ALIGN) uint8_t opaque[AEAD_SHA256_CTX_BYTES];
} aead_sha256_ctx;

AEAD_API aead_status aead_sha256_init(aead_sha256_ctx *ctx);
AEAD_API aead_status aead_sha256_update(aead_sha256_ctx *ctx,
                                        const uint8_t *data, size_t len);
/* Writes 32 bytes; the context stays finalised afterwards. */
AEAD_API aead_status aead_sha256_final(aead_sha256_ctx *ctx,
                                       uint8_t out[AEAD_SHA256_DIGEST_BYTES]);
AEAD_API void aead_sha256_clear(aead_sha256_ctx *ctx);

/* One-shot.  `data` may be NULL when len == 0. */
AEAD_API aead_status aead_sha256(const uint8_t *data, size_t len,
                                 uint8_t out[AEAD_SHA256_DIGEST_BYTES]);

/* ------------------------------------------------------------------ */
/* HMAC-SHA256 (RFC 2104)                                              */
/* ------------------------------------------------------------------ */

/*
 * Layout, 448 bytes, align 64:
 *   header 16 | inner SHA-256 192 | outer SHA-256 192 | pad 48
 *
 * Two full SHA-256 states are required: the outer hash cannot start until the
 * inner digest is known, and an incremental API cannot recompute the inner one.
 * The outer state is pre-seeded with opad at init, so no separate key block is
 * needed.
 */
#define AEAD_HMAC_SHA256_CTX_BYTES  448u
#define AEAD_HMAC_SHA256_CTX_ALIGN  64u

typedef struct aead_hmac_sha256_ctx {
    AEAD_ALIGN(AEAD_HMAC_SHA256_CTX_ALIGN)
        uint8_t opaque[AEAD_HMAC_SHA256_CTX_BYTES];
} aead_hmac_sha256_ctx;

/* Any key length; keys longer than 64 bytes are hashed first (RFC 2104). */
AEAD_API aead_status aead_hmac_sha256_init(aead_hmac_sha256_ctx *ctx,
                                           const uint8_t *key, size_t key_len);
AEAD_API aead_status aead_hmac_sha256_update(aead_hmac_sha256_ctx *ctx,
                                             const uint8_t *data, size_t len);
AEAD_API aead_status aead_hmac_sha256_final(aead_hmac_sha256_ctx *ctx,
                                            uint8_t out[AEAD_SHA256_DIGEST_BYTES]);
AEAD_API void aead_hmac_sha256_clear(aead_hmac_sha256_ctx *ctx);

AEAD_API aead_status aead_hmac_sha256(const uint8_t *key, size_t key_len,
                                      const uint8_t *data, size_t len,
                                      uint8_t out[AEAD_SHA256_DIGEST_BYTES]);

/* Constant-time verification.  Returns AEAD_OK or AEAD_ERR_AUTH_FAILED. */
AEAD_API aead_status aead_hmac_sha256_verify(const uint8_t *key, size_t key_len,
                                             const uint8_t *data, size_t len,
                                             const uint8_t mac[AEAD_SHA256_DIGEST_BYTES]);

/* ------------------------------------------------------------------ */
/* HKDF-SHA256 (RFC 5869)                                              */
/* ------------------------------------------------------------------ */

/*
 * Layout, 576 bytes, align 64:
 *   header 16 | hmac context 384 | T(n-1) block 32 | pad 144
 */
#define AEAD_HKDF_SHA256_CTX_BYTES  576u
#define AEAD_HKDF_SHA256_CTX_ALIGN  64u
#define AEAD_HKDF_SHA256_PRK_BYTES  32u
#define AEAD_HKDF_SHA256_MAX_OUT    (255u * 32u)   /* 8160 */

typedef struct aead_hkdf_sha256_ctx {
    AEAD_ALIGN(AEAD_HKDF_SHA256_CTX_ALIGN)
        uint8_t opaque[AEAD_HKDF_SHA256_CTX_BYTES];
} aead_hkdf_sha256_ctx;

/*
 * Extract: PRK = HMAC-SHA256(salt, IKM).
 * `salt` may be NULL when salt_len == 0, which RFC 5869 section 2.2 defines as
 * 32 zero bytes.  `ikm` may be NULL when ikm_len == 0.
 */
AEAD_API aead_status aead_hkdf_sha256_extract(const uint8_t *salt, size_t salt_len,
                                              const uint8_t *ikm, size_t ikm_len,
                                              uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES]);

/* Expand: OKM = T(1) || T(2) || ... truncated to out_len.
 * out_len > 8160 is AEAD_ERR_LENGTH_LIMIT (the T(i) counter would wrap at 256
 * and silently repeat the OKM). */
AEAD_API aead_status aead_hkdf_sha256_expand(const uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES],
                                             const uint8_t *info, size_t info_len,
                                             uint8_t *out, size_t out_len);

/* Streaming expand for callers that consume the output incrementally.  Holds
 * the running T(n-1), so the calls may use any lengths whose sum is <= 8160.
 * Produces byte-identical output to the one-shot form. */
AEAD_API aead_status aead_hkdf_sha256_expand_init(aead_hkdf_sha256_ctx *ctx,
                                                  const uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES],
                                                  const uint8_t *info,
                                                  size_t info_len);
AEAD_API aead_status aead_hkdf_sha256_expand_update(aead_hkdf_sha256_ctx *ctx,
                                                    uint8_t *out, size_t len);
AEAD_API void aead_hkdf_sha256_expand_clear(aead_hkdf_sha256_ctx *ctx);

/* Extract then expand; the PRK is zeroised before returning. */
AEAD_API aead_status aead_hkdf_sha256(const uint8_t *salt, size_t salt_len,
                                      const uint8_t *ikm, size_t ikm_len,
                                      const uint8_t *info, size_t info_len,
                                      uint8_t *out, size_t out_len);

/* ================================================================== */
/* Generic HMAC / HKDF / TLS PRF layer (RFC 2104, 5869, 5246, 2246,    */
/* 8446).  Appended: every declaration above is unchanged and remains  */
/* the frozen SHA-256 fast path.                                       */
/*                                                                     */
/* The functions below dispatch to aead_digest.h, so an algorithm the   */
/* build does not implement is reported, never emulated.  Only         */
/* fixed-output digests are accepted: an XOF (SHAKE) has no HMAC       */
/* construction and is rejected with AEAD_ERR_INVALID_ARG.             */
/* ================================================================== */

/*
 * Generic HMAC context.  Layout, 1088 bytes, align 64:
 *   header 64 | inner digest context 512 | outer digest context 512
 *
 * Both digest contexts sit on a 64-byte boundary so an accelerated digest
 * kernel never sees an under-aligned state pointer.
 */
#define AEAD_HMAC_CTX_BYTES   1088u
#define AEAD_HMAC_CTX_ALIGN   64u

typedef struct aead_hmac_ctx {
    AEAD_ALIGN(AEAD_HMAC_CTX_ALIGN)
        uint8_t opaque[AEAD_HMAC_CTX_BYTES];
} aead_hmac_ctx;

/* Bytes of `ctx` the algorithm actually needs, or 0 when `alg` has no HMAC
 * construction.  Always <= AEAD_HMAC_CTX_BYTES. */
AEAD_API size_t aead_hmac_ctx_bytes(aead_digest_alg alg);

/* Any key length; keys longer than the digest block are hashed first
 * (RFC 2104).  `key` may be NULL when key_len == 0. */
AEAD_API aead_status aead_hmac_init(aead_hmac_ctx *ctx, aead_digest_alg alg,
                                    const uint8_t *key, size_t key_len);
AEAD_API aead_status aead_hmac_update(aead_hmac_ctx *ctx,
                                      const uint8_t *data, size_t len);
/* `mac_cap` must be at least the digest size.  `mac_len` is optional and
 * receives the number of bytes written. */
AEAD_API aead_status aead_hmac_final(aead_hmac_ctx *ctx, uint8_t *mac,
                                     size_t mac_cap, size_t *mac_len);
AEAD_API void aead_hmac_clear(aead_hmac_ctx *ctx);

AEAD_API aead_status aead_hmac(aead_digest_alg alg, const uint8_t *key,
                               size_t key_len, const uint8_t *data, size_t len,
                               uint8_t *mac, size_t mac_cap, size_t *mac_len);

/* ------------------------------------------------------------------ */
/* HKDF (RFC 5869)                                                     */
/* ------------------------------------------------------------------ */

/* Largest legal HKDF output over any supported digest: 255 * 64. */
#define AEAD_HKDF_MAX_OUT_BYTES   (255u * 64u)   /* 16320 */

/*
 * PRK = HMAC-Hash(salt, IKM).  An absent salt (NULL or salt_len == 0) is
 * RFC 5869's HashLen zero octets, which is the same HMAC key as an empty one.
 * `prk_cap` must be at least the digest size; `prk_len` receives the digest
 * size.
 */
AEAD_API aead_status aead_hkdf_extract(aead_digest_alg alg,
                                       const uint8_t *salt, size_t salt_len,
                                       const uint8_t *ikm, size_t ikm_len,
                                       uint8_t *prk, size_t prk_cap,
                                       size_t *prk_len);

/*
 * OKM = T(1) || T(2) || ... truncated to okm_len, with
 * T(i) = HMAC-Hash(PRK, T(i-1) || info || i).  okm_len above
 * 255 * HashLen is AEAD_ERR_LENGTH_LIMIT: the one-byte counter would wrap.
 */
AEAD_API aead_status aead_hkdf_expand(aead_digest_alg alg,
                                      const uint8_t *prk, size_t prk_len,
                                      const uint8_t *info, size_t info_len,
                                      uint8_t *okm, size_t okm_len);

/* Extract then expand; the PRK is zeroised before returning. */
AEAD_API aead_status aead_hkdf(aead_digest_alg alg,
                               const uint8_t *salt, size_t salt_len,
                               const uint8_t *ikm, size_t ikm_len,
                               const uint8_t *info, size_t info_len,
                               uint8_t *okm, size_t okm_len);

/* ------------------------------------------------------------------ */
/* TLS 1.2 PRF (RFC 5246 section 5)                                    */
/* ------------------------------------------------------------------ */

/*
 * PRF(secret, label, seed) = P_hash(secret, label || seed).
 * `label` is a NUL-terminated ASCII string (the RFC passes it as
 * opaque<0..255>, so labels longer than 255 bytes are rejected with
 * AEAD_ERR_LENGTH_LIMIT).  `seed` may be NULL when seed_len == 0.
 * There is no 255-block cap: P_hash chains A(i) and can emit any length.
 */
AEAD_API aead_status aead_tls12_prf(aead_digest_alg alg,
                                    const uint8_t *secret, size_t secret_len,
                                    const char *label,
                                    const uint8_t *seed, size_t seed_len,
                                    uint8_t *out, size_t out_len);

/* ------------------------------------------------------------------ */
/* TLS 1.0/1.1 PRF (RFC 2246 section 5)                                */
/* ------------------------------------------------------------------ */

/*
 * S1 and S2 are the two halves of `secret`; both are ceil(secret_len / 2)
 * bytes, so an odd-length secret repeats its middle byte in S1 and S2.
 * out = P_MD5(S1, label || seed) XOR P_SHA1(S2, label || seed).
 */
AEAD_API aead_status aead_tls10_prf(const uint8_t *secret, size_t secret_len,
                                    const char *label,
                                    const uint8_t *seed, size_t seed_len,
                                    uint8_t *out, size_t out_len);

/* ------------------------------------------------------------------ */
/* TLS 1.3 key schedule helpers (RFC 8446 section 7.1)                 */
/* ------------------------------------------------------------------ */

/*
 * HKDF-Expand-Label(Secret, Label, Context, Length):
 *   HkdfLabel = uint16 Length
 *             || uint8(opaque label<7..255>) || "tls13 " || Label
 *             || uint8(opaque context<0..255>) || Context
 *   out = HKDF-Expand(Secret, HkdfLabel, Length)
 * `label` must be 1..249 bytes (the prefixed label must fit 7..255);
 * `context` must be at most 255 bytes and may be NULL when context_len == 0.
 * out_len must not exceed 65535 (the uint16 length field) or 255 * HashLen.
 */
AEAD_API aead_status aead_tls13_hkdf_expand_label(aead_digest_alg alg,
                                                  const uint8_t *secret,
                                                  size_t secret_len,
                                                  const char *label,
                                                  const uint8_t *context,
                                                  size_t context_len,
                                                  uint8_t *out,
                                                  size_t out_len);

/*
 * Derive-Secret(Secret, Label, Messages)
 *   = HKDF-Expand-Label(Secret, Label, Transcript-Hash(Messages), HashLen).
 * `transcript_hash` is the already-computed transcript hash (hash_len bytes);
 * pass NULL / 0 for the empty transcript.  `out_len` is normally HashLen.
 */
AEAD_API aead_status aead_tls13_derive_secret(aead_digest_alg alg,
                                              const uint8_t *secret,
                                              size_t secret_len,
                                              const char *label,
                                              const uint8_t *transcript_hash,
                                              size_t hash_len,
                                              uint8_t *out, size_t out_len);

/*
 * Early Secret = HKDF-Extract(0, PSK).  `psk` may be NULL when psk_len == 0,
 * which is the no-PSK schedule (PSK is HashLen zero octets).  `out` must have
 * room for HashLen bytes.
 */
AEAD_API aead_status aead_tls13_early_secret(aead_digest_alg alg,
                                             const uint8_t *psk,
                                             size_t psk_len, uint8_t *out);

/*
 * Handshake Secret = HKDF-Extract(Derive-Secret(Early, "derived", ""), ECDHE).
 * `out` must have room for HashLen bytes.
 */
AEAD_API aead_status aead_tls13_handshake_secret(aead_digest_alg alg,
                                                 const uint8_t *early,
                                                 const uint8_t *shared,
                                                 size_t shared_len,
                                                 uint8_t *out);

/*
 * Master Secret = HKDF-Extract(Derive-Secret(Handshake, "derived", ""), 0).
 * `out` must have room for HashLen bytes.
 */
AEAD_API aead_status aead_tls13_master_secret(aead_digest_alg alg,
                                              const uint8_t *handshake,
                                              uint8_t *out);

/*
 * TLS 1.3 traffic key and IV for one secret:
 *   key = HKDF-Expand-Label(secret, key_log_label ?: "key", "", key_len)
 *   iv  = HKDF-Expand-Label(secret, "iv", "", iv_len)
 * `key_log_label` names the key label.  RFC 8446 section 7.3 fixes it to
 * "key", and passing NULL selects that; it stays configurable so a profile
 * with a different key label reuses this helper.  The IV label is fixed by
 * the RFC.
 */
AEAD_API aead_status aead_tls13_traffic_keys(aead_digest_alg alg,
                                             const uint8_t *secret,
                                             const char *key_log_label,
                                             uint8_t *key, size_t key_len,
                                             uint8_t *iv, size_t iv_len);

/* ------------------------------------------------------------------ */
/* TLS 1.3 key schedule state machine (convenience)                    */
/* ------------------------------------------------------------------ */

#define AEAD_TLS13_SCHEDULE_BYTES  128u
#define AEAD_TLS13_SCHEDULE_ALIGN  64u

typedef enum aead_tls13_stage {
    AEAD_TLS13_STAGE_EARLY     = 0,
    AEAD_TLS13_STAGE_HANDSHAKE = 1,
    AEAD_TLS13_STAGE_MASTER    = 2
} aead_tls13_stage;

/*
 * Layout, 128 bytes, align 64: header 16 | secret 64 | pad 48.
 * Holds one secret at a time; the stage records which one.
 */
typedef struct aead_tls13_key_schedule {
    AEAD_ALIGN(AEAD_TLS13_SCHEDULE_ALIGN)
        uint8_t opaque[AEAD_TLS13_SCHEDULE_BYTES];
} aead_tls13_key_schedule;

AEAD_API aead_status aead_tls13_schedule_init(aead_tls13_key_schedule *sched,
                                              aead_digest_alg alg,
                                              const uint8_t *psk,
                                              size_t psk_len);
AEAD_API aead_status aead_tls13_schedule_handshake(aead_tls13_key_schedule *sched,
                                                   const uint8_t *shared,
                                                   size_t shared_len);
AEAD_API aead_status aead_tls13_schedule_master(aead_tls13_key_schedule *sched);
/* Copies the secret of `stage` (which must already have been reached). */
AEAD_API aead_status aead_tls13_schedule_secret(const aead_tls13_key_schedule *sched,
                                                aead_tls13_stage stage,
                                                uint8_t *out, size_t out_cap,
                                                size_t *out_len);
AEAD_API void aead_tls13_schedule_clear(aead_tls13_key_schedule *sched);

/* ================================================================== */
/* TLS 1.2 key schedule, Finished and exporter (RFC 5246 s.6.3, s.7.4.9 */
/* and s.8.1; RFC 5705).                                              */
/* ================================================================== */

#define AEAD_TLS12_RANDOM_BYTES          32u
#define AEAD_TLS12_MASTER_SECRET_BYTES   48u
#define AEAD_TLS12_VERIFY_DATA_BYTES     12u

/*
 * master_secret = PRF(pre_master_secret, "master secret",
 *                      ClientHello.random || ServerHello.random)[0..47]
 * (RFC 5246 s.8.1).  The output is always 48 bytes regardless of the PRF.
 */
AEAD_API aead_status aead_tls12_master_secret(aead_digest_alg alg,
    const uint8_t *premaster_secret, size_t premaster_secret_len,
    const uint8_t client_random[AEAD_TLS12_RANDOM_BYTES],
    const uint8_t server_random[AEAD_TLS12_RANDOM_BYTES],
    uint8_t out[AEAD_TLS12_MASTER_SECRET_BYTES]);

/*
 * key_block = PRF(SecurityParameters.master_secret, "key expansion",
 *                  SecurityParameters.server_random ||
 *                  SecurityParameters.client_random)
 * (RFC 5246 s.6.3).  The caller slices it into per-direction key/MAC/IV
 * material in the order the RFC fixes: client write MAC, server write MAC,
 * client write key, server write key, client write IV, server write IV.
 */
AEAD_API aead_status aead_tls12_key_block(aead_digest_alg alg,
    const uint8_t master_secret[AEAD_TLS12_MASTER_SECRET_BYTES],
    const uint8_t client_random[AEAD_TLS12_RANDOM_BYTES],
    const uint8_t server_random[AEAD_TLS12_RANDOM_BYTES],
    uint8_t *out, size_t out_len);

/*
 * verify_data = PRF(master_secret, "client finished"/"server finished",
 *                    Hash(handshake_messages))[0..11] (RFC 5246 s.7.4.9).
 * `is_client` selects the label.  `handshake_hash` is the PRF hash (SHA-256
 * or SHA-384) of every handshake message up to but excluding this Finished.
 */
AEAD_API aead_status aead_tls12_finished(aead_digest_alg alg,
    const uint8_t master_secret[AEAD_TLS12_MASTER_SECRET_BYTES],
    int is_client,
    const uint8_t *handshake_hash, size_t handshake_hash_len,
    uint8_t out[AEAD_TLS12_VERIFY_DATA_BYTES]);

/*
 * RFC 5705 exporter:
 *   PRF(master_secret, label,
 *       client_random || server_random
 *       || context_value_length || context_value)
 * where context_value_length is an unsigned 16-bit quantity (RFC 5705 s.4).
 * `use_context` is OpenSSL's SSL_export_keying_material(..., use_context)
 * flag: when 0 the context is omitted entirely; when 1 the length and the
 * context are appended even if the context is empty (the two cases are NOT
 * interchangeable, so an explicit flag is required to match OpenSSL).
 */
AEAD_API aead_status aead_tls12_exporter(aead_digest_alg alg,
    const uint8_t master_secret[AEAD_TLS12_MASTER_SECRET_BYTES],
    const uint8_t *label, size_t label_len,
    const uint8_t client_random[AEAD_TLS12_RANDOM_BYTES],
    const uint8_t server_random[AEAD_TLS12_RANDOM_BYTES],
    const uint8_t *context, size_t context_len,
    int use_context,
    uint8_t *out, size_t out_len);

/* ================================================================== */
/* TLS 1.3 Finished and exporter (RFC 8446 s.4.4.3 and s.7.5)          */
/* ================================================================== */

/*
 * finished_key = HKDF-Expand-Label(BaseKey, "finished", "", Hash.length)
 * (RFC 8446 s.4.4.3).  out_len must equal the digest size.
 */
AEAD_API aead_status aead_tls13_finished_key(aead_digest_alg alg,
    const uint8_t *base_secret, size_t base_secret_len,
    uint8_t *out, size_t out_len);

/*
 * Finished = HMAC(finished_key, Transcript-Hash(Handshake Context,
 *                Certificate*, Finished*)) (RFC 8446 s.4.4.3).
 * out_len must equal the digest size.
 */
AEAD_API aead_status aead_tls13_finished(aead_digest_alg alg,
    const uint8_t *finished_key, size_t finished_key_len,
    const uint8_t *transcript_hash, size_t transcript_hash_len,
    uint8_t *out, size_t out_len);

/*
 * RFC 8446 s.7.5 (the two-step exporter):
 *   TLS-Exporter(label, context_value, key_length) =
 *       HKDF-Expand-Label(Derive-Secret(Secret, label, ""),
 *                         "exporter", Hash(context_value), key_length)
 * The exporter_secret is the "exp master" Derive-Secret (RFC 8446 s.7.1);
 * `label` is a non-empty application label.  An absent context and an empty
 * context produce the same value (RFC 8446 s.7.5), and both are hashed, which
 * is what makes this construction interoperable with OpenSSL.
 */
AEAD_API aead_status aead_tls13_exporter(aead_digest_alg alg,
    const uint8_t *exporter_secret, size_t exporter_secret_len,
    const char *label,
    const uint8_t *context, size_t context_len,
    uint8_t *out, size_t out_len);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_KDF_H */
