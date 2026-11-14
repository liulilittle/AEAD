/*
 * aead_any_internal.h -- the per-mode vtable behind aead_any_stream.
 *
 * NOT installed and NOT part of the ABI.  aead_any_stream is a 576-byte union,
 * so every per-mode function is called through a void* here and the mode is
 * latched in the context header by the caller.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_ANY_INTERNAL_H
#define AEAD_ANY_INTERNAL_H

#include "aead_modes_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

aead_status aead_gcm_any_init(void *st, const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              size_t aad_len, int aad_len_known, size_t msg_len,
                              int msg_len_known, size_t tag_len, int decrypt);
aead_status aead_gcm_any_aad(void *st, const uint8_t *aad, size_t len);
aead_status aead_gcm_any_update(void *st, const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_gcm_any_final_encrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, uint8_t *tag,
                                       size_t tag_len);
aead_status aead_gcm_any_final_decrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, const uint8_t *tag,
                                       size_t tag_len);
void aead_gcm_any_clear(void *st);

aead_status aead_ccm_any_init(void *st, const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              size_t aad_len, int aad_len_known, size_t msg_len,
                              int msg_len_known, size_t tag_len, int decrypt);
aead_status aead_ccm_any_aad(void *st, const uint8_t *aad, size_t len);
aead_status aead_ccm_any_update(void *st, const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_ccm_any_final_encrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, uint8_t *tag,
                                       size_t tag_len);
aead_status aead_ccm_any_final_decrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, const uint8_t *tag,
                                       size_t tag_len);
void aead_ccm_any_clear(void *st);

aead_status aead_eax_any_init(void *st, const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              size_t aad_len, int aad_len_known, size_t msg_len,
                              int msg_len_known, size_t tag_len, int decrypt);
aead_status aead_eax_any_aad(void *st, const uint8_t *aad, size_t len);
aead_status aead_eax_any_update(void *st, const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_eax_any_final_encrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, uint8_t *tag,
                                       size_t tag_len);
aead_status aead_eax_any_final_decrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, const uint8_t *tag,
                                       size_t tag_len);
void aead_eax_any_clear(void *st);

aead_status aead_ocb_any_init(void *st, const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              size_t aad_len, int aad_len_known, size_t msg_len,
                              int msg_len_known, size_t tag_len, int decrypt);
aead_status aead_ocb_any_aad(void *st, const uint8_t *aad, size_t len);
aead_status aead_ocb_any_update(void *st, const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_ocb_any_final_encrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, uint8_t *tag,
                                       size_t tag_len);
aead_status aead_ocb_any_final_decrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, const uint8_t *tag,
                                       size_t tag_len);
void aead_ocb_any_clear(void *st);

aead_status aead_ccp_any_init(void *st, const uint8_t key[32],
                              const uint8_t *nonce, size_t nonce_len,
                              size_t aad_len, int aad_len_known, size_t msg_len,
                              int msg_len_known, int decrypt);
aead_status aead_ccp_any_aad(void *st, const uint8_t *aad, size_t len);
aead_status aead_ccp_any_update(void *st, const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len);
aead_status aead_ccp_any_final_encrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, uint8_t *tag,
                                       size_t tag_len);
aead_status aead_ccp_any_final_decrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, const uint8_t *tag,
                                       size_t tag_len);
void aead_ccp_any_clear(void *st);

/* The 576-byte union is only large enough for these four modes; SIV and
 * GCM-SIV are one-shot only and CCM is 512 bytes, so all five fit. */
aead_status aead_any_vtable(aead_mode mode, aead_ctx_kind *kind,
                            size_t *ctx_bytes, int *has_stream);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_ANY_INTERNAL_H */
