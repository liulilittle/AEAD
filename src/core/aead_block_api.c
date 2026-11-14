/*
 * aead_block_api.c -- public single-block, multi-block and ECB entry points for
 * AES and SM4.
 *
 * Every call dispatches through aead_ops_for(key->backend), never through the
 * portable kernel directly: an accelerated table compiled in later therefore
 * takes over without a change here, and the poison test backend is reachable
 * through exactly the same path.
 *
 * The key schedule is read-only (invariant I8), so one key context may be used
 * by any number of threads.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_api_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Shared validation                                                   */
/* ------------------------------------------------------------------ */

typedef struct block_key {
    const aead_backend_ops *ops;
    const uint8_t          *rk;
    unsigned                rounds;
    int                     is_sm4;
} block_key;

static aead_status block_key_get(const aead_key *key, int want_sm4,
                                 block_key *bk)
{
    const aead_hdr *h;

    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(key, AEAD_CTX_KIND_KEY)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    h = AEAD_KEY_HDR(key);
    if (h->cipher == (uint8_t)AEAD_CIPHER_SM4) {
        if (!want_sm4) {
            return AEAD_ERR_STATE;
        }
        bk->is_sm4 = 1;
        bk->rounds = (unsigned)AEAD_SM4_ROUNDS;
    } else if (h->cipher == (uint8_t)AEAD_CIPHER_AES_128 ||
               h->cipher == (uint8_t)AEAD_CIPHER_AES_192 ||
               h->cipher == (uint8_t)AEAD_CIPHER_AES_256) {
        if (want_sm4) {
            return AEAD_ERR_STATE;
        }
        bk->is_sm4 = 0;
        bk->rounds = (unsigned)h->rounds;
        if (bk->rounds != 10u && bk->rounds != 12u && bk->rounds != 14u) {
            return AEAD_ERR_CTX_CORRUPT;
        }
    } else {
        return AEAD_ERR_STATE;
    }
    if (aead_backend_is_poison((aead_backend)h->backend)) {
        /* The poison test backend must fail on the dispatch path, which is
         * exactly where this check lives. */
        aead_backend_note_use((aead_backend)h->backend);
        return AEAD_ERR_INTERNAL;
    }
    bk->ops = aead_ops_for((aead_backend)h->backend);
    bk->rk = AEAD_KEY_RK(key);
    return AEAD_OK;
}

/* Encrypt exactly one block through the latched backend. */
static aead_status block_encrypt(const block_key *bk, uint8_t out[16],
                                 const uint8_t in[16])
{
    if (bk->is_sm4) {
        if (bk->ops->sm4_encrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        bk->ops->sm4_encrypt_block(out, in, bk->rk);
    } else {
        if (bk->ops->aes_encrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        bk->ops->aes_encrypt_block(out, in, bk->rk, bk->rounds);
    }
    return AEAD_OK;
}

static aead_status block_decrypt(const block_key *bk, uint8_t out[16],
                                 const uint8_t in[16])
{
    if (bk->is_sm4) {
        if (bk->ops->sm4_decrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        bk->ops->sm4_decrypt_block(out, in, bk->rk);
    } else {
        if (bk->ops->aes_decrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        bk->ops->aes_decrypt_block(out, in, bk->rk, bk->rounds);
    }
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Single block                                                        */
/* ------------------------------------------------------------------ */

static aead_status one_block(const aead_key *key, int want_sm4, int decrypt,
                             const uint8_t *in, uint8_t *out)
{
    block_key bk;
    aead_status st;
    uint8_t tmp[16];

    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = block_key_get(key, want_sm4, &bk);
    if (st != AEAD_OK) {
        return st;
    }
    if (in != out && aead_ranges_overlap(in, 16u, out, 16u)) {
        return AEAD_ERR_OVERLAP;
    }
    /* Compute into a local so an error leaves `out` untouched. */
    st = decrypt != 0 ? block_decrypt(&bk, tmp, in) : block_encrypt(&bk, tmp, in);
    if (st != AEAD_OK) {
        aead_secure_zero(tmp, sizeof(tmp));
        return st;
    }
    memcpy(out, tmp, 16u);
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

aead_status aead_aes_encrypt_block(const aead_key *key, const uint8_t *in,
                                   uint8_t *out)
{
    return one_block(key, 0, 0, in, out);
}

aead_status aead_aes_decrypt_block(const aead_key *key, const uint8_t *in,
                                   uint8_t *out)
{
    return one_block(key, 0, 1, in, out);
}

aead_status aead_sm4_encrypt_block(const aead_key *key, const uint8_t *in,
                                   uint8_t *out)
{
    return one_block(key, 1, 0, in, out);
}

aead_status aead_sm4_decrypt_block(const aead_key *key, const uint8_t *in,
                                   uint8_t *out)
{
    return one_block(key, 1, 1, in, out);
}

/* ------------------------------------------------------------------ */
/* Bulk blocks                                                         */
/* ------------------------------------------------------------------ */

/*
 * One pass over `nblocks` blocks.  `in == out` is supported because each block
 * is computed into a local before it is written.  Partial overlap is rejected
 * up front, so the whole call fails before the first write.
 */
static aead_status many_blocks(const aead_key *key, int want_sm4, int decrypt,
                               const uint8_t *in, uint8_t *out,
                               size_t nblocks)
{
    block_key bk;
    aead_status st;
    size_t i;

    st = block_key_get(key, want_sm4, &bk);
    if (st != AEAD_OK) {
        return st;
    }
    if (nblocks == 0u) {
        /* A successful no-op (aead_aes.h), but the key/cipher mismatch above
         * is still a caller bug worth reporting. */
        return AEAD_OK;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nblocks > ((size_t)-1) / 16u) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (in != out && aead_ranges_overlap(in, nblocks * 16u, out,
                                        nblocks * 16u)) {
        return AEAD_ERR_OVERLAP;
    }
    for (i = 0u; i < nblocks; i++) {
        uint8_t tmp[16];
        const uint8_t *src = in + i * 16u;

        st = decrypt != 0 ? block_decrypt(&bk, tmp, src)
                          : block_encrypt(&bk, tmp, src);
        if (st != AEAD_OK) {
            aead_secure_zero(tmp, sizeof(tmp));
            /* Blocks already written are left as they are: the header only
             * promises "out untouched" for the single-block form. */
            return st;
        }
        memcpy(out + i * 16u, tmp, 16u);
        aead_secure_zero(tmp, sizeof(tmp));
    }
    return AEAD_OK;
}

aead_status aead_aes_encrypt_blocks(const aead_key *key, const uint8_t *in,
                                    uint8_t *out, size_t nblocks)
{
    return many_blocks(key, 0, 0, in, out, nblocks);
}

aead_status aead_aes_decrypt_blocks(const aead_key *key, const uint8_t *in,
                                    uint8_t *out, size_t nblocks)
{
    return many_blocks(key, 0, 1, in, out, nblocks);
}

aead_status aead_sm4_encrypt_blocks(const aead_key *key, const uint8_t *in,
                                    uint8_t *out, size_t nblocks)
{
    return many_blocks(key, 1, 0, in, out, nblocks);
}

aead_status aead_sm4_decrypt_blocks(const aead_key *key, const uint8_t *in,
                                    uint8_t *out, size_t nblocks)
{
    return many_blocks(key, 1, 1, in, out, nblocks);
}

/* ------------------------------------------------------------------ */
/* ECB over len bytes                                                  */
/* ------------------------------------------------------------------ */

static aead_status ecb(const aead_key *key, int want_sm4, int decrypt,
                       const uint8_t *in, size_t len, uint8_t *out,
                       size_t out_cap)
{
    if (len == 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if ((len % 16u) != 0u) {
        return AEAD_ERR_INCOMPLETE_BLOCK;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    return many_blocks(key, want_sm4, decrypt, in, out, len / 16u);
}

aead_status aead_aes_ecb_encrypt(const aead_key *key, const uint8_t *in,
                                 size_t len, uint8_t *out, size_t out_cap)
{
    return ecb(key, 0, 0, in, len, out, out_cap);
}

aead_status aead_aes_ecb_decrypt(const aead_key *key, const uint8_t *in,
                                 size_t len, uint8_t *out, size_t out_cap)
{
    return ecb(key, 0, 1, in, len, out, out_cap);
}

aead_status aead_sm4_ecb_encrypt(const aead_key *key, const uint8_t *in,
                                 size_t len, uint8_t *out, size_t out_cap)
{
    return ecb(key, 1, 0, in, len, out, out_cap);
}

aead_status aead_sm4_ecb_decrypt(const aead_key *key, const uint8_t *in,
                                 size_t len, uint8_t *out, size_t out_cap)
{
    return ecb(key, 1, 1, in, len, out, out_cap);
}
