/*
 * aead_ccm.c -- AES-CCM and SM4-CCM (NIST SP 800-38C).
 *
 * CCM is not an online mode: B0 encodes the message length, so both totals
 * must be known before the first byte is processed.  That is why the streaming
 * initialisers for CCM take plain `aad_len`/`msg_len` with no len_known flag,
 * and why aead_any_stream_init rejects CCM when either flag is 0.
 *
 * One pass is enough.  The CTR keystream does not depend on the plaintext, so
 * each 16-byte block is fed to CBC-MAC and XORed with S_i in the same loop; the
 * textbook two-pass description assumes a two-pass implementation.
 *
 * Block construction, all big-endian:
 *   B0     flags || nonce || [msg_len]_L
 *          flags = 64*Adata + 8*((tag_len-2)/2) + (L-1)
 *   A_i    [L-1]_8 || nonce || [i]_L          (i = 0 .. 2^(8L)-1)
 *   tag    CBC-MAC result xor S_0, truncated to tag_len
 *
 * The AAD length prefix is 2 bytes below 2^16 - 2^8, 0xFF||0xFE || 4 bytes
 * below 2^32, and 0xFF||0xFF || 8 bytes above (SP 800-38C A.2.2).
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_any_internal.h"
#include "aead_modes_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* State flags. */
#define CCM_F_HEADER 0x01u   /* B0 and the AAD length prefix are absorbed */
#define CCM_F_DATA   0x02u   /* the AAD phase is closed                   */

static int ccm_tag_ok(size_t tag_len)
{
    return tag_len == 4u || tag_len == 6u || tag_len == 8u || tag_len == 10u
        || tag_len == 12u || tag_len == 14u || tag_len == 16u;
}

static aead_ccm_state *ccm_of(void *st)
{
    return (aead_ccm_state *)st;
}

static aead_status ccm_ref(const aead_ccm_state *s, aead_cipher_ref *ref)
{
    return aead_cipher_ref_init_raw(ref, s->key + AEAD_KEY_OFF_RK,
                                    (unsigned)s->hdr.rounds,
                                    (aead_cipher)s->hdr.cipher,
                                    (aead_backend)s->hdr.backend);
}

/* mac = E(mac xor block) */
static void ccm_mac_block(const aead_cipher_ref *ref, uint8_t mac[16],
                          const uint8_t block[16])
{
    uint8_t x[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        x[i] = (uint8_t)(mac[i] ^ block[i]);
    }
    aead_cipher_encrypt_block(ref, mac, x);
    aead_secure_zero(x, sizeof(x));
}

/* A_i for counter value i (0 <= i < 2^(8L)). */
static void ccm_ctr_block(const uint8_t a0[16], size_t L, uint64_t i,
                          uint8_t out[16])
{
    memcpy(out, a0, 16u);
    aead_store_be_partial(out + 16u - L, L, i);
}

/*
 * Absorb B0 and the AAD length prefix.  The prefix and the AAD bytes form ONE
 * byte string that is zero-padded to a block boundary, so the prefix is placed
 * in the carry buffer rather than MACed on its own.
 */
static void ccm_feed_header(const aead_cipher_ref *ref, aead_ccm_state *s)
{
    uint8_t b0[16];
    size_t prefix;

    if ((s->flags & CCM_F_HEADER) != 0u) {
        return;
    }

    b0[0] = (uint8_t)((s->aad_len != 0u ? 0x40u : 0x00u)
                      | (uint8_t)(((s->tag_len - 2u) / 2u) << 3)
                      | (uint8_t)(s->L - 1u));
    memcpy(b0 + 1, s->A0 + 1, 15u - (size_t)s->L);
    aead_store_be_partial(b0 + 16u - (size_t)s->L, (size_t)s->L, s->msg_len);
    ccm_mac_block(ref, s->mac, b0);
    aead_secure_zero(b0, sizeof(b0));

    memset(s->buf, 0, 16u);
    s->buflen = 0u;
    if (s->aad_len != 0u) {
        if (s->aad_len < 0xff00u) {
            aead_store_be_partial(s->buf, 2u, s->aad_len);
            prefix = 2u;
        } else if (s->aad_len <= 0xffffffffu) {
            s->buf[0] = 0xffu;
            s->buf[1] = 0xfeu;
            aead_store_be_partial(s->buf + 2, 4u, s->aad_len);
            prefix = 6u;
        } else {
            s->buf[0] = 0xffu;
            s->buf[1] = 0xffu;
            aead_store_be_partial(s->buf + 2, 8u, s->aad_len);
            prefix = 10u;
        }
        s->buflen = (uint8_t)prefix;
    }
    s->flags |= CCM_F_HEADER;
}

/* Zero-pad the AAD carry and close the AAD phase. */
static void ccm_flush_aad(const aead_cipher_ref *ref, aead_ccm_state *s)
{
    ccm_feed_header(ref, s);
    if (s->buflen != 0u) {
        uint8_t last[16];

        memset(last, 0, 16u);
        memcpy(last, s->buf, (size_t)s->buflen);
        ccm_mac_block(ref, s->mac, last);
        aead_secure_zero(last, sizeof(last));
    }
    memset(s->buf, 0, 16u);
    s->buflen = 0u;
    s->flags |= CCM_F_DATA;
}

/* ------------------------------------------------------------------ */
/* Init                                                                */
/* ------------------------------------------------------------------ */

static aead_status ccm_init(aead_ccm_state *s, const aead_key *key,
                            const uint8_t *nonce, size_t nonce_len,
                            size_t aad_len, size_t msg_len, size_t tag_len,
                            int decrypt)
{
    aead_cipher_ref ref;
    aead_status st;
    size_t L;

    if (s == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(s, 0, sizeof(*s));

    st = aead_cipher_ref_init(&ref, key, 1, 1);
    if (st != AEAD_OK) {
        return st;
    }
    if (nonce == NULL && nonce_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nonce_len < 7u || nonce_len > 13u) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (!ccm_tag_ok(tag_len)) {
        return AEAD_ERR_TAG_LEN;
    }
    L = 15u - nonce_len;
    /*
     * msg_len must be representable in L bytes.  For L == 8 the bound is
     * exactly 2^64, i.e. every size_t is admissible, so the comparison has to
     * avoid shifting by 64 (undefined behaviour).
     */
    if (L < 8u && (uint64_t)msg_len >= ((uint64_t)1 << (8u * (unsigned)L))) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    memcpy(s->key, key->opaque, sizeof(s->key));
    aead_hdr_init(s, AEAD_CTX_KIND_CCM_STREAM, ref.cipher,
                  (aead_backend)AEAD_KEY_HDR(key)->backend,
                  AEAD_KEY_HDR(key)->rounds, AEAD_KEY_HDR(key)->key_len, 0u);
    s->hdr.state = (uint8_t)AEAD_STATE_READY;

    /* A0: flags = L-1, then the nonce, then a zero counter. */
    memset(s->A0, 0, 16u);
    s->A0[0] = (uint8_t)(L - 1u);
    memcpy(s->A0 + 1, nonce, nonce_len);
    s->L = (uint8_t)L;
    s->tag_len = (uint8_t)tag_len;
    s->aad_len = (uint64_t)aad_len;
    s->msg_len = (uint64_t)msg_len;
    s->dir = (uint8_t)(decrypt ? 1 : 0);
    s->flags = 0u;
    s->counter = 1u;              /* A_1 is the first data block */
    return AEAD_OK;
}

static aead_status ccm_aad(void *vst, const uint8_t *aad, size_t len)
{
    aead_ccm_state *s = ccm_of(vst);
    aead_cipher_ref ref;
    aead_status st;
    size_t i = 0u;

    if (s == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_CCM_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if ((s->flags & CCM_F_DATA) != 0u
        || s->hdr.state == (uint8_t)AEAD_STATE_DATA
        || s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    if (aad == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len == 0u) {
        return AEAD_OK;                  /* I7: no phase change */
    }
    if ((uint64_t)len > s->aad_len || s->aad_processed > s->aad_len
        || (uint64_t)len > s->aad_len - s->aad_processed) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    st = ccm_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    s->hdr.state = (uint8_t)AEAD_STATE_AAD;
    ccm_feed_header(&ref, s);

    while (i < len) {
        size_t n = 16u - (size_t)s->buflen;

        if (n > len - i) {
            n = len - i;
        }
        memcpy(s->buf + s->buflen, aad + i, n);
        s->buflen = (uint8_t)(s->buflen + (uint8_t)n);
        i += n;
        if (s->buflen == 16u) {
            ccm_mac_block(&ref, s->mac, s->buf);
            s->buflen = 0u;
        }
    }
    s->aad_processed += (uint64_t)len;
    return AEAD_OK;
}

static aead_status ccm_update(void *vst, const uint8_t *in, size_t len,
                              uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_ccm_state *s = ccm_of(vst);
    aead_cipher_ref ref;
    aead_status st;
    size_t off = 0u;
    int decrypt;

    if (s == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_CCM_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    st = aead_stream_update_validate(in, len, out, out_cap, out_len);
    if (st != AEAD_OK) {
        return st;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    if ((uint64_t)len > s->msg_len || s->processed > s->msg_len
        || (uint64_t)len > s->msg_len - s->processed) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    st = ccm_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    if ((s->flags & CCM_F_DATA) == 0u) {
        ccm_flush_aad(&ref, s);
    }
    s->hdr.state = (uint8_t)AEAD_STATE_DATA;
    decrypt = s->dir != 0u;

    while (off < len) {
        size_t poff = (size_t)(s->processed % 16u);
        size_t n = 16u - poff;
        size_t j;

        if (n > len - off) {
            n = len - off;
        }
        if (poff == 0u) {
            /* A fresh block: derive and cache the keystream in the context so
             * a call that ends mid-block continues correctly. */
            uint8_t ctr[16];

            ccm_ctr_block(s->A0, (size_t)s->L, s->counter, ctr);
            aead_cipher_encrypt_block(&ref, s->ks, ctr);
            aead_secure_zero(ctr, sizeof(ctr));
        }
        for (j = 0u; j < n; j++) {
            uint8_t cb = in[off + j];
            uint8_t pb = (uint8_t)(cb ^ s->ks[poff + j]);

            out[off + j] = pb;
            s->buf[poff + j] = decrypt ? pb : cb;
        }
        s->processed += (uint64_t)n;
        off += n;
        if (poff + n == 16u) {
            ccm_mac_block(&ref, s->mac, s->buf);
            s->counter++;
        }
    }
    *out_len = len;
    return AEAD_OK;
}

/* Raw tag: CBC-MAC result xor S_0. */
static void ccm_tag(const aead_ccm_state *s, const aead_cipher_ref *ref,
                    uint8_t tag[16])
{
    uint8_t mac[16];
    uint8_t s0[16];
    uint8_t a0[16];

    memcpy(mac, s->mac, 16u);
    if (s->processed % 16u != 0u) {
        uint8_t last[16];

        memset(last, 0, 16u);
        memcpy(last, s->buf, (size_t)(s->processed % 16u));
        ccm_mac_block(ref, mac, last);
        aead_secure_zero(last, sizeof(last));
    }
    ccm_ctr_block(s->A0, (size_t)s->L, 0u, a0);
    aead_cipher_encrypt_block(ref, s0, a0);
    aead_xor16(mac, s0);
    memcpy(tag, mac, 16u);

    aead_secure_zero(mac, sizeof(mac));
    aead_secure_zero(s0, sizeof(s0));
    aead_secure_zero(a0, sizeof(a0));
}

static aead_status ccm_final_common(aead_ccm_state *s, int decrypt,
                                    size_t tag_len, const uint8_t *tag_in,
                                    uint8_t *tag_out)
{
    aead_cipher_ref ref;
    aead_status st;
    uint8_t full[16];

    st = ccm_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    if ((s->flags & CCM_F_DATA) == 0u) {
        ccm_flush_aad(&ref, s);
    }
    ccm_tag(s, &ref, full);
    if (decrypt) {
        int bad = aead_tag_equal(full, tag_in, tag_len);

        aead_secure_zero(full, sizeof(full));
        return bad != 0 ? AEAD_ERR_AUTH_FAILED : AEAD_OK;
    }
    memcpy(tag_out, full, tag_len);
    aead_secure_zero(full, sizeof(full));
    return AEAD_OK;
}

static aead_status ccm_final_encrypt(void *vst, uint8_t *out, size_t out_cap,
                                     size_t *out_len, uint8_t *tag,
                                     size_t tag_len)
{
    aead_ccm_state *s = ccm_of(vst);
    aead_status st;

    if (s == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_CCM_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (out == NULL && out_cap != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (tag_len != (size_t)s->tag_len) {
        return AEAD_ERR_TAG_LEN;
    }
    if (s->processed != s->msg_len) {
        /* The announced length was not delivered, so the tag would describe a
         * different message.  Refuse rather than mislead. */
        return AEAD_ERR_STATE;
    }
    st = ccm_final_common(s, 0, tag_len, NULL, tag);
    s->hdr.state = (uint8_t)AEAD_STATE_FINAL;
    return st;
}

static aead_status ccm_final_decrypt(void *vst, uint8_t *out, size_t out_cap,
                                     size_t *out_len, const uint8_t *tag,
                                     size_t tag_len)
{
    aead_ccm_state *s = ccm_of(vst);
    aead_status st;

    if (s == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_CCM_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (out == NULL && out_cap != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (tag_len != (size_t)s->tag_len) {
        return AEAD_ERR_TAG_LEN;
    }
    if (s->processed != s->msg_len) {
        return AEAD_ERR_STATE;
    }
    st = ccm_final_common(s, 1, tag_len, tag, NULL);
    s->hdr.state = (uint8_t)AEAD_STATE_FINAL;
    return st;
}

static void ccm_clear(void *vst)
{
    if (vst != NULL) {
        aead_secure_zero(vst, AEAD_CCM_STREAM_BYTES);
    }
}

/* ------------------------------------------------------------------ */
/* One-shot                                                            */
/* ------------------------------------------------------------------ */

static aead_status ccm_seal_impl(const aead_key *key, int allow_sm4,
                                 const uint8_t *nonce, size_t nonce_len,
                                 const uint8_t *aad, size_t aad_len,
                                 const uint8_t *in, size_t in_len,
                                 uint8_t *out, size_t out_cap, uint8_t *tag,
                                 size_t tag_len)
{
    aead_ccm_state s;
    aead_status st;
    size_t written = 0u;
    size_t fin = 0u;
    aead_cipher_ref ref;

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 0);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_cipher_ref_init(&ref, key, allow_sm4, !allow_sm4);
    if (st != AEAD_OK) {
        return st;
    }
    st = ccm_init(&s, key, nonce, nonce_len, aad_len, in_len, tag_len, 0);
    if (st != AEAD_OK) {
        return st;
    }
    if (aad_len != 0u) {
        st = ccm_aad(&s, aad, aad_len);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    if (in_len != 0u) {
        st = ccm_update(&s, in, in_len, out, out_cap, &written);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    st = ccm_final_encrypt(&s, out, out_cap, &fin, tag, tag_len);
    aead_secure_zero(&s, sizeof(s));
    return st;
}

static aead_status ccm_open_impl(const aead_key *key, int allow_sm4,
                                 const uint8_t *nonce, size_t nonce_len,
                                 const uint8_t *aad, size_t aad_len,
                                 const uint8_t *in, size_t in_len,
                                 uint8_t *out, size_t out_cap,
                                 const uint8_t *tag, size_t tag_len)
{
    aead_ccm_state s;
    aead_status st;
    size_t written = 0u;
    size_t fin = 0u;
    aead_cipher_ref ref;
    int verify_only = (out == NULL);

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 1);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_cipher_ref_init(&ref, key, allow_sm4, !allow_sm4);
    if (st != AEAD_OK) {
        return st;
    }
    st = ccm_init(&s, key, nonce, nonce_len, aad_len, in_len, tag_len, 1);
    if (st != AEAD_OK) {
        return st;
    }
    if (aad_len != 0u) {
        st = ccm_aad(&s, aad, aad_len);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    if (in_len != 0u) {
        if (verify_only) {
            uint8_t scratch[256];
            size_t off = 0u;

            while (off < in_len) {
                size_t n = in_len - off;

                if (n > sizeof(scratch)) {
                    n = sizeof(scratch);
                }
                st = ccm_update(&s, in + off, n, scratch, sizeof(scratch),
                                &written);
                aead_secure_zero(scratch, sizeof(scratch));
                if (st != AEAD_OK) {
                    aead_secure_zero(&s, sizeof(s));
                    return st;
                }
                off += n;
            }
        } else {
            st = ccm_update(&s, in, in_len, out, out_cap, &written);
            if (st != AEAD_OK) {
                aead_secure_zero(&s, sizeof(s));
                return st;
            }
        }
    }
    st = ccm_final_decrypt(&s, out, out_cap, &fin, tag, tag_len);
    aead_secure_zero(&s, sizeof(s));
    if (st == AEAD_ERR_AUTH_FAILED) {
        if (!verify_only) {
            aead_secure_zero(out, out_cap);
        }
        return st;
    }
    return st;
}

aead_status aead_ccm_seal(const aead_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          uint8_t *tag, size_t tag_len)
{
    return ccm_seal_impl(key, 0, nonce, nonce_len, aad, aad_len, in, in_len,
                         out, out_cap, tag, tag_len);
}

aead_status aead_ccm_open(const aead_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          const uint8_t *tag, size_t tag_len)
{
    return ccm_open_impl(key, 0, nonce, nonce_len, aad, aad_len, in, in_len,
                         out, out_cap, tag, tag_len);
}

aead_status aead_sm4_ccm_seal(const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              const uint8_t *aad, size_t aad_len,
                              const uint8_t *in, size_t in_len,
                              uint8_t *out, size_t out_cap,
                              uint8_t *tag, size_t tag_len)
{
    return ccm_seal_impl(key, 1, nonce, nonce_len, aad, aad_len, in, in_len,
                         out, out_cap, tag, tag_len);
}

aead_status aead_sm4_ccm_open(const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              const uint8_t *aad, size_t aad_len,
                              const uint8_t *in, size_t in_len,
                              uint8_t *out, size_t out_cap,
                              const uint8_t *tag, size_t tag_len)
{
    return ccm_open_impl(key, 1, nonce, nonce_len, aad, aad_len, in, in_len,
                         out, out_cap, tag, tag_len);
}

aead_status aead_ccm_stream_init(aead_ccm_stream *st, const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, size_t msg_len,
                                 size_t tag_len)
{
    return ccm_init(ccm_of(st), key, nonce, nonce_len, aad_len, msg_len,
                    tag_len, 0);
}

aead_status aead_ccm_stream_init_decrypt(aead_ccm_stream *st,
                                         const aead_key *key,
                                         const uint8_t *nonce, size_t nonce_len,
                                         size_t aad_len, size_t msg_len,
                                         size_t tag_len)
{
    return ccm_init(ccm_of(st), key, nonce, nonce_len, aad_len, msg_len,
                    tag_len, 1);
}

aead_status aead_ccm_stream_aad(aead_ccm_stream *st, const uint8_t *aad,
                                size_t len)
{
    return ccm_aad(st, aad, len);
}

aead_status aead_ccm_stream_update(aead_ccm_stream *st, const uint8_t *in,
                                   size_t len, uint8_t *out, size_t out_cap,
                                   size_t *out_len)
{
    return ccm_update(st, in, len, out, out_cap, out_len);
}

aead_status aead_ccm_stream_final_encrypt(aead_ccm_stream *st, uint8_t *out,
                                          size_t out_cap, size_t *out_len,
                                          uint8_t *tag, size_t tag_len)
{
    return ccm_final_encrypt(st, out, out_cap, out_len, tag, tag_len);
}

aead_status aead_ccm_stream_final_decrypt(aead_ccm_stream *st, uint8_t *out,
                                          size_t out_cap, size_t *out_len,
                                          const uint8_t *tag, size_t tag_len)
{
    return ccm_final_decrypt(st, out, out_cap, out_len, tag, tag_len);
}

void aead_ccm_stream_clear(aead_ccm_stream *st)
{
    ccm_clear(st);
}

/* ------------------------------------------------------------------ */
/* aead_any_stream hooks                                               */
/* ------------------------------------------------------------------ */

aead_status aead_ccm_any_init(void *st, const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              size_t aad_len, int aad_len_known, size_t msg_len,
                              int msg_len_known, size_t tag_len, int decrypt)
{
    /* CCM needs both totals up front; the flag is not a suggestion. */
    if (!aad_len_known || !msg_len_known) {
        return AEAD_ERR_INVALID_ARG;
    }
    return ccm_init(ccm_of(st), key, nonce, nonce_len, aad_len, msg_len,
                    tag_len, decrypt);
}

aead_status aead_ccm_any_aad(void *st, const uint8_t *aad, size_t len)
{
    return ccm_aad(st, aad, len);
}

aead_status aead_ccm_any_update(void *st, const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len)
{
    return ccm_update(st, in, len, out, out_cap, out_len);
}

aead_status aead_ccm_any_final_encrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, uint8_t *tag,
                                       size_t tag_len)
{
    return ccm_final_encrypt(st, out, out_cap, out_len, tag, tag_len);
}

aead_status aead_ccm_any_final_decrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, const uint8_t *tag,
                                       size_t tag_len)
{
    return ccm_final_decrypt(st, out, out_cap, out_len, tag, tag_len);
}

void aead_ccm_any_clear(void *st)
{
    ccm_clear(st);
}
