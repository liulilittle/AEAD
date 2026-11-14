








































































































































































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
