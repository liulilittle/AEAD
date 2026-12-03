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

/* PowerPC64LE: hardware AES (vcipher/vncipher), vpmsumd GHASH, VSX ChaCha20. */
extern const aead_backend_ops aead_ppc64le_ops;

/* s390x: CPACF AES (KM/KMC/KMCTR) + VX ChaCha20 (four blocks in parallel).
 * GHASH and Poly1305 are portable: CPACF has no standalone GF(2^128) multiply
 * and no ChaCha/Poly1305 function code. */
extern const aead_backend_ops aead_s390x_ops;

/* MIPS64: MSA AES kernels (result-checking runtime probe, SIGILL-class fallback)
 * + portable GHASH/ChaCha20/Poly1305. */
extern const aead_backend_ops aead_mips64_ops;

/* LoongArch64: LSX AES kernels + LSX ChaCha20 (four blocks in parallel).
 * GHASH and Poly1305 are portable: LoongArch has no carry-less multiply and
 * no integer multiply that shortens Poly1305. */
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

/*
 * GHASH in GCM bit order, built on vpmsumd (POWER8 carry-less multiply).
 * Semantics are identical to aead_ghash_soft(): for each full 16-byte block,
 * acc = (acc ^ block) * H, and a trailing partial block is zero-padded.
 */
void aead_ppc_ghash(uint8_t acc[16], const uint8_t *h, const uint8_t *data,
                    size_t len);

/* ------------------------------------------------------------------ */
/* s390x hardware AES/KMC (s390x.c)                                   */
/* ------------------------------------------------------------------ */

void aead_s390x_aes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                  const uint8_t *rk, unsigned rounds);
void aead_s390x_aes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                  const uint8_t *rk, unsigned rounds);
void aead_s390x_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                        uint8_t ctr[16], const uint8_t *rk, unsigned rounds);
void aead_s390x_aes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                                uint8_t iv[16], const uint8_t *rk,
                                unsigned rounds);
void aead_s390x_aes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                                uint8_t iv[16], const uint8_t *rk,
                                unsigned rounds);
void aead_s390x_ghash(uint8_t acc[16], const uint8_t *h,
                      const uint8_t *data, size_t len);
void aead_s390x_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                             const uint8_t key[32], const uint8_t nonce[12],
                             uint32_t counter);
void aead_s390x_poly1305(uint8_t tag[16], const uint8_t key[32],
                         const uint8_t *msg, size_t len);

/* ------------------------------------------------------------------ */
/* RISC-V 64 (riscv64.c)                                              */
/* ------------------------------------------------------------------ */

void aead_riscv64_aes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                    const uint8_t *rk, unsigned rounds);
void aead_riscv64_aes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                    const uint8_t *rk, unsigned rounds);
void aead_riscv64_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                          uint8_t ctr[16], const uint8_t *rk,
                          unsigned rounds);
void aead_riscv64_aes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                                  uint8_t iv[16], const uint8_t *rk,
                                  unsigned rounds);
void aead_riscv64_aes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                                  uint8_t iv[16], const uint8_t *rk,
                                  unsigned rounds);
void aead_riscv64_ghash(uint8_t acc[16], const uint8_t *h,
                        const uint8_t *data, size_t len);
void aead_riscv64_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                               const uint8_t key[32], const uint8_t nonce[12],
                               uint32_t counter);
void aead_riscv64_poly1305(uint8_t tag[16], const uint8_t key[32],
                           const uint8_t *msg, size_t len);

/*
 * RVV ChaCha20 lives in riscv64_rvv.c, the one SP4 translation unit compiled
 * with a vector -march.  It always defines this symbol: when the build did not
 * enable RVV the body is the portable kernel, so the dispatch table can name
 * it unconditionally.
 */
void aead_riscv64_rvv_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                                   const uint8_t key[32],
                                   const uint8_t nonce[12], uint32_t counter);

/* ------------------------------------------------------------------ */
/* MIPS64 (mips64.c)                                                  */
/* ------------------------------------------------------------------ */

void aead_mips64_aes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                   const uint8_t *rk, unsigned rounds);
void aead_mips64_aes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                   const uint8_t *rk, unsigned rounds);
void aead_mips64_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                         uint8_t ctr[16], const uint8_t *rk,
                         unsigned rounds);
void aead_mips64_aes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                                 uint8_t iv[16], const uint8_t *rk,
                                 unsigned rounds);
void aead_mips64_aes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                                 uint8_t iv[16], const uint8_t *rk,
                                 unsigned rounds);
void aead_mips64_ghash(uint8_t acc[16], const uint8_t *h,
                       const uint8_t *data, size_t len);
void aead_mips64_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                              const uint8_t key[32], const uint8_t nonce[12],
                              uint32_t counter);
void aead_mips64_poly1305(uint8_t tag[16], const uint8_t key[32],
                          const uint8_t *msg, size_t len);

/* ------------------------------------------------------------------ */
/* LoongArch64 (loongarch64.c)                                        */
/* ------------------------------------------------------------------ */

void aead_loongarch_aes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                      const uint8_t *rk, unsigned rounds);
void aead_loongarch_aes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                      const uint8_t *rk, unsigned rounds);
void aead_loongarch_aes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                            uint8_t ctr[16], const uint8_t *rk,
                            unsigned rounds);
void aead_loongarch_aes_cbc_encrypt(uint8_t *out, const uint8_t *in,
                                    size_t len, uint8_t iv[16],
                                    const uint8_t *rk, unsigned rounds);
void aead_loongarch_aes_cbc_decrypt(uint8_t *out, const uint8_t *in,
                                    size_t len, uint8_t iv[16],
                                    const uint8_t *rk, unsigned rounds);
void aead_loongarch_ghash(uint8_t acc[16], const uint8_t *h,
                          const uint8_t *data, size_t len);
void aead_loongarch_chacha20_xor(uint8_t *out, const uint8_t *in, size_t len,
                                 const uint8_t key[32], const uint8_t nonce[12],
                                 uint32_t counter);
void aead_loongarch_poly1305(uint8_t tag[16], const uint8_t key[32],
                             const uint8_t *msg, size_t len);

/* ------------------------------------------------------------------ */
/* Native vector ChaCha20                                              */
/* ------------------------------------------------------------------ */

/*
 * PowerPC64LE VSX (ppc64le.c): four blocks in parallel, one VSX instruction
 * per ChaCha operation.  The other SP4 backends publish the portable
 * aead_chacha20_xor() for this slot.  A 4-way scalar interleaved variant was
 * tried and is not published: it needs SIMD to win, and these ISAs do not have
 * a usable vector ChaCha in this tree.
 *
 * Re-measure with tests/sp4/bench_sp4, which prints one ChaCha20 line per
 * backend.  On the portable slots that line reads ratio 1.00x by construction;
 * on ppc64le it reads above 1.00x because vcipher-side VSX is doing the work.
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
