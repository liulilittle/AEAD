






























































































































































 * function family selects the transcript.  The seed/pub mismatch check, the
 * strict verification rules and the context rules are identical to Ed448.
 *
 * `msg` may be NULL only when `msg_len` is zero.
 */
AEAD_API aead_status aead_ed448ph_sign(
    uint8_t sig[AEAD_ED448_SIG_BYTES],
    const uint8_t seed[AEAD_ED448_SEED_BYTES],
    const uint8_t pub[AEAD_ED448_PUB_BYTES],
    const uint8_t *msg, size_t msg_len);

/* Ed448ph with dom4(1, ctx). */
AEAD_API aead_status aead_ed448ph_sign_ctx(
    uint8_t sig[AEAD_ED448_SIG_BYTES],
    const uint8_t seed[AEAD_ED448_SEED_BYTES],
    const uint8_t pub[AEAD_ED448_PUB_BYTES],
    const uint8_t *msg, size_t msg_len,
    const uint8_t *ctx, size_t ctx_len);

/* Verify an Ed448ph signature with the empty context. */
