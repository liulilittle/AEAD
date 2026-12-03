/*
 * aead_x86_digest_internal.h -- private declarations for the x86 digest
 * kernels.
 *
 * The generic digest layer (src/soft/digest_api.c) is compiled WITHOUT ISA
 * flags and reaches these symbols only through function pointers selected at
 * run time from aead_cpu_has().  A CPU that lacks the feature therefore never
 * executes one of these bodies.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_X86_DIGEST_INTERNAL_H
#define AEAD_X86_DIGEST_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SHA-NI (sha1_shani.c), -msha -mssse3 -msse4.1. */
void aead_sha1_shani_compress(uint32_t state[5], const uint8_t block[64]);
void aead_sha1_shani_blocks(uint8_t st[20], const uint8_t *data, size_t blocks);

/* SHA-NI (sha256_shani.c, declared here as well so the digest layer does not
 * depend on aead_x86_internal.h being edited by another change). */
void aead_sha256_shani_compress(uint32_t state[8], const uint8_t block[64]);
void aead_sha256_shani_blocks(uint8_t st[32], const uint8_t *data,
                              size_t blocks);

/* AVX2-assisted SHA-512 (sha512_avx2.c), -mavx2. */
void aead_sha512_avx2_compress(uint64_t state[8], const uint8_t block[128]);
void aead_sha512_avx2_blocks(uint8_t st[64], const uint8_t *data,
                             size_t blocks);

/* AVX-512 Keccak-f[1600] (sha3_avx512.c), -mavx512f -mavx512vl -mavx512bw. */
void aead_sha3_avx512_f1600(uint64_t state[25]);

/* BMI1 Keccak-f[1600] (sha3_bmi.c), -mbmi. */
void aead_sha3_bmi_f1600(uint64_t state[25]);

/* Multi-lane SM3 batch (sm3_avx2.c), -mavx2.  states is word-major:
 * states[word * lanes + lane]; data[l] points at lane l's next 64-byte block.
 * lanes must be 8. */
void aead_sm3_avx2_blocks(uint32_t *states, const uint8_t *const *data,
                          size_t lanes, size_t blocks);

/* Multi-lane SM3 batch (sm3_avx512.c), -mavx512f.  Same contract, lanes == 16. */
void aead_sm3_avx512_blocks(uint32_t *states, const uint8_t *const *data,
                            size_t lanes, size_t blocks);

/* Multi-lane BLAKE2b batch (blake2b_avx2.c), -mavx2.  states is word-major:
 * states[word * lanes + lane]; data[l] points at lane l's next 128-byte block.
 * lanes must be 4.  Explicit BLAKE2B_AVX2 tier only; never auto-selected. */
void aead_blake2b_avx2_blocks(uint64_t *states, const uint8_t *const *data,
                              size_t lanes, size_t blocks);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_X86_DIGEST_INTERNAL_H */
