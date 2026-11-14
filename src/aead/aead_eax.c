/*
 * aead_eax.c -- AES-EAX (Bellare-Rogaway-Wagner, "EAX: A Conventional
 * Authenticated-Encryption Mode").
 *
 *   OMAC^i(M) = CMAC(K, [i]_128 || M)      [i]_128 is 15 zero bytes then i
 *   N         = OMAC^0(nonce)
 *   H         = OMAC^1(header)
 *   C         = CTR(K, N, plaintext)       full 128-bit counter, N is IV
 *   tag       = (N xor H xor OMAC^2(plaintext))[0..tag_len-1]
 *
 * The tag is over the PLAINTEXT, not the ciphertext, which is what lets a
 * decryptor authenticate before releasing anything useful.  Truncation takes
 * the leftmost bytes (EAX paper section 4).
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_any_internal.h"
#include "aead_modes_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static aead_eax_state *eax_of(void *st)
{
    return (aead_eax_state *)st;
}

static aead_status eax_ref(const aead_eax_state *s, aead_cipher_ref *ref)
{
    return aead_cipher_ref_init_raw(ref, s->key + AEAD_KEY_OFF_RK,
                                    (unsigned)s->hdr.rounds,
                                    (aead_cipher)s->hdr.cipher,
                                    (aead_backend)s->hdr.backend);
}

/* The 16-byte domain-separation prefix for OMAC^i. */
static void eax_omac_prefix(uint8_t out[16], unsigned i)
{
    memset(out, 0, 16u);
    out[15] = (uint8_t)i;
}

/* OMAC^i over a complete buffer: one CMAC of prefix || data. */
static void eax_omac(const aead_cipher_ref *ref, unsigned i,
                     const uint8_t *data, size_t len, uint8_t out[16])
{
    uint8_t chain[16];
    uint8_t buf[16];
    uint8_t buflen;
    uint8_t prefix[16];

    aead_cmac_chain_init(chain, buf, &buflen);
    eax_omac_prefix(prefix, i);
    aead_cmac_chain_update(ref, chain, buf, &buflen, prefix, 16u);
    if (len != 0u) {
        aead_cmac_chain_update(ref, chain, buf, &buflen, data, len);
    }
    aead_cmac_chain_final(ref, chain, buf, buflen, out);
    aead_secure_zero(chain, sizeof(chain));
    aead_secure_zero(buf, sizeof(buf));
    aead_secure_zero(prefix, sizeof(prefix));
}

/* Full 128-bit big-endian increment of the CTR block. */
static void eax_ctr_inc(uint8_t ctr[16])
{
    int i;

    for (i = 15; i >= 0; i--) {
        ctr[i] = (uint8_t)(ctr[i] + 1u);
        if (ctr[i] != 0u) {
            break;
        }
    }
}

/* ------------------------------------------------------------------ */
/* Init                                                                */
/* ------------------------------------------------------------------ */

static aead_status eax_init(aead_eax_state *s, const aead_key *key,
                            const uint8_t *nonce, size_t nonce_len,
                            size_t aad_len, int aad_len_known, size_t msg_len,
                            int msg_len_known, size_t tag_len, int decrypt)
{
    aead_cipher_ref ref;
    aead_status st;
    uint8_t nonce_mac[16];

    if (s == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(s, 0, sizeof(*s));

    st = aead_cipher_ref_init(&ref, key, 0, 1);
    if (st != AEAD_OK) {
        return st;
    }
    if (nonce == NULL && nonce_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nonce_len == 0u || nonce_len > 0xffffffffu) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (tag_len == 0u || tag_len > 16u) {
        return AEAD_ERR_TAG_LEN;
    }
    if (aad_len_known && AEAD_LEN_EXCEEDS(aad_len, AEAD_CCM_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (msg_len_known && AEAD_LEN_EXCEEDS(msg_len, AEAD_CCM_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    memcpy(s->key, key->opaque, sizeof(s->key));
    aead_hdr_init(s, AEAD_CTX_KIND_EAX_STREAM, ref.cipher,
                  (aead_backend)AEAD_KEY_HDR(key)->backend,
                  AEAD_KEY_HDR(key)->rounds, AEAD_KEY_HDR(key)->key_len, 0u);
    s->hdr.state = (uint8_t)AEAD_STATE_READY;
    s->tag_len = (uint8_t)tag_len;
    s->dir_phase = AEAD_DP_MAKE(decrypt ? AEAD_DECRYPT : AEAD_ENCRYPT,
                                AEAD_PHASE_READY);

    st = eax_ref(s, &ref);
    if (st != AEAD_OK) {
        aead_secure_zero(s, sizeof(*s));
        return st;
    }
    eax_omac(&ref, 0u, nonce, nonce_len, nonce_mac);
    memcpy(s->nonce_mac, nonce_mac, 16u);
    memcpy(s->ctr, nonce_mac, 16u);      /* CTR IV is N */
    aead_secure_zero(nonce_mac, sizeof(nonce_mac));

    /* The header MAC starts as a running CMAC over OMAC^1's prefix. */
    {
        uint8_t prefix[16];

        eax_omac_prefix(prefix, 1u);
        aead_cmac_chain_init(s->hdr_chain, s->hdr_buf, &s->hdr_buflen);
        aead_cmac_chain_update(&ref, s->hdr_chain, s->hdr_buf, &s->hdr_buflen,
                               prefix, 16u);
        aead_secure_zero(prefix, sizeof(prefix));
    }
    return AEAD_OK;
}

static aead_status eax_aad(void *vst, const uint8_t *aad, size_t len)
{
    aead_eax_state *s = eax_of(vst);
    aead_cipher_ref ref;
    aead_status st;

    if (s == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_EAX_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (AEAD_DP_PHASE(s->dir_phase) >= AEAD_PHASE_DATA) {
        return AEAD_ERR_STATE;
    }
    if (aad == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    if (s->aad_len > (uint64_t)AEAD_CCM_MAX_BYTES
        || AEAD_LEN_EXCEEDS(s->aad_len + (uint64_t)len, AEAD_CCM_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    st = eax_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    s->dir_phase = AEAD_DP_MAKE(AEAD_DP_DIR(s->dir_phase), AEAD_PHASE_AAD);
    aead_cmac_chain_update(&ref, s->hdr_chain, s->hdr_buf, &s->hdr_buflen, aad, len);
    s->aad_len += (uint64_t)len;
    return AEAD_OK;
}

/* Close the AAD chain and latch the header MAC. */
static void eax_close_aad(const aead_cipher_ref *ref, aead_eax_state *s)
{
    aead_cmac_chain_final(ref, s->hdr_chain, s->hdr_buf, s->hdr_buflen,
                          s->hdr_mac);

    /* Start the message chain over OMAC^2's prefix in its own carry buffer. */
    {
        uint8_t prefix[16];

        eax_omac_prefix(prefix, 2u);
        aead_cmac_chain_init(s->msg_chain, s->msg_buf, &s->msg_buflen);
        aead_cmac_chain_update(ref, s->msg_chain, s->msg_buf, &s->msg_buflen,
                               prefix, 16u);
        aead_secure_zero(prefix, sizeof(prefix));
    }
    s->dir_phase = AEAD_DP_MAKE(AEAD_DP_DIR(s->dir_phase), AEAD_PHASE_DATA);
}

static aead_status eax_update(void *vst, const uint8_t *in, size_t len,
                              uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_eax_state *s = eax_of(vst);
    aead_cipher_ref ref;
    aead_status st;
    size_t off = 0u;
    int decrypt;

    if (s == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_EAX_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (AEAD_DP_PHASE(s->dir_phase) == AEAD_PHASE_FINAL) {
        return AEAD_ERR_STATE;
    }
    st = aead_stream_update_validate(in, len, out, out_cap, out_len);
    if (st != AEAD_OK) {
        return st;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    if (s->msg_len > (uint64_t)AEAD_CCM_MAX_BYTES
        || AEAD_LEN_EXCEEDS(s->msg_len + (uint64_t)len, AEAD_CCM_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    st = eax_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    if (AEAD_DP_PHASE(s->dir_phase) != AEAD_PHASE_DATA) {
        eax_close_aad(&ref, s);
    }
    decrypt = (AEAD_DP_DIR(s->dir_phase) == AEAD_DECRYPT);

    /*
     * The CTR keystream is generated block by block with its own carry in
     * `ks`/msg_len % 16, while the message CMAC absorbs whole fragments at a
     * time through its own carry buffer.  Keeping the two carries separate is
     * what makes any fragmentation produce identical output.
     */
    while (off < len) {
        size_t poff = (size_t)(s->msg_len % 16u);
        size_t n = 16u - poff;
        size_t j;
        uint8_t ksb[16];
        uint8_t cbuf[16];

        if (n > len - off) {
            n = len - off;
        }
        if (poff == 0u) {
            aead_cipher_encrypt_block(&ref, s->ks, s->ctr);
            eax_ctr_inc(s->ctr);
        }
        memcpy(ksb, s->ks, 16u);
        for (j = 0u; j < n; j++) {
            uint8_t cb = in[off + j];
            uint8_t pb = (uint8_t)(cb ^ ksb[poff + j]);

            out[off + j] = pb;
            /* Keep the ciphertext side in a local buffer so the MAC is fed
             * before `out` can overwrite `in` (in == out is supported). */
            cbuf[j] = decrypt ? cb : pb;
        }
        /*
         * EAX authenticates the CIPHERTEXT: tag = N xor H xor OMAC^2(C).
         * The Bellare-Rogaway-Wagner vectors only match this convention.
         */
        aead_cmac_chain_update(&ref, s->msg_chain, s->msg_buf, &s->msg_buflen,
                               cbuf, n);
        s->msg_len += (uint64_t)n;
        off += n;
        aead_secure_zero(ksb, sizeof(ksb));
        aead_secure_zero(cbuf, sizeof(cbuf));
    }
    *out_len = len;
    return AEAD_OK;
}

static aead_status eax_finish(aead_eax_state *s, uint8_t tag[16])
{
    aead_cipher_ref ref;
    aead_status st;

    st = eax_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    if (AEAD_DP_PHASE(s->dir_phase) != AEAD_PHASE_DATA) {
        eax_close_aad(&ref, s);
    }
    aead_cmac_chain_final(&ref, s->msg_chain, s->msg_buf, s->msg_buflen,
                          s->msg_mac);

    memcpy(tag, s->nonce_mac, 16u);
    aead_xor16(tag, s->hdr_mac);
    aead_xor16(tag, s->msg_mac);
    return AEAD_OK;
}

static aead_status eax_final_encrypt(void *vst, uint8_t *out, size_t out_cap,
                                     size_t *out_len, uint8_t *tag,
                                     size_t tag_len)
{
    aead_eax_state *s = eax_of(vst);
    uint8_t full[16];

    if (s == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_EAX_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (AEAD_DP_PHASE(s->dir_phase) == AEAD_PHASE_FINAL) {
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
    if (eax_finish(s, full) != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }
    memcpy(tag, full, tag_len);
    aead_secure_zero(full, sizeof(full));
    s->dir_phase = AEAD_DP_MAKE(AEAD_DP_DIR(s->dir_phase), AEAD_PHASE_FINAL);
    return AEAD_OK;
}

static aead_status eax_final_decrypt(void *vst, uint8_t *out, size_t out_cap,
                                     size_t *out_len, const uint8_t *tag,
                                     size_t tag_len)
{
    aead_eax_state *s = eax_of(vst);
    uint8_t full[16];
    int bad;

    if (s == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_EAX_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (AEAD_DP_PHASE(s->dir_phase) == AEAD_PHASE_FINAL) {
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
    if (eax_finish(s, full) != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }
    bad = aead_tag_equal(full, tag, tag_len);
    aead_secure_zero(full, sizeof(full));
    s->dir_phase = AEAD_DP_MAKE(AEAD_DP_DIR(s->dir_phase), AEAD_PHASE_FINAL);
    return bad != 0 ? AEAD_ERR_AUTH_FAILED : AEAD_OK;
}

static void eax_clear(void *vst)
{
    if (vst != NULL) {
        aead_secure_zero(vst, AEAD_EAX_STREAM_BYTES);
    }
}

/* ------------------------------------------------------------------ */
/* One-shot                                                            */
/* ------------------------------------------------------------------ */

aead_status aead_eax_seal(const aead_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          uint8_t *tag, size_t tag_len)
{
    aead_eax_state s;
    aead_status st;
    size_t written = 0u;
    size_t fin = 0u;

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 0);
    if (st != AEAD_OK) {
        return st;
    }
    st = eax_init(&s, key, nonce, nonce_len, aad_len, 1, in_len, 1, tag_len, 0);
    if (st != AEAD_OK) {
        return st;
    }
    if (aad_len != 0u) {
        st = eax_aad(&s, aad, aad_len);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    if (in_len != 0u) {
        st = eax_update(&s, in, in_len, out, out_cap, &written);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    st = eax_final_encrypt(&s, out, out_cap, &fin, tag, tag_len);
    aead_secure_zero(&s, sizeof(s));
    return st;
}

aead_status aead_eax_open(const aead_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          const uint8_t *tag, size_t tag_len)
{
    aead_eax_state s;
    aead_status st;
    size_t written = 0u;
    size_t fin = 0u;
    int verify_only = (out == NULL);

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 1);
    if (st != AEAD_OK) {
        return st;
    }
    st = eax_init(&s, key, nonce, nonce_len, aad_len, 1, in_len, 1, tag_len, 1);
    if (st != AEAD_OK) {
        return st;
    }
    if (aad_len != 0u) {
        st = eax_aad(&s, aad, aad_len);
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
                st = eax_update(&s, in + off, n, scratch, sizeof(scratch),
                                &written);
                aead_secure_zero(scratch, sizeof(scratch));
                if (st != AEAD_OK) {
                    aead_secure_zero(&s, sizeof(s));
                    return st;
                }
                off += n;
            }
        } else {
            st = eax_update(&s, in, in_len, out, out_cap, &written);
            if (st != AEAD_OK) {
                aead_secure_zero(&s, sizeof(s));
                return st;
            }
        }
    }
    st = eax_final_decrypt(&s, out, out_cap, &fin, tag, tag_len);
    aead_secure_zero(&s, sizeof(s));
    if (st == AEAD_ERR_AUTH_FAILED) {
        if (!verify_only) {
            aead_secure_zero(out, out_cap);
        }
        return st;
    }
    return st;
}

aead_status aead_eax_stream_init(aead_eax_stream *st, const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len)
{
    return eax_init(eax_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, 0);
}

aead_status aead_eax_stream_init_decrypt(aead_eax_stream *st,
                                         const aead_key *key,
                                         const uint8_t *nonce, size_t nonce_len,
                                         size_t aad_len, int aad_len_known,
                                         size_t msg_len, int msg_len_known,
                                         size_t tag_len)
{
    return eax_init(eax_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, 1);
}

aead_status aead_eax_stream_aad(aead_eax_stream *st, const uint8_t *aad,
                                size_t len)
{
    return eax_aad(st, aad, len);
}

aead_status aead_eax_stream_update(aead_eax_stream *st, const uint8_t *in,
                                   size_t len, uint8_t *out, size_t out_cap,
                                   size_t *out_len)
{
    return eax_update(st, in, len, out, out_cap, out_len);
}

aead_status aead_eax_stream_final_encrypt(aead_eax_stream *st, uint8_t *out,
                                          size_t out_cap, size_t *out_len,
                                          uint8_t *tag, size_t tag_len)
{
    return eax_final_encrypt(st, out, out_cap, out_len, tag, tag_len);
}

aead_status aead_eax_stream_final_decrypt(aead_eax_stream *st, uint8_t *out,
                                          size_t out_cap, size_t *out_len,
                                          const uint8_t *tag, size_t tag_len)
{
    return eax_final_decrypt(st, out, out_cap, out_len, tag, tag_len);
}

void aead_eax_stream_clear(aead_eax_stream *st)
{
    eax_clear(st);
}

/* ------------------------------------------------------------------ */
/* aead_any_stream hooks                                               */
/* ------------------------------------------------------------------ */

aead_status aead_eax_any_init(void *st, const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              size_t aad_len, int aad_len_known, size_t msg_len,
                              int msg_len_known, size_t tag_len, int decrypt)
{
    return eax_init(eax_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, decrypt);
}

aead_status aead_eax_any_aad(void *st, const uint8_t *aad, size_t len)
{
    return eax_aad(st, aad, len);
}

aead_status aead_eax_any_update(void *st, const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len)
{
    return eax_update(st, in, len, out, out_cap, out_len);
}

aead_status aead_eax_any_final_encrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, uint8_t *tag,
                                       size_t tag_len)
{
    return eax_final_encrypt(st, out, out_cap, out_len, tag, tag_len);
}

aead_status aead_eax_any_final_decrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, const uint8_t *tag,
                                       size_t tag_len)
{
    return eax_final_decrypt(st, out, out_cap, out_len, tag, tag_len);
}

void aead_eax_any_clear(void *st)
{
    eax_clear(st);
}
