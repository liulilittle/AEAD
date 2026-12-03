/*
 * aead_arm_internal.h -- declarations shared by the AArch64 translation units
 * in src/arm.
 *
 * NOT installed and NOT part of the ABI.  It exists so that aes_ce.c can build
 * the single aead_backend_ops table out of kernels that live in sibling files,
 * and so tests/arm can call the individual kernels directly instead of only
 * going through the dispatcher (a kernel that is wrong in the same way as the
 * dispatcher would otherwise be invisible).
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_ARM_INTERNAL_H
#define AEAD_ARM_INTERNAL_H

#include "../core/aead_internal.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Backend table                                                       */
/* ------------------------------------------------------------------ */

/* AES CE + PMULL GHASH + SM4E, the AArch64 crypto-extension backend.  Every
 * member is non-NULL; kernels whose CPU feature is absent degrade internally
 * to the portable implementation rather than exposing a NULL slot. */
extern const aead_backend_ops aead_neon_ops;

/* ------------------------------------------------------------------ */
/* SM4 (ARMv8.4-A FEAT_SM4)                                            */
/* ------------------------------------------------------------------ */

/* 1 when the CPU advertises FEAT_SM4 (HWCAP_SM4) AND this build can encode
 * SM4E.  The kernels below consult it on every call; when it is 0 they run the
 * portable SM4 and never execute the instruction. */
int aead_arm_has_sm4(void);

void aead_sm4_encrypt_block_neon(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk);
void aead_sm4_decrypt_block_neon(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk);
void aead_sm4_ctr_neon(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk);

/* ------------------------------------------------------------------ */
/* GHASH (PMULL)                                                       */
/* ------------------------------------------------------------------ */

/* Same contract as aead_ghash_soft(): acc = GHASH_h(acc || data).  `len` need
 * not be a multiple of 16; the tail is zero-padded exactly like the portable
 * kernel. */
void aead_ghash_pmull(uint8_t acc[16], const uint8_t *h, const uint8_t *data,
                      size_t len);

/* ------------------------------------------------------------------ */
/* ChaCha20 (NEON)                                                     */
/* ------------------------------------------------------------------ */

/*
 * 4-way ChaCha20 keystream XOR (chacha20_neon.c).  Advanced SIMD is mandatory
 * in AArch64, so no runtime gate is needed: the kernel is baseline-clean.
 */
void aead_chacha20_xor_neon(uint8_t *out, const uint8_t *in, size_t len,
                            const uint8_t key[32], const uint8_t nonce[12],
                            uint32_t counter);

/* ------------------------------------------------------------------ */
/* Poly1305 (NEON)                                                     */
/* ------------------------------------------------------------------ */

/* Same contract as aead_poly1305_soft(): one-shot tag over `msg`, `key` is
 * r || s (32 bytes), `msg` may be NULL when len == 0.  Vectorises the 5x5 limb
 * convolution: lanes (d0..d3) accumulate as constant rv[k] vectors, d4 stays
 * scalar, so 20 of the 25 products are done by UMULL/VMLAL. */
void aead_poly1305_neon(uint8_t tag[16], const uint8_t key[32],
                        const uint8_t *msg, size_t len);

/* ------------------------------------------------------------------ */
/* ARIA (AES-CE S-boxes, NEON bytesliced)                              */
/* ------------------------------------------------------------------ */

/* Same contract as aead_aria_blocks_fn: `rk` is the 12/14/16-round schedule
 * (ek for encryption, dk for decryption), `nblocks` is the number of whole
 * 16-byte blocks, and the return value is the number of blocks consumed (a
 * whole multiple of 16). */
size_t aead_aria_neon_blocks(uint8_t *out, const uint8_t *in, size_t nblocks,
                             const uint8_t *rk, unsigned rounds);

/* ------------------------------------------------------------------ */
/* Camellia (AES-CE S-boxes, NEON bytesliced)                          */
/* ------------------------------------------------------------------ */

/* Same contract as aead_camellia_blocks_fn: `rk` is the 64-bit big-endian
 * encryption schedule from aead_camellia_expand_key(); `rounds` is 18 or 24. */
size_t aead_camellia_neon_blocks(uint8_t *out, const uint8_t *in,
                                 size_t nblocks, const uint8_t *rk,
                                 unsigned rounds);

/* ------------------------------------------------------------------ */
/* SEED (AES-CE S-boxes, NEON bytesliced)                              */
/* ------------------------------------------------------------------ */

/* Same contract as aead_seed_blocks_fn: `rk` is the host-order uint32_t[32]
 * schedule (already reversed by the caller for decryption), `rounds` is 16. */
size_t aead_seed_neon_blocks(uint8_t *out, const uint8_t *in, size_t nblocks,
                             const uint32_t *rk, unsigned rounds);

/* ------------------------------------------------------------------ */
/* Bulk AES-XTS (CE)                                                   */
/* ------------------------------------------------------------------ */

/* Same contract as aead_xts_bulk_fn: `len` is a multiple of 16, `tweak` is the
 * tweak for the first block and is advanced in place past the last block
 * processed, `decrypt` selects E or D for the data transform, and `in == out`
 * is legal.  AES-XTS is parallel, so this encrypts eight blocks at a time. */
void aead_xts_ce_bulk(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t tweak[16], const uint8_t *rk, unsigned rounds,
                      int decrypt);

/* Same contract as aead_gcm_fused_fn: `len` is a multiple of 512, `ctr` is the
 * counter block for the first block and is advanced in place, `acc` is the
 * running GHASH state in plain byte order and is updated in place, `h` is the
 * hash subkey, and `decrypt` selects E or D for the data transform.  GHASH
 * consumes the ciphertext, so `in == out` is safe. */
void aead_gcm_ce_fused(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk, unsigned rounds,
                       int decrypt, uint8_t acc[16], const uint8_t *h);

/* ------------------------------------------------------------------ */
/* Self-test                                                           */
/* ------------------------------------------------------------------ */

/*
 * Runs the NEON backend's own known-answer vectors through aead_neon_ops and
 * returns AEAD_OK only when every vector matches.  Implemented in selftest.c,
 * which is compiled without ISA flags: it only calls through the function
 * pointers, so it cannot execute an instruction the CPU lacks.
 *
 * This is what aead_backend_selftest(NEON) and aead_selftest_all() must use;
 * until it existed they returned AEAD_ERR_NOT_SUPPORTED for every accelerated
 * id, which made aead_selftest_all() fail the moment a real table landed.
 */
aead_status aead_arm_selftest(void);

/* ------------------------------------------------------------------ */
/* SVE / SVE2 (sve2_kernels.c)                                        */
/* ------------------------------------------------------------------ */

/*
 * Runtime feature probes.  aead_arm_sve_available() reports HWCAP SVE;
 * aead_arm_sve2_available() reports HWCAP2 SVE2.  Both return 0 on non-Linux
 * or non-AArch64 builds, where the HWCAP bits have different meanings.
 */
int aead_arm_sve_available(void);
int aead_arm_sve2_available(void);

/*
 * ChaCha20 reference entry in the SVE2 translation unit (sve2_kernels.c).
 *
 * This is the SCALAR reference, not a vectorised kernel: it runs
 * chacha20_block_core() block by block on uint32_t and executes no SVE
 * instruction (the name is historical -- the file is compiled with
 * -march=armv8.2-a+sve2).  It is deliberately NOT wired into aead_neon_ops:
 * a scalar routine cannot beat the 4-way NEON kernel, so dispatching to it
 * would only select a slower path.  It exists as a differential reference for
 * the NEON kernel and is exercised directly by tests/arm.
 *
 * Contract: key and nonce are pre-split into little-endian 32-bit words, and
 * `counter` is the block counter of the first 64-byte block this call
 * produces.
 */
void aead_arm_sve2_chacha20(uint8_t *out, const uint8_t *in, size_t len,
                            const uint32_t key[8], const uint32_t nonce[3],
                            uint32_t counter);

/*
 * The SVE vector width expressed in 64-byte block units: svcntw() * 64.
 *
 * This is NOT a grouping unit of aead_arm_sve2_chacha20(): that kernel is the
 * scalar reference (see its definition) and has no group structure at all.  The
 * function reports a property of the CPU, not of the kernel, and nothing in the
 * library uses it.
 */
size_t aead_arm_sve2_chacha20_group_bytes(void);

/*
 * SVE2 SHA-256 (sve2_kernels.c).  `state` is the 32-byte big-endian chaining
 * value; each call compresses exactly `nblocks` 64-byte blocks.  This is a
 * direct kernel entry point, NOT a dispatch slot: the ARMCE kernel
 * (aead_sha256_ce_blocks) stays the wired acceleration.
 */
void aead_arm_sve2_sha256_blocks(uint8_t state[32], const uint8_t *data,
                                 size_t nblocks);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_ARM_INTERNAL_H */
