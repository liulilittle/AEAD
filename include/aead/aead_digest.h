/*
 * aead_digest.h -- message digests and extensible-output functions (XOFs).
 *
 * This header is additive: it does not change any of the frozen 1.x headers.
 * All algorithms share one 512-byte context so a caller can select an
 * algorithm at run time, and each algorithm also has a fixed-size one-shot
 * convenience wrapper.
 *
 * Dispatched hardware acceleration is runtime-gated; a call never executes an
 * instruction the CPU does not advertise.  Selection can be pinned with the
 * AEAD_DIGEST_BACKEND environment variable (soft, shani, avx2, avx512).
 */
#ifndef AEAD_DIGEST_H
#define AEAD_DIGEST_H

#include "aead_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Algorithm ids.  Appended to only. */
typedef enum aead_digest_alg {
    AEAD_DIGEST_NONE = 0,
    AEAD_DIGEST_MD5,            /* legacy, 16-byte output                  */
    AEAD_DIGEST_SHA1,           /* legacy, 20-byte output                  */
    AEAD_DIGEST_SHA224,
    AEAD_DIGEST_SHA256,
    AEAD_DIGEST_SHA384,
    AEAD_DIGEST_SHA512,
    AEAD_DIGEST_SHA512_224,
    AEAD_DIGEST_SHA512_256,
    AEAD_DIGEST_SHA3_224,
    AEAD_DIGEST_SHA3_256,
    AEAD_DIGEST_SHA3_384,
    AEAD_DIGEST_SHA3_512,
    AEAD_DIGEST_SHAKE128,
    AEAD_DIGEST_SHAKE256,
    AEAD_DIGEST_BLAKE2B,
    AEAD_DIGEST_BLAKE2S,
    AEAD_DIGEST_SM3,            /* GB/T 32905-2016, 32-byte output        */
    AEAD_DIGEST_ASCON_HASH256,  /* NIST SP 800-232, 32-byte output        */
    AEAD_DIGEST_COUNT
} aead_digest_alg;

/* Metadata: never NULL, static storage. */
AEAD_API size_t      aead_digest_out_bytes(aead_digest_alg alg);   /* 0 for XOF */
AEAD_API size_t      aead_digest_block_bytes(aead_digest_alg alg);
AEAD_API const char *aead_digest_name(aead_digest_alg alg);
AEAD_API int         aead_digest_is_legacy(aead_digest_alg alg);   /* MD5/SHA1 */

/* Generic streaming context: sized for the largest algorithm. */
#define AEAD_DIGEST_CTX_BYTES   512u
#define AEAD_DIGEST_CTX_ALIGN   64u

typedef struct aead_digest_ctx {
    AEAD_ALIGN(AEAD_DIGEST_CTX_ALIGN) uint8_t opaque[AEAD_DIGEST_CTX_BYTES];
} aead_digest_ctx;

AEAD_API aead_status aead_digest_init(aead_digest_ctx *ctx, aead_digest_alg alg);
AEAD_API aead_status aead_digest_update(aead_digest_ctx *ctx,
                                        const uint8_t *data, size_t len);
/* Writes the digest into `out`; `out_cap` must be at least the digest size and
 * `out_len` (optional) receives the number of bytes written.  A fixed-output
 * algorithm never accepts `out_cap` smaller than its digest. */
AEAD_API aead_status aead_digest_final(aead_digest_ctx *ctx, uint8_t *out,
                                       size_t out_cap, size_t *out_len);
AEAD_API void        aead_digest_clear(aead_digest_ctx *ctx);
AEAD_API aead_status aead_digest(aead_digest_alg alg, const uint8_t *data,
                                 size_t len, uint8_t *out, size_t out_cap,
                                 size_t *out_len);

/* XOF (SHAKE / BLAKE2X-style): squeeze arbitrary output. */
AEAD_API aead_status aead_xof_init(aead_digest_ctx *ctx, aead_digest_alg alg);
AEAD_API aead_status aead_xof_update(aead_digest_ctx *ctx,
                                     const uint8_t *data, size_t len);
AEAD_API aead_status aead_xof_squeeze(aead_digest_ctx *ctx, uint8_t *out,
                                      size_t len);

/* Per-algorithm convenience wrappers, one-shot (matching the existing
 * aead_sha256() style).  Fixed-size outputs, no out_cap needed. */
AEAD_API aead_status aead_md5(const uint8_t *d, size_t n, uint8_t out[16]);
AEAD_API aead_status aead_sha1(const uint8_t *d, size_t n, uint8_t out[20]);
AEAD_API aead_status aead_sha224(const uint8_t *d, size_t n, uint8_t out[28]);
AEAD_API aead_status aead_sha384(const uint8_t *d, size_t n, uint8_t out[48]);
AEAD_API aead_status aead_sha512(const uint8_t *d, size_t n, uint8_t out[64]);
AEAD_API aead_status aead_sha512_224(const uint8_t *d, size_t n,
                                     uint8_t out[28]);
AEAD_API aead_status aead_sha512_256(const uint8_t *d, size_t n,
                                     uint8_t out[32]);
AEAD_API aead_status aead_sha3_224(const uint8_t *d, size_t n,
                                   uint8_t out[28]);
AEAD_API aead_status aead_sha3_256(const uint8_t *d, size_t n,
                                   uint8_t out[32]);
AEAD_API aead_status aead_sha3_384(const uint8_t *d, size_t n,
                                   uint8_t out[48]);
AEAD_API aead_status aead_sha3_512(const uint8_t *d, size_t n,
                                   uint8_t out[64]);
AEAD_API aead_status aead_shake128(const uint8_t *d, size_t n, uint8_t *out,
                                   size_t out_len);
AEAD_API aead_status aead_shake256(const uint8_t *d, size_t n, uint8_t *out,
                                   size_t out_len);
AEAD_API aead_status aead_blake2b(const uint8_t *d, size_t n, uint8_t out[64]);
AEAD_API aead_status aead_blake2s(const uint8_t *d, size_t n, uint8_t out[32]);
AEAD_API aead_status aead_sm3(const uint8_t *d, size_t n, uint8_t out[32]);
AEAD_API aead_status aead_ascon_hash256(const uint8_t *d, size_t n,
                                        uint8_t out[32]);

#ifdef __cplusplus
}
#endif

#endif /* AEAD_DIGEST_H */
