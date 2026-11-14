/*
 * aead_tls.h -- TLS cipher-suite registry and record-layer primitives.
 *
 * This header is the library's answer to "every TLS/SSL version's cipher
 * algorithms and suites".  It has two independent halves:
 *
 *   1. A registry of every cipher suite IANA has assigned, with the key
 *      exchange, bulk cipher, MAC, key/tag/IV lengths and the TLS-1.3 flag
 *      parsed out of the registered name.  The table is GENERATED from the
 *      IANA registry (see aead_tls_suites.inc) so it can be audited and
 *      regenerated; the header only declares the accessors.
 *
 *   2. Record-layer protection for the four record formats that actually
 *      exist, so a caller can drive any suite the registry lists without
 *      re-deriving nonce and AAD layouts:
 *
 *        TLS 1.3        AEAD, nonce = iv XOR seq, AAD = record header,
 *                       inner plaintext = content || content_type || zeros
 *        TLS 1.2 AEAD   AEAD, 8-byte explicit nonce in the record,
 *                       AAD = seq || type || version || length
 *        TLS 1.2/1.1/1.0 CBC+HMAC   MAC-then-encrypt, explicit IV in 1.1+,
 *                       TLS padding with length byte
 *        SSL 3.0        MAC-then-encrypt with SSL3 padding (length byte is
 *                       the last byte only, the rest is arbitrary)
 *
 * Scope note, stated because it matters for security review: this header
 * provides the CRYPTOGRAPHIC record transform, not a handshake state machine.
 * It does not implement the PRF scheduling, key derivation, certificate
 * verification or extension negotiation.  Those live in aead_kdf.h,
 * aead_ecc.h, aead_pubkey.h and (for TLS 1.3) aead_kdf.h's schedule API.
 *
 * DEPRECATION POLICY (normative, cited): the registry records what IANA has
 * assigned, which includes many suites that no longer may be negotiated.
 * aead_tls_suite_status() reports the current normative status rather than
 * pretending the registry is a recommendation.  See RFC 8996 (TLS 1.0/1.1
 * deprecated), RFC 10015 (TLS 1.2 static RSA and finite-field DH deprecated),
 * RFC 7465 (RC4 MUST NOT be used) and RFC 9846 (current TLS 1.3).
 */

#ifndef AEAD_TLS_H
#define AEAD_TLS_H

#include "aead_common.h"
#include "aead_digest.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Registry                                                            */
/* ------------------------------------------------------------------ */

#define AEAD_TLS_VERSION_SSL3_0     0x0300u
#define AEAD_TLS_VERSION_TLS1_0     0x0301u
#define AEAD_TLS_VERSION_TLS1_1     0x0302u
#define AEAD_TLS_VERSION_TLS1_2     0x0303u
#define AEAD_TLS_VERSION_TLS1_3     0x0304u

/* Record content types (RFC 9846 s.5.1, formerly RFC 5246 s.6.2.1). */
#define AEAD_TLS_CT_CHANGE_CIPHER_SPEC  20u
#define AEAD_TLS_CT_ALERT               21u
#define AEAD_TLS_CT_HANDSHAKE           22u
#define AEAD_TLS_CT_APPLICATION_DATA    23u

/* Maximum plaintext fragment per record: 2^14 bytes (RFC 9846 s.5.1,
 * RFC 5246 s.6.2.1).  Larger input is AEAD_ERR_LENGTH_LIMIT, not silently
 * split, because splitting is a state-machine decision. */
#define AEAD_TLS_MAX_FRAGMENT           16384u

/* Largest protected record body this implementation will produce or accept.
 * 2^14 plaintext + 1 type byte + 16 tag, rounded up to cover the CBC case
 * (MAC 64 + padding 16 + explicit IV 16).  The header's own 5 bytes are not
 * included: the caller writes them. */
#define AEAD_TLS_MAX_RECORD_BODY        (AEAD_TLS_MAX_FRAGMENT + 128u)

/* Key exchange families appearing in registered suite names. */
typedef enum aead_tls_kex {
    AEAD_TLS_KEX_NONE = 0,
    AEAD_TLS_KEX_NULL,
    AEAD_TLS_KEX_RSA,
    AEAD_TLS_KEX_RSA_EXPORT,
    AEAD_TLS_KEX_DH_DSS,
    AEAD_TLS_KEX_DH_DSS_EXPORT,
    AEAD_TLS_KEX_DH_RSA,
    AEAD_TLS_KEX_DH_RSA_EXPORT,
    AEAD_TLS_KEX_DHE_DSS,
    AEAD_TLS_KEX_DHE_DSS_EXPORT,
    AEAD_TLS_KEX_DHE_RSA,
    AEAD_TLS_KEX_DHE_RSA_EXPORT,
    AEAD_TLS_KEX_DH_ANON,
    AEAD_TLS_KEX_DH_ANON_EXPORT,
    AEAD_TLS_KEX_ECDH_ECDSA,
    AEAD_TLS_KEX_ECDH_RSA,
    AEAD_TLS_KEX_ECDHE_ECDSA,
    AEAD_TLS_KEX_ECDHE_RSA,
    AEAD_TLS_KEX_ECDH_ANON,
    AEAD_TLS_KEX_PSK,
    AEAD_TLS_KEX_DHE_PSK,
    AEAD_TLS_KEX_PSK_DHE,
    AEAD_TLS_KEX_RSA_PSK,
    AEAD_TLS_KEX_ECDHE_PSK,
    AEAD_TLS_KEX_SRP_SHA,
    AEAD_TLS_KEX_SRP_SHA_RSA,
    AEAD_TLS_KEX_SRP_SHA_DSS,
    AEAD_TLS_KEX_KRB5,
    AEAD_TLS_KEX_KRB5_EXPORT,
    AEAD_TLS_KEX_ECCPWD,
    AEAD_TLS_KEX_GOSTR341112_256,
    AEAD_TLS_KEX_TLS13,
    AEAD_TLS_KEX_COUNT
} aead_tls_kex;

/* Bulk-cipher families appearing in registered suite names. */
typedef enum aead_tls_cipher {
    AEAD_TLS_CIPHER_NONE = 0,
    AEAD_TLS_CIPHER_NULL,
    AEAD_TLS_CIPHER_NULL_NULL,
    AEAD_TLS_CIPHER_AES_128_CBC,
    AEAD_TLS_CIPHER_AES_256_CBC,
    AEAD_TLS_CIPHER_AES_128_GCM,
    AEAD_TLS_CIPHER_AES_256_GCM,
    AEAD_TLS_CIPHER_AES_128_CCM,
    AEAD_TLS_CIPHER_AES_256_CCM,
    AEAD_TLS_CIPHER_AES_128_CCM_8,
    AEAD_TLS_CIPHER_AES_256_CCM_8,
    AEAD_TLS_CIPHER_CAMELLIA_128_CBC,
    AEAD_TLS_CIPHER_CAMELLIA_256_CBC,
    AEAD_TLS_CIPHER_CAMELLIA_128_GCM,
    AEAD_TLS_CIPHER_CAMELLIA_256_GCM,
    AEAD_TLS_CIPHER_ARIA_128_CBC,
    AEAD_TLS_CIPHER_ARIA_256_CBC,
    AEAD_TLS_CIPHER_ARIA_128_GCM,
    AEAD_TLS_CIPHER_ARIA_256_GCM,
    AEAD_TLS_CIPHER_SEED_CBC,
    AEAD_TLS_CIPHER_3DES_EDE_CBC,
    AEAD_TLS_CIPHER_DES_CBC,
    AEAD_TLS_CIPHER_DES40_CBC,
    AEAD_TLS_CIPHER_DES_CBC_40,
    AEAD_TLS_CIPHER_RC4_128,
    AEAD_TLS_CIPHER_RC4_40,
    AEAD_TLS_CIPHER_RC2_CBC_40,
    AEAD_TLS_CIPHER_IDEA_CBC,
    AEAD_TLS_CIPHER_CHACHA20_POLY1305,
    AEAD_TLS_CIPHER_SM4_GCM,
    AEAD_TLS_CIPHER_SM4_CCM,
    AEAD_TLS_CIPHER_ASCONAEAD128,
    AEAD_TLS_CIPHER_AEGIS_256,
    AEAD_TLS_CIPHER_AEGIS_128L,
    AEAD_TLS_CIPHER_KUZNYECHIK_CTR_OMAC,
    AEAD_TLS_CIPHER_MAGMA_CTR_OMAC,
    AEAD_TLS_CIPHER_28147_CNT_IMIT,
    AEAD_TLS_CIPHER_KUZNYECHIK_MGM_L,
    AEAD_TLS_CIPHER_MAGMA_MGM_L,
    AEAD_TLS_CIPHER_KUZNYECHIK_MGM_S,
    AEAD_TLS_CIPHER_MAGMA_MGM_S,
    AEAD_TLS_CIPHER_SHA256,
    AEAD_TLS_CIPHER_SHA384,
    AEAD_TLS_CIPHER_EMPTY_RENEGOTIATION_INFO,
    AEAD_TLS_CIPHER_FALLBACK,
    AEAD_TLS_CIPHER_COUNT
} aead_tls_cipher;

/* MAC / hash families appearing in registered suite names. */
typedef enum aead_tls_mac {
    AEAD_TLS_MAC_NONE = 0,
    AEAD_TLS_MAC_MD5,
    AEAD_TLS_MAC_SHA,
    AEAD_TLS_MAC_SHA256,
    AEAD_TLS_MAC_SHA384,
    AEAD_TLS_MAC_SHA512,
    AEAD_TLS_MAC_SM3,
    AEAD_TLS_MAC_ASCONHASH256,
    AEAD_TLS_MAC_SCSV,
    AEAD_TLS_MAC_COUNT
} aead_tls_mac;

/* One registry row.  Generated; treat every field as read-only. */
typedef struct aead_tls_suite_info {
    uint16_t        id;             /* the two-byte wire value             */
    const char     *name;           /* IANA registered name, never NULL    */
    aead_tls_kex    kex;
    aead_tls_cipher cipher;
    aead_tls_mac    mac;
    uint8_t         key_len;        /* bulk key bytes (0 = no encryption)  */
    uint8_t         tag_len;        /* AEAD tag, or HMAC output, in bytes  */
    uint8_t         block_len;      /* 1 for stream/AEAD                 */
    uint8_t         fixed_iv_len;   /* 1.3: full IV; 1.2 AEAD: salt; CBC: IV */
    uint8_t         explicit_len;   /* 1.2 AEAD: bytes carried in record   */
    uint8_t         is_aead;
    uint8_t         is_stream;
    uint8_t         is_tls13;
    uint8_t         recommended;    /* IANA "Recommended" = Y              */
    uint8_t         dtls_ok;        /* IANA "DTLS-OK" = Y                  */
} aead_tls_suite_info;

/* Number of registered concrete suites.  Never 0. */
AEAD_API size_t aead_tls_suite_count(void);

/* Row by index [0, count).  Returns NULL when out of range. */
AEAD_API const aead_tls_suite_info *aead_tls_suite_at(size_t index);

/* Row by two-byte wire id.  Returns NULL when IANA has not assigned it. */
AEAD_API const aead_tls_suite_info *aead_tls_suite_find(uint16_t id);

/* Convenience predicates; NULL-safe (NULL yields 0). */
AEAD_API int aead_tls_suite_is_aead(const aead_tls_suite_info *s);
AEAD_API int aead_tls_suite_is_tls13(const aead_tls_suite_info *s);
AEAD_API int aead_tls_suite_is_scsv(const aead_tls_suite_info *s);
AEAD_API uint8_t aead_tls_suite_tag_len(const aead_tls_suite_info *s);
AEAD_API uint8_t aead_tls_suite_nonce_len(const aead_tls_suite_info *s);

/* ------------------------------------------------------------------ */
/* Normative status                                                    */
/* ------------------------------------------------------------------ */

typedef enum aead_tls_status {
    AEAD_TLS_STATUS_OK = 0,          /* currently allowed                  */
    AEAD_TLS_STATUS_DEPRECATED,      /* must not be negotiated (cited)     */
    AEAD_TLS_STATUS_DISCOURAGED,     /* SHOULD NOT (cited)                 */
    AEAD_TLS_STATUS_NOT_A_CIPHER,    /* SCSV / signalling value            */
    AEAD_TLS_STATUS_UNASSIGNED
} aead_tls_status;

/*
 * Report the current normative status of a suite, with the reason string
 * citing the RFC that makes the statement.  `reason` may be NULL.
 *
 * The rules applied, each traceable to a document rather than to taste:
 *   RFC 7465  any RC4 suite                 -> DEPRECATED (MUST NOT)
 *   RFC 8996  TLS 1.0/1.1-only suites       -> DEPRECATED
 *   RFC 10015 TLS 1.2 static RSA kex        -> DEPRECATED (MUST NOT offer)
 *   RFC 10015 TLS 1.2 non-ephemeral FFDH    -> DEPRECATED (MUST NOT offer)
 *   RFC 10015 TLS 1.2 static ECDH suites    -> DISCOURAGED
 *   RFC 10015 TLS 1.2 ephemeral FFDH        -> DISCOURAGED
 *   RFC 9150  TLS_SHA256_SHA256/_SHA384     -> DEPRECATED (integrity only)
 *   NULL-encryption suites                  -> DEPRECATED
 *   3DES / DES / RC2 / IDEA / export-grade  -> DEPRECATED
 *   SCSV signalling values                  -> NOT_A_CIPHER
 * Everything else keeps status OK; this function is deliberately silent about
 * suites it cannot classify from the registry alone.
 */
AEAD_API aead_tls_status aead_tls_suite_status(const aead_tls_suite_info *s,
                                               const char **reason);

/*
 * 1 when the suite satisfies the TLS 1.2 profile that F:\tctp mandates:
 *   ECDHE key exchange, AEAD cipher (GCM / ChaCha20-Poly1305), ephemeral,
 *   no CBC, no RC4, no 3DES, no static RSA, no finite-field DH.
 * This is the machine-checkable form of that project's hard constraint, so a
 * profile violation is caught by a test rather than by review.
 */
AEAD_API int aead_tls_suite_meets_tctp_profile(const aead_tls_suite_info *s);

/* ------------------------------------------------------------------ */
/* Record layer                                                        */
/* ------------------------------------------------------------------ */

/*
 * Direction-separated keying material for one record-protection context.
 *
 *   key        bulk key, key_len bytes from the suite row
 *   iv         TLS 1.3: the per-direction IV (iv_len = suite fixed_iv_len)
 *              TLS 1.2 AEAD: the 4-byte fixed salt (iv_len = 4)
 *              TLS 1.2 and lower CBC: the initial IV (iv_len = block_len)
 *   mac_key    HMAC key for non-AEAD suites (mac_key_len bytes)
 */
typedef struct aead_tls_record_keys {
    const uint8_t  *key;
    size_t          key_len;
    const uint8_t  *iv;
    size_t          iv_len;
    const uint8_t  *mac_key;
    size_t          mac_key_len;
} aead_tls_record_keys;

/*
 * Record-protection context.  Opaque fixed-size storage so the caller can
 * place it anywhere; the size is part of the ABI.
 *
 * 640 bytes = the 384-byte expanded AEAD schedule (64-byte aligned, first
 * member) plus the raw key/IV/MAC material and scalars.  The implementation
 * has a compile-time assertion that its internal state fits, so this number
 * cannot silently become too small.
 */
#define AEAD_TLS_RECORD_CTX_BYTES   640u
#define AEAD_TLS_RECORD_CTX_ALIGN   64u

typedef struct aead_tls_record_ctx {
    AEAD_ALIGN(AEAD_TLS_RECORD_CTX_ALIGN) uint8_t opaque[AEAD_TLS_RECORD_CTX_BYTES];
} aead_tls_record_ctx;

/*
 * Initialise a record context.
 *
 * `version` selects the record format (AEAD_TLS_VERSION_*).  `suite` must be
 * a row from the registry; its cipher/kex/mac decide the layout.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_INVALID_ARG (version out of
 * range, or a suite whose bulk cipher this build cannot drive),
 * AEAD_ERR_KEY_LEN, AEAD_ERR_NOT_SUPPORTED.
 */
AEAD_API aead_status aead_tls_record_init(aead_tls_record_ctx *ctx,
                                          uint16_t version,
                                          const aead_tls_suite_info *suite,
                                          const aead_tls_record_keys *keys,
                                          uint64_t initial_seq);

/*
 * Encrypt one record.
 *
 * `content_type` is AEAD_TLS_CT_*.  `plaintext` is the fragment (no header).
 * `out` receives the full protected record BODY (everything after the 5-byte
 * TLS record header); the caller writes the header itself because the length
 * is not known until protection completes.
 *
 * For TLS 1.3 the inner plaintext is built here: content || type || zeros,
 * with the padding length chosen as 0.
 *
 * `out_cap` must be at least aead_tls_record_seal_bound(suite, pt_len).
 * `seq` is the record sequence number; the context does not own it so that a
 * caller can drive several records from one key without hidden state.
 *
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_BUFFER_TOO_SMALL,
 * AEAD_ERR_LENGTH_LIMIT, AEAD_ERR_STATE.
 */
AEAD_API aead_status aead_tls_record_seal(const aead_tls_record_ctx *ctx,
                                          uint64_t seq,
                                          uint8_t content_type,
                                          const uint8_t *aad_header,
                                          size_t aad_header_len,
                                          const uint8_t *plaintext,
                                          size_t plaintext_len,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len);

/*
 * Decrypt one record body.
 *
 * `body` is the protected record body (after the 5-byte header).
 * `out` receives the plaintext fragment.
 *
 * Authentication failure is AEAD_ERR_AUTH_FAILED and MUST be indistinguishable
 * from a padding failure: every failure path takes the same amount of work
 * and returns the same code, so a caller cannot turn this into a padding
 * oracle.  That is why there is no separate "bad padding" status.
 *
 * `out_type` receives the recovered content type.  For TLS 1.3 it comes from
 * the inner plaintext; for earlier versions it is the header type passed in
 * via `aad_header` and is returned unchanged.
 */
AEAD_API aead_status aead_tls_record_open(const aead_tls_record_ctx *ctx,
                                          uint64_t seq,
                                          const uint8_t *aad_header,
                                          size_t aad_header_len,
                                          const uint8_t *body, size_t body_len,
                                          uint8_t *out, size_t out_cap,
                                          size_t *out_len,
                                          uint8_t *out_type);

/*
 * Worst-case protected-body length for a plaintext of `plaintext_len` bytes.
 * Never underestimates; a caller that allocates this much can always seal.
 * Returns 0 when the suite pointer is NULL or the length would overflow.
 */
AEAD_API size_t aead_tls_record_seal_bound(const aead_tls_suite_info *suite,
                                           size_t plaintext_len);

/*
 * Zeroise a record context.  Idempotent; safe on an already-cleared context.
 */
AEAD_API void aead_tls_record_clear(aead_tls_record_ctx *ctx);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* AEAD_TLS_H */
