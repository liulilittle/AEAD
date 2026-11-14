/*
 * aead_sp4_internal.h -- private declarations for the SP4 new-ISA backends.
 *
 * NOT installed and NOT part of the ABI.  Mirrors src/arm/aead_arm_internal.h:
 * the accelerated translation units are compiled with the exact ISA flags their
 * instructions need (CMakeLists.txt maps each file name to those flags), and
 * this header only declares the symbols so the tables in src/sp4/sp4_ops.c and
 * the tests can reach them without being compiled for the same ISA level.
 *
 * Design note (why the tables may hold NULL): a backend that does not
 * accelerate a primitive publishes NULL for that slot and the dispatcher falls
 * back to the portable kernel (aead_internal.h).  A backend therefore never
 * has to implement every primitive; it implements the ones its ISA makes
 * faster and leaves the rest to soft.  That is the honest shape of "no
 * optimisation space" for a single ISA: accelerate what the hardware wins at.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_SP4_INTERNAL_H
#define AEAD_SP4_INTERNAL_H

#include "../core/aead_internal.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Backend tables                                                      */
/* ------------------------------------------------------------------ */

/* RISC-V 64: scalar 4-way interleaved AES + portable ChaCha20 (no RVV kernel
 * published; the id is gated on the V extension, not on a vector kernel). */
extern const aead_backend_ops aead_riscv64_ops;

/* PowerPC64LE: hardware AES (vcipher/vncipher) + VSX ChaCha20.  GHASH is the
 * portable aead_ghash_soft (vpmsumd is not implemented). */
extern const aead_backend_ops aead_ppc64le_ops;

/* s390x: scalar 4-way interleaved AES + portable ChaCha20 (no KVX/KDSA kernel
 * published; the id is gated on the vector facility, not on a vector kernel). */
extern const aead_backend_ops aead_s390x_ops;

/* MIPS64: scalar 4-way interleaved AES + portable ChaCha20 (no MSA kernel
 * published). */
extern const aead_backend_ops aead_mips64_ops;

/* LoongArch64: scalar 4-way interleaved AES + portable ChaCha20 (no LSX/LASX
 * kernel published). */
extern const aead_backend_ops aead_loongarch_ops;

/* ------------------------------------------------------------------ */
/* Shared constant-time interleaved AES (scalar, all ISAs)             */
/* ------------------------------------------------------------------ */

/*
 * Four independent blocks per round, computed with the same table-free
 * arithmetic S-box as aead_aes_encrypt_block_soft().  The dependency chain of
 * one block is unchanged; running four blocks side by side hides the latency
 * of the GF(2^8) inverse, which is the dominant cost of the portable path.
 * The result is byte-identical to the portable kernel for every key length.
 */
void aead_sp4_aes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                const uint8_t *rk, unsigned rounds);
void aead_sp4_aes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                const uint8_t *rk, unsigned rounds);
void aead_sp4_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t ctr[16], const uint8_t *rk, unsigned rounds);
void aead_sp4_aes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                              uint8_t iv[16], const uint8_t *rk,
                              unsigned rounds);
void aead_sp4_aes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                              uint8_t iv[16], const uint8_t *rk,
                              unsigned rounds);

/* ------------------------------------------------------------------ */
/* PowerPC64LE hardware AES + VSX ChaCha20 (ppc64le.c)                 */
/* ------------------------------------------------------------------ */

void aead_ppc_aes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                const uint8_t *rk, unsigned rounds);
void aead_ppc_aes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                const uint8_t *rk, unsigned rounds);
void aead_ppc_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t ctr[16], const uint8_t *rk, unsigned rounds);
void aead_ppc_aes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                              uint8_t iv[16], const uint8_t *rk,
                              unsigned rounds);
void aead_ppc_aes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                              uint8_t iv[16], const uint8_t *rk,
                              unsigned rounds);

/* ------------------------------------------------------------------ */
/* Native vector ChaCha20                                              */
/* ------------------------------------------------------------------ */

/*
 * PowerPC64LE VSX (ppc64le.c): four blocks in parallel, one VSX instruction
 * per ChaCha operation.  The other SP4 backends publish the portable
 * aead_chacha20_xor() for this slot: their 4-way scalar interleaved variant
 * measured *slower* than the portable kernel under qemu (no SIMD benefit), so
 * it is not published.  See build/sp4-<isa>/REPORT.md.
 */
void aead_ppc_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                           const uint8_t key[32], const uint8_t nonce[12],
                           uint32_t counter);

/* ------------------------------------------------------------------ */
/* Self-test                                                           */
/* ------------------------------------------------------------------ */

/*
 * Runs every SP4 backend's known-answer vectors through its published table
 * and returns AEAD_OK only when every vector matches.  Implemented in
 * sp4_selftest.c, which is compiled WITHOUT ISA flags: it only calls through
 * the function pointers, so it cannot execute an instruction the CPU lacks.
 */
aead_status aead_sp4_selftest(aead_backend backend);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_SP4_INTERNAL_H */
