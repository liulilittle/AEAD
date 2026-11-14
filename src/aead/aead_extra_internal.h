/*
 * aead_extra_internal.h -- private declarations for the extra AEAD family.
 *
 * NOT installed and NOT part of the ABI.  The public contract is
 * include/aead/aead_aead_extra.h; this header only lets aead_aegis.c call the
 * implementations that live in aead_xaes.c and aead_ascon.c with a prototype in
 * scope (the project builds with -Wmissing-prototypes -Werror).
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_EXTRA_INTERNAL_H
#define AEAD_EXTRA_INTERNAL_H

#include <aead/aead_aead_extra.h>

#ifdef __cplusplus
extern "C" {
#endif

/* XAES-256-GCM (C2SP), implemented in aead_xaes.c. */
aead_status aead_extra_xaes_seal(const uint8_t *key, size_t key_len,
                                 const uint8_t *nonce, size_t nonce_len,
                                 const uint8_t *aad, size_t aad_len,
                                 const uint8_t *in, size_t in_len,
                                 uint8_t *out, size_t out_cap,
                                 uint8_t *tag, size_t tag_len);
aead_status aead_extra_xaes_open(const uint8_t *key, size_t key_len,
                                 const uint8_t *nonce, size_t nonce_len,
                                 const uint8_t *aad, size_t aad_len,
                                 const uint8_t *in, size_t in_len,
                                 uint8_t *out, size_t out_cap,
                                 const uint8_t *tag, size_t tag_len);

/* Ascon-AEAD128 (NIST SP 800-232), implemented in aead_ascon.c. */
aead_status aead_extra_ascon_seal(const uint8_t *key, size_t key_len,
                                  const uint8_t *nonce, size_t nonce_len,
                                  const uint8_t *aad, size_t aad_len,
                                  const uint8_t *in, size_t in_len,
                                  uint8_t *out, size_t out_cap,
                                  uint8_t *tag, size_t tag_len);
aead_status aead_extra_ascon_open(const uint8_t *key, size_t key_len,
                                  const uint8_t *nonce, size_t nonce_len,
                                  const uint8_t *aad, size_t aad_len,
                                  const uint8_t *in, size_t in_len,
                                  uint8_t *out, size_t out_cap,
                                  const uint8_t *tag, size_t tag_len);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_EXTRA_INTERNAL_H */
