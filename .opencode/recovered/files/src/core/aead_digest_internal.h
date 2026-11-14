/*
 * aead_digest_internal.h -- private layout and kernel declarations for the
 * generic digest layer.
 *
 * NOT installed and NOT part of the ABI.  The public context is an opaque
 * 512-byte, 64-byte aligned blob; the layout below is private to src/soft and
 * src/x86.  The 16-byte header intentionally does NOT reuse aead_hdr: the
 * public aead_ctx_kind enumeration is frozen and has no digest members.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_DIGEST_INTERNAL_H
#define AEAD_DIGEST_INTERNAL_H

#include <aead/aead_digest.h>

#include "../core/aead_internal.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/* Private context header (16 bytes)                                   */
/* ------------------------------------------------------------------ */

#define AEAD_DIGEST_MAGIC       0x47494441u /* "ADIG" little endian */















































































AEAD_STATIC_ASSERT(AEAD_SM3_END <= AEAD_DIGEST_CTX_BYTES, digest_sm3_fits);
AEAD_STATIC_ASSERT(AEAD_ASCON_HASH_END <= AEAD_DIGEST_CTX_BYTES,
                   digest_ascon_hash_fits);

/* ------------------------------------------------------------------ */
/* Implementation ids (selected once per context, then immutable)      */
/* ------------------------------------------------------------------ */

#define AEAD_DIGEST_IMPL_SOFT   0u
#define AEAD_DIGEST_IMPL_SHANI  1u
#define AEAD_DIGEST_IMPL_AVX2   2u
#define AEAD_DIGEST_IMPL_AVX512 3u
#define AEAD_DIGEST_IMPL_BMI    5u
/* AArch64 Crypto Extensions: FEAT_SHA256 / FEAT_SHA1 / FEAT_SHA512.  One id
 * covers the whole extension because a CPU that has one of the three has the
 * others in practice, and aead_digest_impl_supported() still checks the exact
 * HWCAP bit per algorithm. */
#define AEAD_DIGEST_IMPL_ARMCE  4u

/* Appended after the ids above so the existing values are unchanged: the id
 * is latched into every live context header, so renumbering is an ABI break
 * for a process that keeps contexts across a library swap.
 *
 * BLAKE2_AVX2 is the x86 AVX2 BLAKE2 tier (blake2_avx2.c): a real single
 * stream kernel, but NOT auto-selected.  It measures 11.3-18.0% slower than
 * the portable kernel for BLAKE2b (2.5-9.8% for BLAKE2s) because b2b_block()
 * still indexes the sigma table at run time, and enabling it turns
 * perf-floor-gate.sh from PASS into FAIL.  It stays reachable only through an
 * explicit AEAD_DIGEST_BACKEND=blake2-avx2 (or the "avx2" alias).  See the
 * long note in aead_digest_best_impl() in src/soft/digest_api.c.
 *
 * MD5_AVX2 names the x86 AVX2 MD5 tier (md5_avx2.c), and it IS auto-selected:
 * the single-stream kernel keeps the chaining value in registers for the whole
 * run and reads the message schedule as folded memory operands, which removes
 * the portable kernel's per-block state round trip and per-block stack wipe.
 * The rounds stay scalar because MD5 is a serial add/rotate/add chain that SIMD
 * cannot shorten; the x4/x8 vector kernels in the same file need an
 * independent-message batch API this tree does not expose (only SM3 has one,
 * aead_sm3_batch.h).  Measured on this host below the SHA-512 tier -- see the
 * note in aead_digest_best_impl() in src/soft/digest_api.c. */
/* PowerPC64LE SHA-256 (PowerISA 2.07 vshasigmaw, src/sp4/ppc64le_sha.c).
 * Gated on AEAD_CPU_PPC_CRYPTO (HWCAP2 PPC_FEATURE2_VEC_CRYPTO): a CPU
 * without vector crypto would trap on the first vshasigma instruction, so
/* PowerPC64LE SHA-256 (PowerISA 2.07 vshasigmaw, src/sp4/ppc64le_sha.c).
 * Gated on AEAD_CPU_PPC_CRYPTO (HWCAP2 PPC_FEATURE2_VEC_CRYPTO): a CPU
 * without vector crypto would trap on the first vshasigma instruction, so
 * Gated on the CPACF query mask bit for KIMD-SHA-256. */
#define AEAD_DIGEST_IMPL_S390X_KIMD  9u
/* s390x SHA-256 (CPACF KIMD function code 0x02, src/sp4/s390x_cpacf.c).
 * Gated on the CPACF query mask bit for KIMD-SHA-256. */
#define AEAD_DIGEST_IMPL_S390X_KIMD  9u
/* RISC-V SHA-256 over the Zknh scalar crypto extension
 * (sha256sig0/sha256sig1/sha256sum0/sha256sum1, src/sp4/riscv64_zkn.c).
 * Gated on the Zknh bit of aead_riscv_zkn_available(); the instructions trap
 * rather than emulate on a CPU that lacks them, so the gate is mandatory.
 * Zknh is the SHA-2 extension -- Zksh is SM3 and does NOT cover these. */
#define AEAD_DIGEST_IMPL_RISCV_ZKN  10u

/* Resolve the implementation the next init() would latch (no context needed).
 * Honours AEAD_DIGEST_BACKEND; never returns an implementation the CPU cannot
 * run. */
unsigned aead_digest_pick_impl(aead_digest_alg alg);
const char *aead_digest_impl_name(unsigned impl);

/* ------------------------------------------------------------------ */
/* Portable kernels                                                    */
/* ------------------------------------------------------------------ */

void aead_md5_compress(uint32_t state[4], const uint8_t block[64]);
void aead_md5_compress_bulk(uint32_t state[4], const uint8_t *data,










void aead_blake2b_compress_bulk(uint64_t h[8], const uint8_t *data,
                                size_t nblocks, uint64_t t0, uint64_t t1);
void aead_blake2s_compress(uint32_t h[8], const uint8_t block[64],
                           uint32_t t0, uint32_t t1, int last);
void aead_blake2s_compress_bulk(uint32_t h[8], const uint8_t *data,
                                size_t nblocks, uint32_t t0, uint32_t t1);

/* SHA-256 compression lives in sha256_soft.c so the existing aead_sha256()
 * path and the generic digest layer share one portable kernel. */
void aead_sha256_compress(uint32_t state[8], const uint8_t block[64]);
void aead_sha256_compress_bulk(uint32_t state[8], const uint8_t *data,
                               size_t nblocks);

/*
 * Tier-selecting compression for internal hash streams that cannot go through
 * aead_digest_init(): SLH-DSA (pq_slhdsa.c) has to prepend a FIPS-205 address
 * block before the data, so it drives the absorb loop itself and previously
 * called the portable kernels directly -- which left all six SHA-2 parameter
 * sets without any ISA kernel even on a CPU that has SHA-NI (discover D-270).
 *
 * These run exactly the selection aead_digest_init() would (including
 * AEAD_DIGEST_BACKEND / AEAD_FORCE_BACKEND pins, and the S390X byte-view
 * special case), caching the resolved tier so a per-block call does not repeat
 * the lookup.  The state is host-order words, like aead_sha256_compress().
 * A build or CPU without a kernel degrades to the portable one.
 */
void aead_sha256_compress_hw(uint32_t state[8], const uint8_t block[64]);
void aead_sha256_compress_bulk_hw(uint32_t state[8], const uint8_t *data,
                                  size_t nblocks);
void aead_sha512_compress_hw(uint64_t state[8], const uint8_t block[128]);
