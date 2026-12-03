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

#define AEAD_DIGEST_HDR_BYTES   16u
#define AEAD_DIGEST_STATE_FREE  0u
#define AEAD_DIGEST_STATE_ABSORB 1u
#define AEAD_DIGEST_STATE_FINAL 2u

typedef struct aead_digest_hdr {
    uint32_t magic;      /* AEAD_DIGEST_MAGIC                            */
    uint8_t  alg;        /* aead_digest_alg                              */
    uint8_t  kind;       /* 1 = fixed output, 2 = XOF                   */
    uint8_t  state;      /* AEAD_DIGEST_STATE_*                          */
    uint8_t  impl;       /* selected implementation id                   */
    uint32_t flags;      /* zero                                         */
    uint32_t reserved;   /* zero                                         */
} aead_digest_hdr;

AEAD_STATIC_ASSERT(sizeof(aead_digest_hdr) == AEAD_DIGEST_HDR_BYTES,
                   digest_hdr_is_16);
AEAD_STATIC_ASSERT(sizeof(aead_digest_ctx) == AEAD_DIGEST_CTX_BYTES,
                   digest_ctx_is_512);

/* ------------------------------------------------------------------ */
/* Per-family payload offsets (all inside aead_digest_ctx.opaque)      */
/* ------------------------------------------------------------------ */

/* MD5: state 4 x u32 LE, 64-bit LE bit count, 64-byte buffer. */
#define AEAD_MD5_OFF_STATE      16u
#define AEAD_MD5_OFF_COUNT      32u
#define AEAD_MD5_OFF_BUF        40u
#define AEAD_MD5_END            104u

/* SHA-1: state 5 x u32 BE, 64-bit BE bit count, 64-byte buffer. */
#define AEAD_SHA1_OFF_STATE     16u
#define AEAD_SHA1_OFF_COUNT     40u
#define AEAD_SHA1_OFF_BUF       48u
#define AEAD_SHA1_END           112u

/* SHA-224/256: state 8 x u32 BE, 64-bit BE bit count, 64-byte buffer. */
#define AEAD_SHA256_OFF_STATE   16u
#define AEAD_SHA256_OFF_COUNT   48u
#define AEAD_SHA256_OFF_BUF     56u
#define AEAD_SHA256_END         120u

/* SM3 (GB/T 32905): 8 x u32 BE state, 64-bit BE bit count, 64-byte buffer.
 * Byte-identical to the SHA-256 layout, but kept separate so the two families
 * cannot drift if one of them ever grows a field. */
#define AEAD_SM3_OFF_STATE      16u
#define AEAD_SM3_OFF_COUNT      48u
#define AEAD_SM3_OFF_BUF        56u
#define AEAD_SM3_END            120u

/* SHA-384/512/512-224/512-256: 8 x u64 BE state, 128-bit BE count, 128 buf. */
#define AEAD_SHA512_OFF_STATE   16u
#define AEAD_SHA512_OFF_COUNT   80u
#define AEAD_SHA512_OFF_BUF     96u
#define AEAD_SHA512_END         224u

/* SHA-3 / SHAKE: 25 little-endian lanes, byte position in the rate. */
#define AEAD_KECCAK_OFF_STATE   16u
#define AEAD_KECCAK_OFF_POS     216u
#define AEAD_KECCAK_END         224u

/* Ascon-Hash256 (NIST SP 800-232 5.1): five 64-bit little-endian state words
 * (section 4.1) and the number of bytes already absorbed into the current
 * 64-bit rate block.  The rate is 64 bits, so "block" below is one word. */
#define AEAD_ASCON_HASH_OFF_STATE 16u  /* 5 x u64 LE, x[0] first         */
#define AEAD_ASCON_HASH_OFF_POS   56u  /* bytes absorbed, stored as u64  */
#define AEAD_ASCON_HASH_END       64u

/* BLAKE2b/BLAKE2s share one layout; only the word width differs. */
#define AEAD_BLAKE2_OFF_H       16u   /* 8 words (64 or 32 bit)            */
#define AEAD_BLAKE2_OFF_T       80u   /* counter: 2 x u64 or 2 x u32       */
#define AEAD_BLAKE2_OFF_BUF     96u   /* 128 bytes (64 used by BLAKE2s)    */
#define AEAD_BLAKE2_OFF_BUFLEN  224u  /* size_t-sized, stored as u64 LE    */
#define AEAD_BLAKE2_OFF_OUTLEN  232u  /* digest length                     */
#define AEAD_BLAKE2_END         240u

AEAD_STATIC_ASSERT(AEAD_BLAKE2_END <= AEAD_DIGEST_CTX_BYTES, digest_layout_fits);
AEAD_STATIC_ASSERT(AEAD_SHA512_END <= AEAD_DIGEST_CTX_BYTES, digest_sha512_fits);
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
 * for a process that keeps contexts across a library swap. */
/*
 * MD5_AVX2 names the x86 AVX2 MD5 tier (md5_avx2.c,
 * aead_md5_blocks_stream_avx2), and it IS auto-selected.  MD5's rounds are a
 * serial add/rotate/add chain that SIMD cannot shorten, so the kernel keeps the
 * chaining value in registers for the whole run and reads the message words
 * straight from the input block, removing the portable kernel's per-block state
 * round trip and per-block stack wipe.  Gated on AEAD_CPU_AVX2 alone (the tier
 * uses no BMI/BMI2 instruction), so a host without AVX2 takes the portable
 * kernel rather than trapping. */
#define AEAD_DIGEST_IMPL_MD5_AVX2    7u

/* BLAKE2B_AVX2 names the x86 AVX2 BLAKE2b tier (blake2b_avx2.c,
 * aead_blake2b_avx2_blocks).  BLAKE2b is a serial chain per stream, so the
 * tier only wins for batches of independent messages; single-stream callers
 * keep the portable kernel, which already measures faster than OpenSSL.
 * Explicit tier only: never auto-selected (see tier_probe.h). */
#define AEAD_DIGEST_IMPL_BLAKE2B_AVX2 8u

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
                            size_t nblocks);
void aead_sha1_compress(uint32_t state[5], const uint8_t block[64]);
void aead_sha1_compress_bulk(uint32_t state[5], const uint8_t *data,
                             size_t nblocks);
void aead_sha512_compress(uint64_t state[8], const uint8_t block[128]);
void aead_sha512_compress_bulk(uint64_t state[8], const uint8_t *data,
                               size_t nblocks);
void aead_keccak_f1600(uint64_t state[25]);
void aead_blake2b_compress(uint64_t h[8], const uint8_t block[128],
                           uint64_t t0, uint64_t t1, int last);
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

/* SM3 (GB/T 32905) portable compression, defined in digest_api.c.  Exposed
 * (not static) so the additive multi-message batch module shares one source of
 * truth for the scalar path instead of forking the primitive. */
void aead_sm3_compress(uint32_t state[8], const uint8_t block[64]);

/* Resolve the process-start AEAD_DIGEST_BACKEND / AEAD_FORCE_BACKEND override.
 * Exposed so the additive SM3 batch module honours the same pin instead of
 * duplicating the env parsing.  Thread-safe; returns AEAD_DIGEST_IMPL_SOFT
 * when nothing (or something unsupported) was requested. */
unsigned aead_digest_override(int *valid);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_DIGEST_INTERNAL_H */
