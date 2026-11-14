






































                                const uint8_t *ctx, size_t ctx_len);
aead_status aead_ed448_verify    (const uint8_t pub[57], const uint8_t *msg, size_t msg_len,
                                  const uint8_t sig[114]);
aead_status aead_ed448_verify_ctx(const uint8_t pub[57], const uint8_t *msg, size_t msg_len,
                                  const uint8_t sig[114],
                                  const uint8_t *ctx, size_t ctx_len);

/* Ed448ph: the prehashed variant (RFC 8032 §5.2) */
aead_status aead_ed448ph_sign      (uint8_t sig[114], const uint8_t seed[57],
                                    const uint8_t pub[57], const uint8_t *msg, size_t msg_len);
aead_status aead_ed448ph_sign_ctx  (uint8_t sig[114], const uint8_t seed[57],
                                    const uint8_t pub[57], const uint8_t *msg, size_t msg_len,
                                    const uint8_t *ctx, size_t ctx_len);
aead_status aead_ed448ph_verify    (const uint8_t pub[57], const uint8_t *msg, size_t msg_len,
                                    const uint8_t sig[114]);
aead_status aead_ed448ph_verify_ctx(const uint8_t pub[57], const uint8_t *msg, size_t msg_len,
                                    const uint8_t sig[114],
                                    const uint8_t *ctx, size_t ctx_len);
```

