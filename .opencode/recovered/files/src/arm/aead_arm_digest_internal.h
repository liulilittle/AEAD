/*
 * aead_arm_digest_internal.h -- AArch64 digest kernels.
 *
 * NOT installed and NOT part of the ABI.  Mirrors
 * src/x86/aead_x86_digest_internal.h so the digest dispatcher can treat the two
 * architectures the same way.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_ARM_DIGEST_INTERNAL_H
#define AEAD_ARM_DIGEST_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 1 when the CPU advertises the ARMv8 SHA-1/SHA-256 extension (HWCAP_SHA2)
 * AND this build can encode the instructions.  Checked once and cached. */
int aead_arm_has_sha2(void);

/* 1 when the CPU advertises the ARMv8.2 SHA-512 extension (HWCAP_SHA512). */
int aead_arm_has_sha512(void);

/* ------------------------------------------------------------------ */
/* SHA-256 (FEAT_SHA256)                                               */
/* ------------------------------------------------------------------ */

/* Drop-in replacements for aead_sha256_compress()/..._bulk().  `state` is the
 * eight host-order words { A, B, C, D, E, F, G, H }.  Only valid when
 * aead_arm_has_sha2() is 1; callers must gate on it. */
void aead_sha256_ce_compress(uint32_t state[8], const uint8_t block[64]);
void aead_sha256_ce_blocks(uint32_t state[8], const uint8_t *data,
                           size_t blocks);

/* ------------------------------------------------------------------ */
/* SHA-512 (FEAT_SHA512, ARMv8.2)                                      */
/* ------------------------------------------------------------------ */

/* Drop-in replacement for aead_sha512_compress().  `state` is the eight
 * host-order 64-bit words.  Only valid when aead_arm_has_sha512() is 1. */
void aead_sha512_ce_compress(uint64_t state[8], const uint8_t block[128]);
void aead_sha512_ce_blocks(uint64_t state[8], const uint8_t *data,
                           size_t blocks);

/* ------------------------------------------------------------------ */
/* SHA-1 (FEAT_SHA1)                                                   */
/* ------------------------------------------------------------------ */

/* Drop-in replacement for the portable SHA-1 compression.  `state` is the five
 * host-order words { A, B, C, D, E }.  Only valid when aead_arm_has_sha2() is
 * 1 (FEAT_SHA1 ships in the same extension word). */
void aead_sha1_ce_compress(uint32_t state[5], const uint8_t block[64]);
void aead_sha1_ce_blocks(uint32_t state[5], const uint8_t *data, size_t blocks);

/* ------------------------------------------------------------------ */
/* SHA-3 / Keccak-f[1600] (FEAT_SHA3: eor3/rax1/xar/bcax)              */
/* ------------------------------------------------------------------ */
