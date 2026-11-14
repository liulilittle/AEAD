/*
 * aead_policy.c -- tag/nonce policy, mode limits and the runtime-dispatched
 * streaming API (aead_any_stream_*), plus the generic aead_seal()/aead_open()
 * parameter-struct entry points.
 *
 * This is the one translation unit that is allowed to know every mode, so the
 * per-mode files stay independent of each other.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_any_internal.h"
#include "aead_modes_internal.h"

#include <aead/aead.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Tag length policy                                                   */
/* ------------------------------------------------------------------ */

int aead_tag_len_valid(aead_mode mode, size_t tag_len)
{
    switch (mode) {
    case AEAD_MODE_GCM:
        /* Exactly SP 800-38D 5.2.1.2; 5/6/7/9/10/11 are NOT admitted. */
        return tag_len == 4u || tag_len == 8u || tag_len == 12u
            || tag_len == 13u || tag_len == 14u || tag_len == 15u
            || tag_len == 16u;
    case AEAD_MODE_CCM:
        return tag_len == 4u || tag_len == 6u || tag_len == 8u
            || tag_len == 10u || tag_len == 12u || tag_len == 14u
            || tag_len == 16u;
    case AEAD_MODE_EAX:
        return tag_len >= 1u && tag_len <= 16u;
    case AEAD_MODE_OCB:
        return tag_len >= 8u && tag_len <= 16u;
    case AEAD_MODE_SIV:
    case AEAD_MODE_GCM_SIV:
    case AEAD_MODE_CHACHA20_POLY1305:
    case AEAD_MODE_XCHACHA20_POLY1305:
        return tag_len == 16u;
    default:
        return 0;
    }
}

int aead_tag_len_safe(aead_mode mode, size_t tag_len)
{
    if (!aead_tag_len_valid(mode, tag_len)) {
        return 0;
    }
    /* Fixed-length modes are safe exactly at their defined length. */
    if (mode == AEAD_MODE_SIV || mode == AEAD_MODE_GCM_SIV
        || mode == AEAD_MODE_CHACHA20_POLY1305
        || mode == AEAD_MODE_XCHACHA20_POLY1305) {
        return tag_len == 16u;
    }
    return tag_len >= 12u;
}

/* ------------------------------------------------------------------ */
/* Nonce length policy                                                 */
/* ------------------------------------------------------------------ */

int aead_nonce_len_valid(aead_mode mode, size_t nonce_len)
{
    switch (mode) {
    case AEAD_MODE_GCM:
        return nonce_len >= 1u && nonce_len <= 0xffffffffu;
    case AEAD_MODE_CCM:
        return nonce_len >= 7u && nonce_len <= 13u;
    case AEAD_MODE_EAX:
        return nonce_len >= 1u && nonce_len <= 0xffffffffu;
    case AEAD_MODE_OCB:
        return nonce_len >= 1u && nonce_len <= AEAD_OCB_MAX_NONCE_BYTES;
    case AEAD_MODE_SIV:
        return 1;               /* any length, including 0 */
    case AEAD_MODE_GCM_SIV:
        return nonce_len == AEAD_GCM_SIV_NONCE_BYTES;
    case AEAD_MODE_CHACHA20_POLY1305:
        return nonce_len == 12u;
    case AEAD_MODE_XCHACHA20_POLY1305:
        return nonce_len == 24u;
    default:
        return 0;
    }
}

int aead_mode_is_aead(aead_mode mode)
{
    switch (mode) {
    case AEAD_MODE_GCM:
    case AEAD_MODE_CCM:
    case AEAD_MODE_EAX:
    case AEAD_MODE_OCB:
    case AEAD_MODE_SIV:
    case AEAD_MODE_GCM_SIV:
    case AEAD_MODE_CHACHA20_POLY1305:
    case AEAD_MODE_XCHACHA20_POLY1305:
        return 1;
    default:
        return 0;
    }
}

size_t aead_ciphertext_overhead(aead_mode mode, size_t tag_len)
{
    if (!aead_mode_is_aead(mode) || !aead_tag_len_valid(mode, tag_len)) {
        return 0u;
    }
    return tag_len;
}

uint64_t aead_max_message_bytes(aead_mode mode)
{
    switch (mode) {
    case AEAD_MODE_GCM:
        return AEAD_GCM_MAX_BYTES;
    case AEAD_MODE_CCM:
        return AEAD_CCM_MAX_BYTES;
    case AEAD_MODE_EAX:
        return AEAD_CCM_MAX_BYTES;
    case AEAD_MODE_OCB:
        /* 2^64 blocks is the hard ceiling; report it as "no practical limit"
         * rather than an unrepresentable number of bytes. */
        return ~(uint64_t)0;
    case AEAD_MODE_SIV:
        return AEAD_SIV_MAX_BYTES;
    case AEAD_MODE_GCM_SIV:
        return AEAD_GCM_SIV_MAX_BYTES;
    case AEAD_MODE_CHACHA20_POLY1305:
    case AEAD_MODE_XCHACHA20_POLY1305:
        return AEAD_CCP_MAX_BYTES;
    default:
        return 0u;
    }
}

/* ------------------------------------------------------------------ */
/* aead_any_stream: the per-mode vtable                                */
/* ------------------------------------------------------------------ */

/*
 * The 576-byte union fits GCM (512), CCM (512), EAX (576), OCB (576) and CCP
 * (256).  SIV and GCM-SIV have no streaming form at all, so they are rejected
 * with AEAD_ERR_NOT_SUPPORTED rather than silently buffering.
 */
aead_status aead_any_vtable(aead_mode mode, aead_ctx_kind *kind,
                            size_t *ctx_bytes, int *has_stream)
{
    switch (mode) {
    case AEAD_MODE_GCM:
        *kind = AEAD_CTX_KIND_GCM_STREAM;
        *ctx_bytes = AEAD_GCM_STREAM_BYTES;
        *has_stream = 1;
        return AEAD_OK;
    case AEAD_MODE_CCM:
        *kind = AEAD_CTX_KIND_CCM_STREAM;
        *ctx_bytes = AEAD_CCM_STREAM_BYTES;
        *has_stream = 1;
        return AEAD_OK;
    case AEAD_MODE_EAX:
        *kind = AEAD_CTX_KIND_EAX_STREAM;
        *ctx_bytes = AEAD_EAX_STREAM_BYTES;
        *has_stream = 1;
        return AEAD_OK;
    case AEAD_MODE_OCB:
        *kind = AEAD_CTX_KIND_OCB_STREAM;
        *ctx_bytes = AEAD_OCB_STREAM_BYTES;
        *has_stream = 1;
        return AEAD_OK;
    case AEAD_MODE_CHACHA20_POLY1305:
    case AEAD_MODE_XCHACHA20_POLY1305:
        *kind = AEAD_CTX_KIND_CCP_STREAM;
        *ctx_bytes = AEAD_CCP_STREAM_BYTES;
        *has_stream = 1;
        return AEAD_OK;
    case AEAD_MODE_SIV:
    case AEAD_MODE_GCM_SIV:
        /* One-shot only: the tag is a function of the whole plaintext. */
        *has_stream = 0;
        *kind = AEAD_CTX_KIND_FREE;
        *ctx_bytes = 0u;
        return AEAD_ERR_NOT_SUPPORTED;
    default:
        *has_stream = 0;
        *kind = AEAD_CTX_KIND_FREE;
        *ctx_bytes = 0u;
        return AEAD_ERR_NOT_SUPPORTED;
    }
}

/* Latched mode, stored in the first two bytes of the any-context's spare
 * header space.  The header's `reserved` word is otherwise unused, so the mode
 * goes there and survives a memcpy of the context. */
static aead_mode any_mode_get(const aead_any_stream *st)
{
    const aead_hdr *h = (const aead_hdr *)(const void *)st->opaque;

    if (st == NULL || !aead_hdr_valid(st, AEAD_CTX_KIND_ANY_STREAM)) {
        return AEAD_MODE_NONE;
    }
    return (aead_mode)h->reserved;
}


/*
 * The per-mode contexts are initialised in place and then re-tagged as an
 * ANY_STREAM so that aead_any_stream_mode() and the later calls can validate
 * one header kind.  The per-mode init functions write their own kind, so the
 * retag happens immediately afterwards; the mode is preserved in `reserved`,
 * which those initialisers always set to 0.
 */
static aead_status any_init(aead_any_stream *st, aead_mode mode,
                            const aead_key *key, const uint8_t *nonce,
                            size_t nonce_len, size_t aad_len,
                            int aad_len_known, size_t msg_len,
                            int msg_len_known, size_t tag_len, int decrypt)
{
    aead_status st2;
    aead_ctx_kind kind;
    size_t bytes;
    int has_stream;
    aead_hdr *h;

    if (st == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(st, 0, sizeof(*st));

    st2 = aead_any_vtable(mode, &kind, &bytes, &has_stream);
    if (st2 != AEAD_OK) {
        return st2;
    }
    (void)kind;
    (void)bytes;
    if (!aead_tag_len_valid(mode, tag_len)) {
        return AEAD_ERR_TAG_LEN;
    }

    switch (mode) {
    case AEAD_MODE_GCM:
        st2 = aead_gcm_any_init(st->opaque, key, nonce, nonce_len, aad_len,
                                aad_len_known, msg_len, msg_len_known, tag_len,
                                decrypt);
        break;
    case AEAD_MODE_CCM:
        st2 = aead_ccm_any_init(st->opaque, key, nonce, nonce_len, aad_len,
                                aad_len_known, msg_len, msg_len_known, tag_len,
                                decrypt);
        break;
    case AEAD_MODE_EAX:
        st2 = aead_eax_any_init(st->opaque, key, nonce, nonce_len, aad_len,
                                aad_len_known, msg_len, msg_len_known, tag_len,
                                decrypt);
        break;
    case AEAD_MODE_OCB:
        st2 = aead_ocb_any_init(st->opaque, key, nonce, nonce_len, aad_len,
                                aad_len_known, msg_len, msg_len_known, tag_len,
                                decrypt);
        break;
    default:
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (st2 != AEAD_OK) {
        memset(st, 0, sizeof(*st));
        return st2;
    }

    /* Retag as ANY_STREAM and latch the mode.  kind/rounds/cipher/etc. are
     * preserved so the per-mode code keeps working. */
    h = (aead_hdr *)(void *)st->opaque;
    h->kind = (uint8_t)AEAD_CTX_KIND_ANY_STREAM;
    h->magic = AEAD_HDR_MAGIC_BASE ^ (uint32_t)AEAD_CTX_KIND_ANY_STREAM;
    h->reserved = (uint32_t)mode;
    return AEAD_OK;
}

/* Re-tag an ANY_STREAM header back to its per-mode kind so the per-mode
 * function accepts it, then put it back. */
static aead_ctx_kind any_retag(aead_any_stream *st)
{
    aead_hdr *h = (aead_hdr *)(void *)st->opaque;
    aead_mode mode = (aead_mode)h->reserved;
    aead_ctx_kind kind = AEAD_CTX_KIND_FREE;

    switch (mode) {
    case AEAD_MODE_GCM: kind = AEAD_CTX_KIND_GCM_STREAM; break;
    case AEAD_MODE_CCM: kind = AEAD_CTX_KIND_CCM_STREAM; break;
    case AEAD_MODE_EAX: kind = AEAD_CTX_KIND_EAX_STREAM; break;
    case AEAD_MODE_OCB: kind = AEAD_CTX_KIND_OCB_STREAM; break;
    default: break;
    }
    if (kind != AEAD_CTX_KIND_FREE) {
        h->kind = (uint8_t)kind;
        h->magic = AEAD_HDR_MAGIC_BASE ^ (uint32_t)kind;
    }
    return kind;
}

static void any_restore(aead_any_stream *st)
{
    aead_hdr *h = (aead_hdr *)(void *)st->opaque;

    h->kind = (uint8_t)AEAD_CTX_KIND_ANY_STREAM;
    h->magic = AEAD_HDR_MAGIC_BASE ^ (uint32_t)AEAD_CTX_KIND_ANY_STREAM;
}

aead_status aead_any_stream_init(aead_any_stream *st, aead_mode mode,
                                 const aead_key *key, const uint8_t *nonce,
                                 size_t nonce_len, size_t aad_len,
                                 int aad_len_known, size_t msg_len,
                                 int msg_len_known, size_t tag_len)
{
    return any_init(st, mode, key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, 0);
}

aead_status aead_any_stream_init_decrypt(aead_any_stream *st, aead_mode mode,
                                         const aead_key *key,
                                         const uint8_t *nonce, size_t nonce_len,
                                         size_t aad_len, int aad_len_known,
                                         size_t msg_len, int msg_len_known,
                                         size_t tag_len)
{
    return any_init(st, mode, key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, 1);
}

aead_status aead_any_stream_aad(aead_any_stream *st, const uint8_t *aad,
                                size_t len)
{
    aead_mode mode = any_mode_get(st);
    aead_status rc;

    if (mode == AEAD_MODE_NONE) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    (void)any_retag(st);
    switch (mode) {
    case AEAD_MODE_GCM: rc = aead_gcm_any_aad(st->opaque, aad, len); break;
    case AEAD_MODE_CCM: rc = aead_ccm_any_aad(st->opaque, aad, len); break;
    case AEAD_MODE_EAX: rc = aead_eax_any_aad(st->opaque, aad, len); break;
    case AEAD_MODE_OCB: rc = aead_ocb_any_aad(st->opaque, aad, len); break;
    default: rc = AEAD_ERR_NOT_SUPPORTED; break;
    }
    any_restore(st);
    return rc;
}

aead_status aead_any_stream_update(aead_any_stream *st, const uint8_t *in,
                                   size_t len, uint8_t *out, size_t out_cap,
                                   size_t *out_len)
{
    aead_mode mode = any_mode_get(st);
    aead_status rc;

    if (mode == AEAD_MODE_NONE) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    (void)any_retag(st);
    switch (mode) {
    case AEAD_MODE_GCM:
        rc = aead_gcm_any_update(st->opaque, in, len, out, out_cap, out_len);
        break;
    case AEAD_MODE_CCM:
        rc = aead_ccm_any_update(st->opaque, in, len, out, out_cap, out_len);
        break;
    case AEAD_MODE_EAX:
        rc = aead_eax_any_update(st->opaque, in, len, out, out_cap, out_len);
        break;
    case AEAD_MODE_OCB:
        rc = aead_ocb_any_update(st->opaque, in, len, out, out_cap, out_len);
        break;
    default:
        rc = AEAD_ERR_NOT_SUPPORTED;
        break;
    }
    any_restore(st);
    return rc;
}

aead_status aead_any_stream_final_encrypt(aead_any_stream *st, uint8_t *out,
                                          size_t out_cap, size_t *out_len,
                                          uint8_t *tag, size_t tag_len)
{
    aead_mode mode = any_mode_get(st);
    aead_status rc;

    if (mode == AEAD_MODE_NONE) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    (void)any_retag(st);
    switch (mode) {
    case AEAD_MODE_GCM:
        rc = aead_gcm_any_final_encrypt(st->opaque, out, out_cap, out_len, tag,
                                        tag_len);
        break;
    case AEAD_MODE_CCM:
        rc = aead_ccm_any_final_encrypt(st->opaque, out, out_cap, out_len, tag,
                                        tag_len);
        break;
    case AEAD_MODE_EAX:
        rc = aead_eax_any_final_encrypt(st->opaque, out, out_cap, out_len, tag,
                                        tag_len);
        break;
    case AEAD_MODE_OCB:
        rc = aead_ocb_any_final_encrypt(st->opaque, out, out_cap, out_len, tag,
                                        tag_len);
        break;
    default:
        rc = AEAD_ERR_NOT_SUPPORTED;
        break;
    }
    any_restore(st);
    return rc;
}

aead_status aead_any_stream_final_decrypt(aead_any_stream *st, uint8_t *out,
                                          size_t out_cap, size_t *out_len,
                                          const uint8_t *tag, size_t tag_len)
{
    aead_mode mode = any_mode_get(st);
    aead_status rc;

    if (mode == AEAD_MODE_NONE) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    (void)any_retag(st);
    switch (mode) {
    case AEAD_MODE_GCM:
        rc = aead_gcm_any_final_decrypt(st->opaque, out, out_cap, out_len, tag,
                                        tag_len);
        break;
    case AEAD_MODE_CCM:
        rc = aead_ccm_any_final_decrypt(st->opaque, out, out_cap, out_len, tag,
                                        tag_len);
        break;
    case AEAD_MODE_EAX:
        rc = aead_eax_any_final_decrypt(st->opaque, out, out_cap, out_len, tag,
                                        tag_len);
        break;
    case AEAD_MODE_OCB:
        rc = aead_ocb_any_final_decrypt(st->opaque, out, out_cap, out_len, tag,
                                        tag_len);
        break;
    default:
        rc = AEAD_ERR_NOT_SUPPORTED;
        break;
    }
    any_restore(st);
    return rc;
}

void aead_any_stream_clear(aead_any_stream *st)
{
    if (st != NULL) {
        aead_secure_zero(st, sizeof(*st));
    }
}

aead_mode aead_any_stream_mode(const aead_any_stream *st)
{
    return any_mode_get(st);
}

/* ------------------------------------------------------------------ */
/* Generic aead_seal / aead_open                                       */
/* ------------------------------------------------------------------ */

static aead_status params_check(const aead_aead_params *p, int decrypt)
{
    if (p == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (p->flags != AEAD_FLAG_NONE && p->flags != AEAD_FLAG_VERIFY_ONLY) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (!aead_mode_is_aead(p->mode)) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (!aead_nonce_len_valid(p->mode, p->nonce_len)) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (!aead_tag_len_valid(p->mode, p->tag_len)) {
        return AEAD_ERR_TAG_LEN;
    }
    if (p->ad_count != 0u && p->ad == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (p->nonce == NULL && p->nonce_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (p->in == NULL && p->in_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (p->tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (decrypt) {
        if (p->out == NULL && (p->flags & AEAD_FLAG_VERIFY_ONLY) == 0u) {
            return AEAD_ERR_NULL_PTR;
        }
    } else if (p->out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (p->out != NULL && p->out_cap < p->in_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    switch (p->mode) {
    case AEAD_MODE_GCM:
    case AEAD_MODE_CCM:
    case AEAD_MODE_EAX:
    case AEAD_MODE_OCB:
        if (p->key == NULL) {
            return AEAD_ERR_NULL_PTR;
        }
        break;
    case AEAD_MODE_SIV:
    case AEAD_MODE_GCM_SIV:
        if (p->siv_key == NULL) {
            return AEAD_ERR_NULL_PTR;
        }
        break;
    case AEAD_MODE_CHACHA20_POLY1305:
    case AEAD_MODE_XCHACHA20_POLY1305:
        if (p->raw_key == NULL) {
            return AEAD_ERR_NULL_PTR;
        }
        break;
    default:
        return AEAD_ERR_NOT_SUPPORTED;
    }
    return AEAD_OK;
}

/*
 * Flatten ordered AD components into the single contiguous AAD that every
 * mode except SIV expects.  The public struct allows an arbitrary number of
 * components, so a small bounded stack buffer is used for the common case and
 * the operation is rejected when the total does not fit: the alternative would
 * be an allocation, which invariant I1 forbids.
 */
#define AEAD_AD_FLAT_MAX 1024u

static aead_status flatten_ad(const aead_buf *ad, size_t count, uint8_t *buf,
                              size_t cap, size_t *out_len)
{
    size_t total = 0u;
    size_t i;

    for (i = 0u; i < count; i++) {
        if (ad[i].ptr == NULL && ad[i].len != 0u) {
            return AEAD_ERR_NULL_PTR;
        }
        if (ad[i].len > cap || total > cap - ad[i].len) {
            return AEAD_ERR_LENGTH_LIMIT;
        }
        if (ad[i].len != 0u) {
            memcpy(buf + total, ad[i].ptr, ad[i].len);
        }
        total += ad[i].len;
    }
    *out_len = total;
    return AEAD_OK;
}

aead_status aead_seal(const aead_aead_params *params)
{
    aead_status st;

    st = params_check(params, 0);
    if (st != AEAD_OK) {
        return st;
    }
    switch (params->mode) {
    case AEAD_MODE_GCM:
        if (params->ad_count > 1u) {
            uint8_t flat[AEAD_AD_FLAT_MAX];
            size_t n = 0u;

            st = flatten_ad(params->ad, params->ad_count, flat, sizeof(flat),
                            &n);
            if (st != AEAD_OK) {
                return st;
            }
            st = aead_gcm_seal(params->key, params->nonce, params->nonce_len,
                               n ? flat : NULL, n, params->in, params->in_len,
                               params->out, params->out_cap, params->tag,
                               params->tag_len);
            aead_secure_zero(flat, sizeof(flat));
            return st;
        }
        return aead_gcm_seal(params->key, params->nonce, params->nonce_len,
                             params->ad_count ? params->ad[0].ptr : NULL,
                             params->ad_count ? params->ad[0].len : 0u,
                             params->in, params->in_len, params->out,
                             params->out_cap, params->tag, params->tag_len);
    case AEAD_MODE_CCM:
    case AEAD_MODE_EAX:
    case AEAD_MODE_OCB:
        if (params->ad_count > 1u) {
            uint8_t flat[AEAD_AD_FLAT_MAX];
            size_t n = 0u;

            st = flatten_ad(params->ad, params->ad_count, flat, sizeof(flat),
                            &n);
            if (st != AEAD_OK) {
                return st;
            }
            if (params->mode == AEAD_MODE_CCM) {
                st = aead_ccm_seal(params->key, params->nonce,
                                   params->nonce_len, n ? flat : NULL, n,
                                   params->in, params->in_len, params->out,
                                   params->out_cap, params->tag,
                                   params->tag_len);
            } else if (params->mode == AEAD_MODE_EAX) {
                st = aead_eax_seal(params->key, params->nonce,
                                   params->nonce_len, n ? flat : NULL, n,
                                   params->in, params->in_len, params->out,
                                   params->out_cap, params->tag,
                                   params->tag_len);
            } else {
                st = aead_ocb_seal(params->key, params->nonce,
                                   params->nonce_len, n ? flat : NULL, n,
                                   params->in, params->in_len, params->out,
                                   params->out_cap, params->tag,
                                   params->tag_len);
            }
            aead_secure_zero(flat, sizeof(flat));
            return st;
        }
        {
            const uint8_t *aad = params->ad_count ? params->ad[0].ptr : NULL;
            size_t aad_len = params->ad_count ? params->ad[0].len : 0u;

            if (params->mode == AEAD_MODE_CCM) {
                return aead_ccm_seal(params->key, params->nonce,
                                     params->nonce_len, aad, aad_len,
                                     params->in, params->in_len, params->out,
                                     params->out_cap, params->tag,
                                     params->tag_len);
            }
            if (params->mode == AEAD_MODE_EAX) {
                return aead_eax_seal(params->key, params->nonce,
                                     params->nonce_len, aad, aad_len,
                                     params->in, params->in_len, params->out,
                                     params->out_cap, params->tag,
                                     params->tag_len);
            }
            return aead_ocb_seal(params->key, params->nonce, params->nonce_len,
                                 aad, aad_len, params->in, params->in_len,
                                 params->out, params->out_cap, params->tag,
                                 params->tag_len);
        }
    case AEAD_MODE_SIV:
        return aead_siv_seal_extra(params->siv_key, params->ad,
                                   params->ad_count, params->nonce,
                                   params->nonce_len, params->in,
                                   params->in_len, params->out,
                                   params->out_cap, params->tag,
                                   params->tag_len);
    case AEAD_MODE_GCM_SIV:
        /* GCM-SIV has one AAD string; multiple components are concatenated
         * like every other non-SIV mode. */
        if (params->ad_count > 1u) {
            uint8_t flat[AEAD_AD_FLAT_MAX];
            size_t n = 0u;

            st = flatten_ad(params->ad, params->ad_count, flat, sizeof(flat),
                            &n);
            if (st != AEAD_OK) {
                return st;
            }
            st = aead_gcm_siv_seal(params->siv_key, params->nonce,
                                   params->nonce_len, n ? flat : NULL, n,
                                   params->in, params->in_len, params->out,
                                   params->out_cap, params->tag,
                                   params->tag_len);
            aead_secure_zero(flat, sizeof(flat));
            return st;
        }
        return aead_gcm_siv_seal(params->siv_key, params->nonce,
                                 params->nonce_len,
                                 params->ad_count ? params->ad[0].ptr : NULL,
                                 params->ad_count ? params->ad[0].len : 0u,
                                 params->in, params->in_len, params->out,
                                 params->out_cap, params->tag, params->tag_len);
    default:
        /* ChaCha20-Poly1305 and XChaCha20-Poly1305: the nonce length selects
         * the variant, so both modes land on the same entry point. */
        if (params->ad_count > 1u) {
            uint8_t flat[AEAD_AD_FLAT_MAX];
            size_t n = 0u;

            st = flatten_ad(params->ad, params->ad_count, flat, sizeof(flat),
                            &n);
            if (st != AEAD_OK) {
                return st;
            }
            st = aead_chacha20_poly1305_seal(params->raw_key, params->nonce,
                                             params->nonce_len,
                                             n ? flat : NULL, n, params->in,
                                             params->in_len, params->out,
                                             params->out_cap, params->tag,
                                             params->tag_len);
            aead_secure_zero(flat, sizeof(flat));
            return st;
        }
        return aead_chacha20_poly1305_seal(
            params->raw_key, params->nonce, params->nonce_len,
            params->ad_count ? params->ad[0].ptr : NULL,
            params->ad_count ? params->ad[0].len : 0u, params->in,
            params->in_len, params->out, params->out_cap, params->tag,
            params->tag_len);
    }
}

aead_status aead_open(const aead_aead_params *params)
{
    aead_status st;

    st = params_check(params, 1);
    if (st != AEAD_OK) {
        return st;
    }
    switch (params->mode) {
    case AEAD_MODE_GCM:
    case AEAD_MODE_CCM:
    case AEAD_MODE_EAX:
    case AEAD_MODE_OCB: {
        const uint8_t *aad = params->ad_count ? params->ad[0].ptr : NULL;
        size_t aad_len = params->ad_count ? params->ad[0].len : 0u;
        uint8_t flat[AEAD_AD_FLAT_MAX];

        if (params->ad_count > 1u) {
            st = flatten_ad(params->ad, params->ad_count, flat, sizeof(flat),
                            &aad_len);
            if (st != AEAD_OK) {
                return st;
            }
            aad = aad_len ? flat : NULL;
        }
        if (params->mode == AEAD_MODE_GCM) {
            st = aead_gcm_open(params->key, params->nonce, params->nonce_len,
                               aad, aad_len, params->in, params->in_len,
                               params->out, params->out_cap, params->tag,
                               params->tag_len);
        } else if (params->mode == AEAD_MODE_CCM) {
            st = aead_ccm_open(params->key, params->nonce, params->nonce_len,
                               aad, aad_len, params->in, params->in_len,
                               params->out, params->out_cap, params->tag,
                               params->tag_len);
        } else if (params->mode == AEAD_MODE_EAX) {
            st = aead_eax_open(params->key, params->nonce, params->nonce_len,
                               aad, aad_len, params->in, params->in_len,
                               params->out, params->out_cap, params->tag,
                               params->tag_len);
        } else {
            st = aead_ocb_open(params->key, params->nonce, params->nonce_len,
                               aad, aad_len, params->in, params->in_len,
                               params->out, params->out_cap, params->tag,
                               params->tag_len);
        }
        aead_secure_zero(flat, sizeof(flat));
        return st;
    }
    case AEAD_MODE_SIV:
        return aead_siv_open_extra(params->siv_key, params->ad,
                                   params->ad_count, params->nonce,
                                   params->nonce_len, params->in,
                                   params->in_len, params->out,
                                   params->out_cap, params->tag,
                                   params->tag_len);
    case AEAD_MODE_GCM_SIV:
        if (params->ad_count > 1u) {
            uint8_t flat[AEAD_AD_FLAT_MAX];
            size_t n = 0u;

            st = flatten_ad(params->ad, params->ad_count, flat, sizeof(flat),
                            &n);
            if (st != AEAD_OK) {
                return st;
            }
            st = aead_gcm_siv_open(params->siv_key, params->nonce,
                                   params->nonce_len, n ? flat : NULL, n,
                                   params->in, params->in_len, params->out,
                                   params->out_cap, params->tag,
                                   params->tag_len);
            aead_secure_zero(flat, sizeof(flat));
            return st;
        }
        return aead_gcm_siv_open(params->siv_key, params->nonce,
                                 params->nonce_len,
                                 params->ad_count ? params->ad[0].ptr : NULL,
                                 params->ad_count ? params->ad[0].len : 0u,
                                 params->in, params->in_len, params->out,
                                 params->out_cap, params->tag, params->tag_len);
    default:
        if (params->ad_count > 1u) {
            uint8_t flat[AEAD_AD_FLAT_MAX];
            size_t n = 0u;

            st = flatten_ad(params->ad, params->ad_count, flat, sizeof(flat),
                            &n);
            if (st != AEAD_OK) {
                return st;
            }
            st = aead_chacha20_poly1305_open(params->raw_key, params->nonce,
                                             params->nonce_len,
                                             n ? flat : NULL, n, params->in,
                                             params->in_len, params->out,
                                             params->out_cap, params->tag,
                                             params->tag_len);
            aead_secure_zero(flat, sizeof(flat));
            return st;
        }
        return aead_chacha20_poly1305_open(
            params->raw_key, params->nonce, params->nonce_len,
            params->ad_count ? params->ad[0].ptr : NULL,
            params->ad_count ? params->ad[0].len : 0u, params->in,
            params->in_len, params->out, params->out_cap, params->tag,
            params->tag_len);
    }
}
