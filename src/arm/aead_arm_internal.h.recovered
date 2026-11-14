




































































 */
void aead_chacha20_xor_neon(uint8_t *out, const uint8_t *in, size_t len,
                            const uint8_t key[32], const uint8_t nonce[12],
                            uint32_t counter);

/*
 * SVE2 ChaCha20 (sve2_kernels.c).  Same contract as the NEON kernel but the key
 * and nonce are pre-split into little-endian 32-bit words, and `counter` is the
 * block counter of the first 64-byte block this call produces (identical
 * semantics to aead_chacha20_xor_neon()).
 *
 * aead_arm_sve2_available() reports HWCAP2 SVE2, and
 * aead_arm_sve2_chacha20_group_bytes() reports one svcntw()*64 block group.
 * Both are consulted by aead_chacha20_xor_arm(), which is what the backend
 * table publishes, so the SVE2 instruction never executes on a CPU without
 * SVE2, and short buffers stay on the 4-way NEON kernel.
 */
void aead_arm_sve2_chacha20(uint8_t *out, const uint8_t *in, size_t len,
                            const uint32_t key[8], const uint32_t nonce[3],
                            uint32_t counter);
int aead_arm_sve2_available(void);

/* One SVE block group in bytes: svcntw() * 64.  Only meaningful when
 * SVE2 SHA-256 (sve2_kernels.c).  `state` is the 32-byte big-endian chaining
 * value; each call compresses exactly `nblocks` 64-byte blocks.  This is a
 * direct kernel entry point, NOT a dispatch slot: the ARMCE kernel
 * (aead_sha256_ce_blocks) stays the wired acceleration and the digest
 * Runtime-gated entry point published in the ChaCha20 slot of aead_neon_ops.
 * Picks SVE2 when the CPU has it and the length covers at least one full SVE
 * block group, otherwise the NEON kernel.  The probe result is cached once.
 */
void aead_arm_sve2_sha256_blocks(uint8_t state[32], const uint8_t *data,
                           const uint8_t key[32], const uint8_t nonce[12],
                           uint32_t counter);
/* One SVE block group in bytes: svcntw() * 64.  Only meaningful when
 * aead_arm_sve2_available() is 1 (svcntw is itself an SVE instruction). */
/* Poly1305 (NEON)                                                     */
/* ------------------------------------------------------------------ */
/*
 * Runtime-gated entry point published in the ChaCha20 slot of aead_neon_ops.
 * Picks SVE2 when the CPU has it and the length covers at least one full SVE
 * block group, otherwise the NEON kernel.  The probe result is cached once.
 */
void aead_chacha20_xor_arm(uint8_t *out, const uint8_t *in, size_t len,
                           const uint8_t key[32], const uint8_t nonce[12],
                           uint32_t counter);

/* ------------------------------------------------------------------ */
/* Poly1305 (NEON)                                                     */
/* ------------------------------------------------------------------ */

/* Same contract as aead_poly1305_soft(): one-shot tag over `msg`, `key` is
 * r || s (32 bytes), `msg` may be NULL when len == 0.  Vectorises the 5x5 limb
 * convolution: lanes (d0..d3) accumulate as constant rv[k] vectors, d4 stays
 * scalar, so 20 of the 25 products are done by UMULL/VMLAL. */
