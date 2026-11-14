



















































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
