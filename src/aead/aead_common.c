/*
 * aead_common.c -- glue shared by the AEAD constructions in src/aead:
 * cipher resolution, argument/aliasing validation, constant-time tag
 * comparison, dbl() and incremental CMAC.
 *
 * Nothing here owns a key; every routine is read-only on the caller's key
 * context, which is what lets one key context be shared across threads
 * (invariant I8).
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_modes_internal.h"
#include "../core/aead_api_internal.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

void aead_wipe_if(uint8_t *p, size_t len)
{
    if (p != NULL) {
        aead_secure_zero(p, len);
    }
}

int aead_tag_equal(const uint8_t *a, const uint8_t *b, size_t len)
{
    /* aead_ct_memcmp has memcmp polarity (0 == equal) and a length-only
     * running time, so a tag comparison cannot leak where it differed. */
    return aead_ct_memcmp(a, b, len);
}

int aead_partial_overlap(const void *p, size_t len, const void *q, size_t len2)
{
    uintptr_t a;
    uintptr_t b;

    if (p == NULL || q == NULL || len == 0u || len2 == 0u) {
        return 0;
    }
    a = (uintptr_t)p;
    b = (uintptr_t)q;
    if (a == b) {
        return 0;              /* exact equality is legal in-place */
    }
    if (a < b) {
        return (b - a) < len;
    }
    return (a - b) < len2;
}

void aead_dbl_128(uint8_t out[16], const uint8_t in[16])
{
    uint32_t msb = (uint32_t)(in[0] >> 7);
    uint32_t mask = 0u - msb;
    unsigned i;

    for (i = 0u; i + 1u < 16u; i++) {
        out[i] = (uint8_t)((in[i] << 1) | (uint8_t)(in[i + 1u] >> 7));
    }
    out[15] = (uint8_t)(in[15] << 1);
    out[15] = (uint8_t)(out[15] ^ (uint8_t)(0x87u & mask));
}

/* ------------------------------------------------------------------ */
/* Validation                                                          */
/* ------------------------------------------------------------------ */

aead_status aead_oneshot_validate(const void *key, const uint8_t *nonce,
                                  size_t nonce_len, const uint8_t *aad,
                                  size_t aad_len, const uint8_t *in,
                                  size_t in_len, uint8_t *out, size_t out_cap,
                                  const uint8_t *tag, size_t tag_len,
                                  int allow_null_out)
{
    if (key == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nonce == NULL && nonce_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    /*
     * Reject an impossible tag length BEFORE any pointer arithmetic uses it.
     *
     * This function is called before the mode's own validation, and it forms
     * the range [tag, tag + tag_len) to test for overlap with the output.  With
     * an unvalidated tag_len that range can extend past the caller's tag buffer
     * and collide with `out`, so the OVERLAP check fires and the caller receives
     * AEAD_ERR_OVERLAP instead of the AEAD_ERR_TAG_LEN the mode would have
     * produced.  Measured on the same input (tag_len = 17): an `out` buffer
     * placed immediately after `tag` returned -5, while a distant `out`
     * returned -10 -- the ERROR CODE depended on the caller's memory layout.
     *
     * No mode accepts more than AEAD_MAX_TAG_BYTES, so anything larger is
     * AEAD_ERR_TAG_LEN regardless of which mode is being called; deciding it
     * here is both correct and layout-independent.  Modes still enforce their
     * own narrower policy (GCM admits only 4, 8, 12..16, for instance).
     */
    if (tag_len > (size_t)AEAD_MAX_TAG_BYTES) {
        return AEAD_ERR_TAG_LEN;
    }
    if (aad == NULL && aad_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (in == NULL && in_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL) {
        /* AEAD_FLAG_VERIFY_ONLY (allow_null_out) permits a NULL output even
         * with a non-empty input: nothing is emitted, only the tag is
         * checked. */
        if (!allow_null_out) {
            return AEAD_ERR_NULL_PTR;
        }
    } else if (out_cap < in_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    if (out != NULL) {
        /* Partial overlap is illegal; exact in-place (out == in) is legal. */
        if (aead_partial_overlap(out, in_len, in, in_len)) {
            return AEAD_ERR_OVERLAP;
        }
        if (aead_ranges_overlap(out, in_len, tag, tag_len)) {
            return AEAD_ERR_OVERLAP;
        }
        if (aead_ranges_overlap(out, in_len, aad, aad_len)) {
            return AEAD_ERR_OVERLAP;
        }
    }
    /* AAD may alias the input (both are read-only) but never the tag. */
    if (aead_ranges_overlap(aad, aad_len, tag, tag_len)) {
        return AEAD_ERR_OVERLAP;
    }
    return AEAD_OK;
}

aead_status aead_stream_update_validate(const uint8_t *in, size_t len,
                                        uint8_t *out, size_t out_cap,
                                        size_t *out_len)
{
    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (len == 0u) {
        /* I7: a zero-length update is a pure no-op and does not advance the
         * phase, so `in`/`out` may even be NULL. */
        return AEAD_OK;
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (aead_partial_overlap(out, len, in, len)) {
        return AEAD_ERR_OVERLAP;
    }
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Cipher resolution                                                   */
/* ------------------------------------------------------------------ */

static int aead_cipher_is_aes(aead_cipher c)
{
    return c == AEAD_CIPHER_AES_128 || c == AEAD_CIPHER_AES_192
        || c == AEAD_CIPHER_AES_256;
}

aead_status aead_cipher_ref_init_raw(aead_cipher_ref *ref, const uint8_t *rk,
                                     unsigned rounds, aead_cipher cipher,
                                     aead_backend backend)
{
    const aead_backend_ops *ops;

    if (ref == NULL || rk == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    /*
     * The poison test backend must never reach a cipher table.
     *
     * This function is the single place GCM, CCM, EAX and OCB reach their
     * kernels (aead_gcm.c:139, aead_ccm.c:48, aead_eax.c:31, aead_ocb.c:52),
     * so the check belongs here rather than in each mode: a guard repeated four
     * times is four chances to forget one, and before this guard existed all
     * four one-shot seals returned AEAD_OK with the poison backend latched
     * (measured).  The block layer keeps its own guard because it does not come
     * through here.
     *
     * The poison id is outside [0, AEAD_BACKEND_COUNT), so aead_ops_for()
     * would silently hand back the SOFT table -- a real, usable table, which is
     * exactly why the failure was invisible instead of a crash.
     */
    if (aead_backend_is_poison(backend)) {
        /* aead_cpu.h: the poison backend's "every kernel increments its
         * counter".  The counters are how a test proves the refusal came from
         * the dispatch path rather than from an earlier argument check, so the
         * hit is recorded here before the call is refused. */
        aead_backend_note_use(backend);
        return AEAD_ERR_INTERNAL;
    }
    ops = aead_ops_for(backend);
    if (ops == NULL) {
        return AEAD_ERR_INTERNAL;
    }
    if (aead_cipher_is_aes(cipher)) {
        if (ops->aes_encrypt_block == NULL) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (rounds != 10u && rounds != 12u && rounds != 14u) {
            return AEAD_ERR_CTX_CORRUPT;
        }
    } else if (cipher == AEAD_CIPHER_SM4) {
        if (ops->sm4_encrypt_block == NULL) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        if (rounds != 32u) {
            return AEAD_ERR_CTX_CORRUPT;
        }
    } else {
        return AEAD_ERR_STATE;
    }

    ref->rk = rk;
    ref->h = NULL;
    ref->rounds = rounds;
    ref->cipher = cipher;
    ref->ops = ops;
    return AEAD_OK;
}

aead_status aead_cipher_ref_init(aead_cipher_ref *ref, const aead_key *key,
                                 int allow_sm4, int allow_aes)
{
    const aead_hdr *h;
    aead_cipher cipher;
    aead_status st;

    if (ref == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(key, AEAD_CTX_KIND_KEY)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    h = AEAD_KEY_HDR(key);
    cipher = (aead_cipher)h->cipher;
    if (aead_cipher_is_aes(cipher)) {
        if (!allow_aes) {
            return AEAD_ERR_STATE;
        }
    } else if (cipher == AEAD_CIPHER_SM4) {
        if (!allow_sm4) {
            return AEAD_ERR_STATE;
        }
    } else {
        return AEAD_ERR_STATE;
    }

    st = aead_cipher_ref_init_raw(ref, AEAD_KEY_RK(key), (unsigned)h->rounds,
                                  cipher, (aead_backend)h->backend);
    if (st != AEAD_OK) {
        return st;
    }
    ref->h = AEAD_KEY_H(key);
    return AEAD_OK;
}

void aead_cipher_encrypt_block(const aead_cipher_ref *ref, uint8_t out[16],
                               const uint8_t in[16])
{
    if (ref->cipher == AEAD_CIPHER_SM4) {
        ref->ops->sm4_encrypt_block(out, in, ref->rk);
    } else {
        ref->ops->aes_encrypt_block(out, in, ref->rk, ref->rounds);
    }
}

aead_status aead_cipher_decrypt_block(const aead_cipher_ref *ref,
                                      uint8_t out[16], const uint8_t in[16])
{
    if (ref->cipher == AEAD_CIPHER_SM4) {
        if (ref->ops->sm4_decrypt_block == NULL) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        ref->ops->sm4_decrypt_block(out, in, ref->rk);
    } else {
        if (ref->ops->aes_decrypt_block == NULL) {
            return AEAD_ERR_NOT_SUPPORTED;
        }
        ref->ops->aes_decrypt_block(out, in, ref->rk, ref->rounds);
    }
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Incremental CMAC                                                    */
/* ------------------------------------------------------------------ */

void aead_cmac_chain_init(uint8_t chain[16], uint8_t buf[16], uint8_t *buflen)
{
    memset(chain, 0, 16u);
    memset(buf, 0, 16u);
    *buflen = 0u;
}

/* Feed one complete block into the CBC chain. */
static void cmac_block(const aead_cipher_ref *ref, uint8_t chain[16],
                       const uint8_t block[16])
{
    uint8_t x[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        x[i] = (uint8_t)(chain[i] ^ block[i]);
    }
    aead_cipher_encrypt_block(ref, chain, x);
    aead_secure_zero(x, sizeof(x));
}

void aead_cmac_chain_update(const aead_cipher_ref *ref, uint8_t chain[16],
                            uint8_t buf[16], uint8_t *buflen,
                            const uint8_t *data, size_t len)
{
    size_t off = 0u;

    if (len == 0u) {
        return;
    }
    /*
     * CMAC treats the LAST block specially (K1 when complete, K2 + padding
     * otherwise), so a full buffer must NOT be absorbed until at least one
     * more byte arrives.  The loop condition `remaining > space` is what holds
     * that block back; flushing eagerly produces plain CBC-MAC and a tag that
     * matches nothing.
     */
    if (*buflen != 0u) {
        size_t space = 16u - (size_t)*buflen;

        if (len <= space) {
            memcpy(buf + *buflen, data, len);
            *buflen = (uint8_t)(*buflen + (uint8_t)len);
            return;
        }
        memcpy(buf + *buflen, data, space);
        cmac_block(ref, chain, buf);
        *buflen = 0u;
        off = space;
    }
    while (len - off > 16u) {
        cmac_block(ref, chain, data + off);
        off += 16u;
    }
    {
        size_t n = len - off;

        memcpy(buf, data + off, n);
        *buflen = (uint8_t)n;
    }
}

void aead_cmac_chain_final(const aead_cipher_ref *ref, uint8_t chain[16],
                           uint8_t buf[16], uint8_t buflen, uint8_t out[16])
{
    uint8_t k1[16];
    uint8_t k2[16];
    uint8_t l[16];
    uint8_t last[16];
    unsigned i;

    /*
     * K1 = dbl(E(K, 0)), K2 = dbl(K1).  The key context already stores
     * H = E(K, 0), so use it when available and save one AES call.
     */
    if (ref->h != NULL) {
        memcpy(l, ref->h, 16u);
    } else {
        uint8_t zero[16];

        memset(zero, 0, 16u);
        aead_cipher_encrypt_block(ref, l, zero);
    }
    aead_dbl_128(k1, l);
    aead_dbl_128(k2, k1);

    if (buflen == 16u) {
        for (i = 0u; i < 16u; i++) {
            last[i] = (uint8_t)(buf[i] ^ k1[i]);
        }
    } else {
        for (i = 0u; i < 16u; i++) {
            last[i] = 0u;
        }
        for (i = 0u; i < (unsigned)buflen; i++) {
            last[i] = buf[i];
        }
        last[buflen] = 0x80u;
        for (i = 0u; i < 16u; i++) {
            last[i] = (uint8_t)(last[i] ^ k2[i]);
        }
    }
    cmac_block(ref, chain, last);
    memcpy(out, chain, 16u);

    aead_secure_zero(k1, sizeof(k1));
    aead_secure_zero(k2, sizeof(k2));
    aead_secure_zero(l, sizeof(l));
    aead_secure_zero(last, sizeof(last));
}

/* ------------------------------------------------------------------ */
/* SIV key validation                                                  */
/* ------------------------------------------------------------------ */

aead_status aead_siv_key_check(const aead_siv_key *key, aead_cipher *cipher,
                               unsigned *rounds, size_t *key_len)
{
    const aead_hdr *h;
    size_t half;

    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(key, AEAD_CTX_KIND_SIV_KEY)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    h = (const aead_hdr *)(const void *)key->opaque;
    switch ((aead_cipher)h->cipher) {
    case AEAD_CIPHER_AES_128: half = 16u; break;
    case AEAD_CIPHER_AES_192: half = 24u; break;
    case AEAD_CIPHER_AES_256: half = 32u; break;
    case AEAD_CIPHER_SM4:     return AEAD_ERR_NOT_SUPPORTED;
    default:                  return AEAD_ERR_CTX_CORRUPT;
    }
    if (cipher != NULL) {
        *cipher = (aead_cipher)h->cipher;
    }
    if (rounds != NULL) {
        *rounds = (unsigned)h->rounds;
    }
    if (key_len != NULL) {
        *key_len = half;
    }
    return AEAD_OK;
}
