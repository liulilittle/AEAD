/*
 * aead_x86_internal.h -- private declarations shared by the x86-64 kernels.
 *
 * NOT installed and NOT part of the ABI.  Every accelerated translation unit
 * is compiled with the exact -m flags its instructions need (CMakeLists.txt
 * maps the file-name suffix to those flags); this header only declares the
 * symbols so the tables in aead_dispatch.c and the self-test can reach them
 * without the callers being compiled for the same ISA level.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_X86_INTERNAL_H
#define AEAD_X86_INTERNAL_H

#include "../core/aead_internal.h"

#include <stddef.h>
#include <stdint.h>

/*
 * Per-KERNEL-INVOCATION counter (aead_cpu.h): "Incremented inside each kernel
 * body, not at context creation, so a dispatcher that latches VAES and calls
 * the portable kernel does NOT increment the VAES entry (shared defect S1)."
 *
 * aead_dispatch.c wraps the portable kernels in counting shims for the same
 * reason.  The accelerated kernels live here, so they increment their own
 * entry at the top of the body.  In a shipped build the macro expands to
 * nothing: no atomic, no table, no cost.
 *
 * WHERE THE COUNTER LIVES, AND WHY IT IS NOT INSIDE THE KERNEL
 * -----------------------------------------------------------
 * The increment is emitted by the per-table shims in x86_ops.c, not by the
 * kernel bodies.  Several kernels are published by more than one table (the
 * AES-NI single-block code backs AESNI and AVX2; the 512-bit VAES kernels back
 * AVX512 and GFNI; the portable SM4 kernels back every table except GFNI).  A
 * counter inside such a shared body could not name the table that dispatched
 * to it, which is exactly the attribution ambiguity the header's wording
 * exists to prevent.  One shim per (table, kernel) pair removes the ambiguity
 * at the cost of one direct call in instrumented builds only.
 *
 * SHIPPED-BUILD SEMANTICS (verified, not assumed)
 * -----------------------------------------------
 * With AEAD_BUILD_TESTS=OFF (the default) nothing defines AEAD_TESTING or
 * AEAD_ENABLE_TEST_HOOKS, so:
 *
 *   - x86_ops.c emits no shims; the tables hold direct kernel pointers.
 *     Measured: 0 shim symbols, x86_ops.c.o .text = 0 bytes, 0 relocations
 *     against aead_backend_note_use.
 *   - aead_backend_note_use() still exists (aead_backend_hooks.c defines the
 *     published symbol unconditionally) but its body discards the argument:
 *     no atomic, no table store.
 *   - aead_backend_use_counts() returns a non-NULL pointer to an all-zero,
 *     AEAD_BACKEND_COUNT-entry table, and it stays all-zero after real
 *     dispatch through an accelerated table.
 *
 * Returning zeros there is CORRECT, not a defect: the counters are a test
 * observation channel (aead_cpu.h gates the declaration on
 * AEAD_ENABLE_TEST_HOOKS), and a build that carries no instrumentation has
 * nothing to report.  The alternative -- keeping the counter live in shipped
 * builds -- would put an atomic RMW on every block call in the hot path to
 * answer a question only tests ask.  What is *not* correct is the header/
 * definition asymmetry noted in the report: aead_cpu.h hides the declaration
 * behind AEAD_ENABLE_TEST_HOOKS while aead_backend_hooks.c always defines the
 * function, so a shipped-build caller that omits its own prototype links but
 * gets C99 implicit-declaration return-type int, which truncates the returned
 * pointer.  That belongs to aead_cpu.h (not edited here).
 */
#if defined(AEAD_TESTING) || defined(AEAD_ENABLE_TEST_HOOKS)
#  include "../core/aead_api_internal.h"
#  define AEAD_X86_NOTE(backend) aead_backend_note_use(backend)
#else
#  define AEAD_X86_NOTE(backend) ((void)0)
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Backend tables                                                      */
/* ------------------------------------------------------------------ */

/* AES-NI: single block, CTR, CBC and PCLMULQDQ GHASH.  SM4 is not provided. */
extern const aead_backend_ops aead_aesni_ops;

/* AVX2: the AES-NI block primitive plus an 8-way CTR / CBC pipeline. */
extern const aead_backend_ops aead_avx2_ops;

/* VAES with 256-bit registers: 8 blocks per iteration. */
extern const aead_backend_ops aead_vaes_ops;

/* VAES with 512-bit registers + VPCLMULQDQ GHASH: 16 blocks per iteration. */
extern const aead_backend_ops aead_avx512_ops;

/* GFNI SM4 on top of the 512-bit AES kernels (see the note in sm4_gfni.c). */
extern const aead_backend_ops aead_gfni_ops;

/* ------------------------------------------------------------------ */
/* Kernels                                                             */
/* ------------------------------------------------------------------ */

/* AES-NI (aesni_aes.c), -maes -msse4.1. */
void aead_aesni_encrypt_block(uint8_t out[16], const uint8_t in[16],
                              const uint8_t *rk, unsigned rounds);
void aead_aesni_decrypt_block(uint8_t out[16], const uint8_t in[16],
                              const uint8_t *rk, unsigned rounds);
void aead_aesni_ctr(uint8_t *out, const uint8_t *in, size_t len,
                    uint8_t ctr[16], const uint8_t *rk, unsigned rounds);
void aead_aesni_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                            uint8_t iv[16], const uint8_t *rk, unsigned rounds);
void aead_aesni_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                            uint8_t iv[16], const uint8_t *rk, unsigned rounds);

/*
 * AES key schedule from the GFNI S-box (aes_keygen_gfni.c), -mgfni -mavx2
 * -msse4.1.  Produces the same FIPS-197 schedule as the portable
 * aead_aes_expand_key(), so it is a drop-in for key setup on GFNI-capable
 * CPUs.  Only reached when aead_backend_available(AEAD_BACKEND_GFNI) is 1.
 */
void aead_aes_expand_key_gfni(uint8_t *rk, const uint8_t *key, size_t key_len,
                              unsigned *rounds);

/* PCLMULQDQ GHASH (ghash_pclmul.c), -mpclmul -msse4.1 -maes. */
void aead_ghash_pclmul(uint8_t acc[16], const uint8_t *h, const uint8_t *data,
                       size_t len);

/* AVX2 (ctr_avx2.c), -mavx2 -maes -mpclmul. */
void aead_avx2_ctr(uint8_t *out, const uint8_t *in, size_t len,
                   uint8_t ctr[16], const uint8_t *rk, unsigned rounds);
void aead_avx2_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                           uint8_t iv[16], const uint8_t *rk, unsigned rounds);
void aead_avx2_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                           uint8_t iv[16], const uint8_t *rk, unsigned rounds);

/* VAES 256-bit (ctr_vaes.c), -mavx2 -mvaes -mpclmul -maes. */
void aead_vaes_encrypt_block(uint8_t out[16], const uint8_t in[16],
                             const uint8_t *rk, unsigned rounds);
void aead_vaes_decrypt_block(uint8_t out[16], const uint8_t in[16],
                             const uint8_t *rk, unsigned rounds);
void aead_vaes_ctr(uint8_t *out, const uint8_t *in, size_t len,
                   uint8_t ctr[16], const uint8_t *rk, unsigned rounds);
void aead_vaes_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                           uint8_t iv[16], const uint8_t *rk, unsigned rounds);
void aead_vaes_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                           uint8_t iv[16], const uint8_t *rk, unsigned rounds);

/* VAES 512-bit (ctr_vaes512.c), -mavx512f -mavx512vl -mavx512bw -mvaes
 * -mvpclmulqdq -maes -mpclmul. */
void aead_avx512_encrypt_block(uint8_t out[16], const uint8_t in[16],
                               const uint8_t *rk, unsigned rounds);
void aead_avx512_decrypt_block(uint8_t out[16], const uint8_t in[16],
                               const uint8_t *rk, unsigned rounds);
void aead_avx512_ctr(uint8_t *out, const uint8_t *in, size_t len,
                     uint8_t ctr[16], const uint8_t *rk, unsigned rounds);
void aead_avx512_cbc_encrypt(uint8_t *out, const uint8_t *in, size_t len,
                             uint8_t iv[16], const uint8_t *rk,
                             unsigned rounds);
void aead_avx512_cbc_decrypt(uint8_t *out, const uint8_t *in, size_t len,
                             uint8_t iv[16], const uint8_t *rk,
                             unsigned rounds);

/* VPCLMULQDQ GHASH (ghash_vpclmul.c), same flags as ctr_vaes512.c. */
void aead_ghash_vpclmul(uint8_t acc[16], const uint8_t *h, const uint8_t *data,
                        size_t len);

/*
 * Fused AES-GCM (gcm_vaes512.c), same flags as ctr_vaes512.c.
 *
 * Processes `len` bytes, which must be a multiple of 256; the caller keeps the
 * remainder.  `ctr` is the counter block for the first block and is advanced;
 * `acc` is the running GHASH state in plain byte order and is updated; `h` is
 * the hash subkey.  GHASH consumes the ciphertext, so `in == out` is safe in
 * both directions.  Returns without doing anything when len < 256.
 */
void aead_gcm_vaes512(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t ctr[16], const uint8_t *rk, unsigned rounds,
                      int decrypt, uint8_t acc[16], const uint8_t *h);

/*
 * Bulk AES-XTS over whole 16-byte blocks, 8 blocks per VAES group
 * (xts_vaes512.c).  `len` must be a multiple of 16; ciphertext stealing stays in
 * the mode layer.  `tweak` is the IEEE 1619 little-endian tweak for the first
 * block and is advanced in place past the last block processed.  `in == out` is
 * legal.  Without this the portable path is 22.5x slower than OpenSSL.
 */
void aead_xts_vaes512(uint8_t *out, const uint8_t *in, size_t len,
                      uint8_t tweak[16], const uint8_t *rk, unsigned rounds,
                      int decrypt);

/* ChaCha20 keystream XOR, 8-way AVX2 (chacha20_avx2.c), -mavx2.  Both take the
 * RFC 8439 IETF layout (32-bit counter, 96-bit nonce) and accept any length;
 * the tail below one vector iteration goes to the portable kernel. */
void aead_chacha20_xor_avx2(uint8_t *out, const uint8_t *in, size_t len,
                            const uint8_t key[32], const uint8_t nonce[12],
                            uint32_t counter);

/* ChaCha20 keystream XOR, 16-way AVX-512F/VL/BW (chacha20_avx512.c). */
void aead_chacha20_xor_avx512(uint8_t *out, const uint8_t *in, size_t len,
                              const uint8_t key[32], const uint8_t nonce[12],
                              uint32_t counter);

/*
 * 8-lane Poly1305 for AVX-512 IFMA (poly1305_ifma.c).  NOT reachable through
 * aead_backend_ops: the `poly1305` slot is a one-shot interface, while the
 * streaming mode needs an incremental absorb, so this is an extra internal
 * kernel the streaming path calls directly (see aead_ccp.c).
 *
 * aead_poly1305_ifma_ok() is the ONLY function that may be called before it
 * has returned non-zero: the backend tables that could reach the kernel are
 * gated on AVX512F/VL/BW but not on IFMA, so a Skylake-Server would trap.
 */
int aead_poly1305_ifma_ok(void);
void aead_poly1305_absorb_ifma(uint32_t h[5], const uint32_t r[5],
                               const uint8_t *msg, size_t ngroups);

/* GFNI SM4 (sm4_gfni.c), -mgfni -mavx2 -msse4.1. */
void aead_sm4_gfni_encrypt_block(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk);
void aead_sm4_gfni_decrypt_block(uint8_t out[16], const uint8_t in[16],
                                 const uint8_t *rk);
void aead_sm4_gfni_ctr(uint8_t *out, const uint8_t *in, size_t len,
                       uint8_t ctr[16], const uint8_t *rk);

/* Fills `sb` with the 256 S-box entries as produced by the GFNI sequence, so a
 * unit test can compare them with the table from GB/T 32907-2016. */
void aead_sm4_gfni_sbox(uint8_t sb[256]);

/*
 * ARIA with AES-NI S-boxes (aria_aesni.c), -maes -msse4.1.  Sixteen blocks in
 * parallel, bytesliced.  Returns the number of whole 16-block groups processed
 * (0..nblocks/16); the caller runs the portable kernel over the remainder.
 * `rk` is ek (encrypt) or dk (decrypt).
 */
size_t aead_aria_aesni_blocks(uint8_t *out, const uint8_t *in, size_t nblocks,
                              const uint8_t *rk, unsigned rounds);
int aead_aria_aesni_ok(void);

/*
 * Camellia with AES-NI S-boxes (aesni_camellia.c), -maes -msse4.1.  Sixteen
 * blocks in parallel, bytesliced.  Returns the number of whole 16-block groups
 * processed (0..nblocks/16); the caller runs the portable kernel over the
 * remainder.  `rk` is the schedule produced by aead_camellia_expand_key()
 * (the encryption schedule for encryption, the layout_dec schedule for
 * decryption) and `rounds` is 18 or 24.
 */
size_t aead_camellia_aesni_blocks(uint8_t *out, const uint8_t *in,
                                  size_t nblocks, const uint8_t *rk,
                                  unsigned rounds);
int aead_camellia_aesni_ok(void);

/*
 * Bitsliced DES / DES-EDE3 (des_bitsliced.c), SSE2 baseline (x86-64 always
 * has SSE2; no AES-NI or AVX requirement).  One hundred and twenty-eight
 * blocks are processed in parallel: two independent 64-lane bitslices in the
 * two halves of an XMM register.  The eight S-boxes are Boolean circuits
 * (AND/OR/XOR/ANDN) evaluated on the bit planes, so the DES permutations cost
 * nothing but register renaming and no data-dependent table is touched.
 *
 * Both return the number of whole 128-block groups processed
 * (0..nblocks/128); the caller runs the portable kernel over the remainder.
 * `rk` is the 16-word 48-bit schedule from aead_des_expand_key_soft().
 * `in == out` is legal.
 */
size_t aead_des_bitsliced_blocks(uint8_t *out, const uint8_t *in,
                                 size_t nblocks, const uint64_t *rk,
                                 int decrypt);
size_t aead_des_ede3_bitsliced_blocks(uint8_t *out, const uint8_t *in,
                                      size_t nblocks, const uint64_t *rk1,
                                      const uint64_t *rk2, const uint64_t *rk3,
                                      int decrypt);

/* SHA-NI (sha256_shani.c), -msha -mssse3 -msse4.1.
 *
 * SHA-256 is not part of aead_backend_ops, so these are standalone kernels:
 * aead_sha256_shani_compress() is a drop-in replacement for the portable
 * compression function and aead_sha256_shani() is a one-shot digest.
 */
void aead_sha256_shani_compress(uint32_t state[8], const uint8_t block[64]);
void aead_sha256_shani(const uint8_t *data, size_t len, uint8_t out[32]);

/*
 * Multi-block entry point used by the generic digest layer: the state is
 * converted from and back to big-endian bytes once for the whole run rather
 * than once per block.  Declared here as well as in
 * aead_x86_digest_internal.h because both headers describe the same kernel
 * from different callers; identical prototypes, so including both is legal.
 */
void aead_sha256_shani_blocks(uint8_t st[32], const uint8_t *data,
                              size_t blocks);

/* ------------------------------------------------------------------ */
/* Self-test                                                           */
/* ------------------------------------------------------------------ */

/*
 * Runs `backend`'s own known-answer vectors through its published table and
 * returns AEAD_OK only when every vector matches.  Implemented in
 * x86_selftest.c, which is compiled without ISA flags: it only calls through
 * the function pointers, so it cannot execute an instruction the CPU lacks.
 *
 * Returns AEAD_ERR_NOT_SUPPORTED for a backend that is not compiled in and
 * AEAD_ERR_BACKEND_UNAVAILABLE when the CPU cannot run it.
 *
 * WIRING NOTE: aead_backend_selftest() lives in src/core/aead_core.c, which
 * this change is not allowed to edit, so it still answers NOT_SUPPORTED for
 * every accelerated backend.  aead_init() treats that as "no KAT table" and
 * falls back to the SOFT self-test, so nothing breaks; the function below is
 * tested directly by tests/x86 and is the drop-in the one-line switch in
 * aead_backend_selftest() would call.
 */
aead_status aead_x86_selftest(aead_backend backend);

/*
 * SEED with AES-NI S-boxes (aesni_seed.c), -maes -msse4.1 -mssse3.  Sixteen
 * blocks in parallel, bytesliced; the round function's three 32-bit modular
 * additions are ripple-carried across the four byte registers.
 *
 * Returns the number of whole 16-block groups processed (0..nblocks/16); the
 * caller runs the portable kernel over the remainder.  `rk` is the host-order
 * uint32_t[32] schedule from aead_seed_expand_key_soft(); `rounds` must be 16.
 * `in == out` is legal.
 */
size_t aead_seed_aesni_blocks(uint8_t *out, const uint8_t *in, size_t nblocks,
                              const uint32_t *rk, unsigned rounds);
int aead_seed_aesni_ok(void);

/*
 * Scalar helpers built on the same AES-NI S-box, for a caller that wants to
 * expand a key without the portable table path.  aead_seed_g_aesni() agrees
 * with aead_seed_g_soft() on every input; aead_seed_expand_key_aesni() agrees
 * with aead_seed_expand_key_soft() on every key.
 */
uint32_t aead_seed_g_aesni(uint32_t x);
void aead_seed_expand_key_aesni(uint32_t rk[32], const uint8_t key[16]);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_X86_INTERNAL_H */
