

















































































































#define AEAD_SIV_KEY_BYTES          832u
#define AEAD_SIV_KEY_ALIGN          64u

typedef struct aead_siv_key {
    AEAD_ALIGN(AEAD_SIV_KEY_ALIGN) uint8_t opaque[AEAD_SIV_KEY_BYTES];
} aead_siv_key;

/*
 *   cipher    AEAD_CIPHER_AES_128/_192/_256.  SM4 is AEAD_ERR_NOT_SUPPORTED
 *             (no standardised SM4-SIV).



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
































































































































































#define AEAD_OCB_KEY_BLOCK_BUDGET   ((((uint64_t)1) << 48) - 1u)
#define AEAD_OCB_MAX_NONCE_BYTES    15u

#define AEAD_SIV_MAX_BYTES          ((((uint64_t)1) << 36) - 16u)  /* RFC 5297 s2.6 */
#define AEAD_CCM_MAX_BYTES          (~(uint64_t)0)
#define AEAD_CCM_MAX_BYTES_FOR_L(L) \
    ((~(uint64_t)0) >> (64u - 8u * (unsigned)(L)))
#define AEAD_CCP_MAX_BYTES          ((((uint64_t)1) << 38) - 64u)

/* 1 when tag_len is structurally allowed for mode. */
