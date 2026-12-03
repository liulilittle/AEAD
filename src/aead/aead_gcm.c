/*
 * aead_gcm.c -- AES-GCM and SM4-GCM (NIST SP 800-38D).
 *
 * Structure:
 *   - One engine, parameterised by an aead_cipher_ref, so AES and SM4 share
 *     every line of mode logic and cannot drift apart.
 *   - The one-shot functions are thin wrappers over the streaming ones, so a
 *     one-shot result and any fragmentation of the same message through
 *     update() are byte-identical by construction rather than by agreement
 *     between two implementations.
 *
 * Points that are easy to get wrong, and where they are handled:
 *   - J0 for a 96-bit nonce is nonce || 0^31 || 1; otherwise
 *     GHASH_H(IV || 0^s || [len(IV)]_64)   (SP 800-38D 6.2.1)  -> gcm_j0()
 *   - GCTR starts at inc32(J0), never at J0                        -> gcm_ctr_block()
 *   - only the low 32 bits of the counter advance                  -> gcm_ctr_block()
 *   - the tag covers AAD || pad || C || pad || lengths             -> gcm_finish()
 *   - open() must not leave plaintext observable on failure        -> gcm_open()
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_any_internal.h"
#include "aead_modes_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Tag / nonce policy                                                  */
/* ------------------------------------------------------------------ */

static int gcm_tag_ok(size_t tag_len)
{
    /* Exactly SP 800-38D 5.2.1.2.  5, 6, 7, 9, 10 and 11 are NOT admitted:
     * no conforming peer accepts them. */
    return tag_len == 4u || tag_len == 8u || tag_len == 12u || tag_len == 13u
        || tag_len == 14u || tag_len == 15u || tag_len == 16u;
}

/* ------------------------------------------------------------------ */
/* Primitives                                                          */
/* ------------------------------------------------------------------ */

static void gcm_ghash_block(const aead_cipher_ref *ref, uint8_t y[16],
                            const uint8_t block[16])
{
    /*
     * Route through the latched backend.  Calling aead_ghash_soft() directly
     * here pinned GCM to the portable bitwise multiply on every CPU: the
     * table's GHASH entry (PCLMUL/VPCLMUL, ~0.24 cpb) was populated but
     * unreachable, so GCM measured ~330 cpb instead of ~0.5 cpb.  `ref->ops`
     * is never NULL; a backend without a GHASH kernel leaves the slot NULL,
     * in which case the portable kernel is the correct fallback.
     */
    if (ref->ops->ghash != NULL) {
        ref->ops->ghash(y, ref->h, block, 16u);
    } else {
        aead_ghash_soft(y, ref->h, block, 16u);
    }
}

/*
 * Counter block for message block `blk` (0-based).  GCTR starts at
 * inc32(J0), so blk 0 uses J0 + 1; only the low 32 bits change and the first
 * twelve bytes of J0 (the nonce material) are never touched.
 */
static void gcm_ctr_block(const uint8_t j0[16], uint64_t blk, uint8_t ctr[16])
{
    uint32_t n = aead_load_be32(j0 + 12);

    memcpy(ctr, j0, 12u);
    aead_store_be32(ctr + 12, (uint32_t)(n + 1u + (uint32_t)blk));
}

static void gcm_keystream(const aead_cipher_ref *ref, const uint8_t j0[16],
                          uint64_t blk, uint8_t ks[16])
{
    uint8_t ctr[16];

    gcm_ctr_block(j0, blk, ctr);
    aead_cipher_encrypt_block(ref, ks, ctr);
    aead_secure_zero(ctr, sizeof(ctr));
}

/*
 * J0 per SP 800-38D 6.2.1.
 *   96-bit nonce:  nonce || 0^31 || 1
 *   otherwise:     GHASH_H(IV || 0^s || [len(IV)]_64)
 * The 64-bit length field is a bit count, big-endian, in the second half of a
 * block whose first half is zero.
 */
static aead_status gcm_j0(const aead_cipher_ref *ref, const uint8_t *nonce,
                          size_t nonce_len, uint8_t j0[16])
{
    if (nonce_len == 12u) {
        memcpy(j0, nonce, 12u);
        j0[12] = 0u;
        j0[13] = 0u;
        j0[14] = 0u;
        j0[15] = 1u;
        return AEAD_OK;
    }

    /* len(IV) must fit the 64-bit bit-length field. */
    if (nonce_len > (SIZE_MAX / 8u)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    memset(j0, 0, 16u);
    if (ref->ops->ghash != NULL) {
        ref->ops->ghash(j0, ref->h, nonce, nonce_len);
    } else {
        aead_ghash_soft(j0, ref->h, nonce, nonce_len);
    }
    {
        uint8_t lb[16];

        memset(lb, 0, 8u);
        aead_store_be64(lb + 8, (uint64_t)nonce_len * 8u);
        gcm_ghash_block(ref, j0, lb);
        aead_secure_zero(lb, sizeof(lb));
    }
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Stream plumbing                                                     */
/* ------------------------------------------------------------------ */

static aead_gcm_state *gcm_of(void *st)
{
    return (aead_gcm_state *)st;
}

static aead_status gcm_ref(const aead_gcm_state *s, aead_cipher_ref *ref)
{
    aead_status st;

    st = aead_cipher_ref_init_raw(ref, s->key + AEAD_KEY_OFF_RK,
                                  (unsigned)s->hdr.rounds,
                                  (aead_cipher)s->hdr.cipher,
                                  (aead_backend)s->hdr.backend);
    if (st == AEAD_OK) {
        /* The stream context keeps its own copy of H, so GHASH works even
         * after the caller wipes the source key. */
        ref->h = s->H;
    }
    return st;
}

/* Flush the partial AAD block, zero-padded, then leave the AAD phase. */
static void gcm_flush_aad(const aead_cipher_ref *ref, aead_gcm_state *s)
{
    if (s->hdr.state == (uint8_t)AEAD_STATE_AAD && s->aad_len % 16u != 0u) {
        uint8_t blk[16];

        memset(blk, 0, 16u);
        memcpy(blk, s->buf, (size_t)(s->aad_len % 16u));
        gcm_ghash_block(ref, s->Y, blk);
        aead_secure_zero(blk, sizeof(blk));
    }
    s->hdr.state = (uint8_t)AEAD_STATE_DATA;
}

static aead_status gcm_init(aead_gcm_state *s, const aead_key *key,
                            const uint8_t *nonce, size_t nonce_len,
                            size_t aad_len, int aad_len_known, size_t msg_len,
                            int msg_len_known, size_t tag_len, int decrypt)
{
    aead_cipher_ref ref;
    aead_cipher cipher;
    aead_status st;
    size_t copy_len;

    if (s == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(s, 0, sizeof(*s));

    st = aead_cipher_ref_init(&ref, key, 1, 1);
    if (st != AEAD_OK) {
        return st;
    }
    cipher = ref.cipher;

    if (nonce == NULL && nonce_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nonce_len == 0u || nonce_len > 0xffffffffu) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (!gcm_tag_ok(tag_len)) {
        return AEAD_ERR_TAG_LEN;
    }
    if (aad_len_known && aad_len > (size_t)AEAD_GCM_MAX_BYTES) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (msg_len_known && msg_len > (size_t)AEAD_GCM_MAX_BYTES) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    /* Copy the schedule so the caller may wipe the key immediately. */
    copy_len = sizeof(s->key);
    memcpy(s->key, key->opaque, copy_len);
    memcpy(s->H, AEAD_KEY_H(key), 16u);

    aead_hdr_init(s, AEAD_CTX_KIND_GCM_STREAM, cipher,
                  (aead_backend)AEAD_KEY_HDR(key)->backend,
                  AEAD_KEY_HDR(key)->rounds, AEAD_KEY_HDR(key)->key_len, 0u);
    s->hdr.state = (uint8_t)AEAD_STATE_READY;
    s->tag_len = (uint8_t)tag_len;
    s->dir = (uint8_t)(decrypt ? 1 : 0);

    /* The ref now points at the copied schedule. */
    st = gcm_ref(s, &ref);
    if (st != AEAD_OK) {
        aead_secure_zero(s, sizeof(*s));
        return st;
    }
    st = gcm_j0(&ref, nonce, nonce_len, s->J0);
    if (st != AEAD_OK) {
        aead_secure_zero(s, sizeof(*s));
        return st;
    }
    return AEAD_OK;
}

static aead_status gcm_aad(void *vst, const uint8_t *aad, size_t len)
{
    aead_gcm_state *s = gcm_of(vst);
    aead_cipher_ref ref;
    aead_status st;

    if (s == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_GCM_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (s->hdr.state == (uint8_t)AEAD_STATE_DATA
        || s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    if (aad == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len == 0u) {
        return AEAD_OK;                 /* I7: no phase change */
    }
    if (s->aad_len > AEAD_GCM_MAX_BYTES || len > AEAD_GCM_MAX_BYTES - s->aad_len) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    st = gcm_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    s->hdr.state = (uint8_t)AEAD_STATE_AAD;

    /* Continue the buffered partial block, then hash whole blocks. */
    {
        size_t off = (size_t)(s->aad_len % 16u);
        size_t i = 0u;

        if (off != 0u) {
            size_t take = 16u - off;

            if (take > len) {
                take = len;
            }
            memcpy(s->buf + off, aad, take);
            s->aad_len += take;
            i = take;
            if (s->aad_len % 16u == 0u) {
                gcm_ghash_block(&ref, s->Y, s->buf);
            }
        }
        while (i + 16u <= len) {
            gcm_ghash_block(&ref, s->Y, aad + i);
            i += 16u;
            s->aad_len += 16u;
        }
        if (i < len) {
            size_t n = len - i;

            memcpy(s->buf, aad + i, n);
            s->aad_len += n;
        }
    }
    return AEAD_OK;
}

static aead_status gcm_update(void *vst, const uint8_t *in, size_t len,
                              uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_gcm_state *s = gcm_of(vst);
    aead_cipher_ref ref;
    aead_status st;
    size_t i = 0u;
    int decrypt;

    if (s == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_GCM_STREAM)) {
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
    if (s->msg_len > AEAD_GCM_MAX_BYTES
        || len > AEAD_GCM_MAX_BYTES - s->msg_len) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    st = gcm_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    decrypt = s->dir != 0u;
    gcm_flush_aad(&ref, s);

    /*
     * Bulk path.  The scalar loop below costs a function-pointer call plus a
     * 16-byte XOR per block, which dominates once GHASH is accelerated: it
     * measured ~139 cycles/block even with the PCLMUL GHASH kernel.  When the
     * message position is block-aligned we can hand whole blocks to the
     * backend's bulk CTR and GHASH kernels instead.
     *
     * Correctness constraints, all checked before entering:
     *   - GCM increments only the low 32 bits of the counter (inc32), while
     *     the bulk CTR kernel increments the full 128 bits.  The two agree
     *     exactly as long as the low-32 value does not wrap inside the batch,
     *     so a batch that would cross 2^32 is left to the scalar loop.
     *   - GHASH authenticates the CIPHERTEXT, so on decrypt the GHASH call
     *     must precede the write (in == out is legal).
     */
    if (s->msg_len % 16u == 0u && len >= 16u) {
        size_t blocks = len / 16u;
        uint32_t low32 = aead_load_be32(s->J0 + 12);
        uint32_t start = (uint32_t)(low32 + 1u + (uint32_t)(s->msg_len / 16u));
        int is_sm4 = (ref.cipher == AEAD_CIPHER_SM4);

        if ((uint64_t)start + (uint64_t)blocks <= 0x100000000ull
            && ref.ops->ghash != NULL
            && (is_sm4 ? (ref.ops->sm4_ctr != NULL)
                       : (ref.ops->aes_ctr != NULL))) {
            uint8_t ctr[16];
            size_t nbytes = blocks * 16u;

            gcm_ctr_block(s->J0, s->msg_len / 16u, ctr);
            /*
             * Prefer the backend's fused kernel when it has one.  The fused
             * kernel consumes whole 512-byte groups and leaves the remainder
             * to the separate CTR/GHASH calls below, so the ordering contract
             * (GHASH over ciphertext, before the overwrite on decrypt) is
             * preserved by the same reasoning as the two-pass path.
             */
            {
                size_t fused_len = 0u;
                /* Granularity every backend fused kernel consumes per
                 * invocation: 512 bytes = 32 blocks.  The groupings differ
                 * (NEON: 4 sub-groups x 8 blocks, GCM_CE_GROUP in gcm_ce.c;
                 * VAES-512: 8 registers x 4 lanes, AEAD_GCM512_BYTES in
                 * gcm_vaes512.c) but both contract a multiple of 512.
                 * Pinned here so the mask below cannot drift from it. */
                const size_t fused_group = 512u;

                /*
                 * The fused kernel consumes one 512-byte group per iteration
                 * (32 blocks; both GCM_CE_GROUP and AEAD_GCM512_BYTES are
                 * 512, and the aead_gcm_fused_fn contract requires a multiple
                 * of 512), so align the length down to a multiple of 512 and
                 * leave the remainder to the separate kernels below.
                 */
                if (!is_sm4 && ref.ops->gcm_fused != NULL) {
                    fused_len = nbytes & ~(fused_group - 1u);
                    if (fused_len != 0u) {
                        ref.ops->gcm_fused(out, in, fused_len, ctr, ref.rk,
                                           ref.rounds, decrypt, s->Y, ref.h);
                    }
                }
                if (fused_len < nbytes) {
                    const uint8_t *fin = in + fused_len;
                    uint8_t *fout = out + fused_len;
                    size_t rest = nbytes - fused_len;

                    if (decrypt) {
                        ref.ops->ghash(s->Y, ref.h, fin, rest);
                        if (is_sm4) {
                            ref.ops->sm4_ctr(fout, fin, rest, ctr, ref.rk);
                        } else {
                            ref.ops->aes_ctr(fout, fin, rest, ctr, ref.rk,
                                             ref.rounds);
                        }
                    } else {
                        if (is_sm4) {
                            ref.ops->sm4_ctr(fout, fin, rest, ctr, ref.rk);
                        } else {
                            ref.ops->aes_ctr(fout, fin, rest, ctr, ref.rk,
                                             ref.rounds);
                        }
                        ref.ops->ghash(s->Y, ref.h, fout, rest);
                    }
                }
            }
            aead_secure_zero(ctr, sizeof(ctr));
            s->msg_len += nbytes;
            i += nbytes;
        }
    }

    while (i < len) {
        uint64_t blk = s->msg_len / 16u;
        size_t off = (size_t)(s->msg_len % 16u);
        size_t n = 16u - off;
        size_t j;

        if (n > len - i) {
            n = len - i;
        }
        if (off == 0u) {
            gcm_keystream(&ref, s->J0, blk, s->ks);
        }
        for (j = 0u; j < n; j++) {
            /* Read the input byte before writing, so out == in is safe. */
            uint8_t cb = in[i + j];
            uint8_t pb = (uint8_t)(cb ^ s->ks[off + j]);

            out[i + j] = pb;
            s->buf[off + j] = decrypt ? cb : pb;
        }
        s->msg_len += n;
        i += n;
        if (off + n == 16u) {
            gcm_ghash_block(&ref, s->Y, s->buf);
        }
    }
    *out_len = len;
    return AEAD_OK;
}

/*
 * Finish: flush a partial ciphertext block, absorb the length block, and
 * produce the raw tag.  Shared by encrypt and decrypt so the two can never
 * disagree about what is authenticated.
 */
static aead_status gcm_finish(aead_gcm_state *s, uint8_t tag[16])
{
    aead_cipher_ref ref;
    aead_status st;
    uint8_t blk[16];
    uint8_t mask[16];

    st = gcm_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    gcm_flush_aad(&ref, s);

    if (s->msg_len % 16u != 0u) {
        memset(blk, 0, 16u);
        memcpy(blk, s->buf, (size_t)(s->msg_len % 16u));
        gcm_ghash_block(&ref, s->Y, blk);
        aead_secure_zero(blk, sizeof(blk));
    }

    memset(blk, 0, 16u);
    aead_store_be64(blk, s->aad_len * 8u);
    aead_store_be64(blk + 8, s->msg_len * 8u);
    gcm_ghash_block(&ref, s->Y, blk);

    aead_cipher_encrypt_block(&ref, mask, s->J0);
    aead_xor16(s->Y, mask);
    memcpy(tag, s->Y, 16u);

    aead_secure_zero(blk, sizeof(blk));
    aead_secure_zero(mask, sizeof(mask));
    return AEAD_OK;
}

static aead_status gcm_final_encrypt(void *vst, uint8_t *out, size_t out_cap,
                                     size_t *out_len, uint8_t *tag,
                                     size_t tag_len)
{
    aead_gcm_state *s = gcm_of(vst);
    aead_status st;
    uint8_t full[16];

    if (s == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_GCM_STREAM)) {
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

    st = gcm_finish(s, full);
    if (st != AEAD_OK) {
        return st;
    }
    memcpy(tag, full, tag_len);
    aead_secure_zero(full, sizeof(full));
    s->hdr.state = (uint8_t)AEAD_STATE_FINAL;
    return AEAD_OK;
}

static aead_status gcm_final_decrypt(void *vst, uint8_t *out, size_t out_cap,
                                     size_t *out_len, const uint8_t *tag,
                                     size_t tag_len)
{
    aead_gcm_state *s = gcm_of(vst);
    aead_status st;
    uint8_t full[16];
    int diff;

    if (s == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_GCM_STREAM)) {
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

    st = gcm_finish(s, full);
    if (st != AEAD_OK) {
        return st;
    }
    diff = aead_tag_equal(full, tag, tag_len);
    aead_secure_zero(full, sizeof(full));
    if (diff != 0) {
        /* This call emitted nothing, so there is no trailing plaintext to
         * wipe here; the caller owns the earlier tentative output. */
        aead_wipe_if(out, 0u);
        s->hdr.state = (uint8_t)AEAD_STATE_FINAL;
        return AEAD_ERR_AUTH_FAILED;
    }
    s->hdr.state = (uint8_t)AEAD_STATE_FINAL;
    return AEAD_OK;
}

static void gcm_clear(void *vst)
{
    if (vst != NULL) {
        aead_secure_zero(vst, AEAD_GCM_STREAM_BYTES);
    }
}

/* ------------------------------------------------------------------ */
/* One-shot                                                            */
/* ------------------------------------------------------------------ */

static aead_status gcm_seal_impl(const aead_key *key, int allow_sm4,
                                 const uint8_t *nonce, size_t nonce_len,
                                 const uint8_t *aad, size_t aad_len,
                                 const uint8_t *in, size_t in_len,
                                 uint8_t *out, size_t out_cap, uint8_t *tag,
                                 size_t tag_len)
{
    aead_gcm_state s;
    aead_status st;
    size_t written = 0u;
    size_t fin = 0u;

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 0);
    if (st != AEAD_OK) {
        return st;
    }
    {
        aead_cipher_ref ref;

        st = aead_cipher_ref_init(&ref, key, allow_sm4, !allow_sm4);
        if (st != AEAD_OK) {
            return st;
        }
    }
    st = gcm_init(&s, key, nonce, nonce_len, aad_len, 1, in_len, 1, tag_len, 0);
    if (st != AEAD_OK) {
        return st;
    }
    if (aad_len != 0u) {
        st = gcm_aad(&s, aad, aad_len);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    if (in_len != 0u) {
        st = gcm_update(&s, in, in_len, out, out_cap, &written);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    st = gcm_final_encrypt(&s, out, out_cap, &fin, tag, tag_len);
    aead_secure_zero(&s, sizeof(s));
    return st;
}

static aead_status gcm_open_impl(const aead_key *key, int allow_sm4,
                                 const uint8_t *nonce, size_t nonce_len,
                                 const uint8_t *aad, size_t aad_len,
                                 const uint8_t *in, size_t in_len,
                                 uint8_t *out, size_t out_cap,
                                 const uint8_t *tag, size_t tag_len)
{
    aead_gcm_state s;
    aead_status st;
    size_t written = 0u;
    size_t fin = 0u;
    int verify_only = (out == NULL);

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 1);
    if (st != AEAD_OK) {
        return st;
    }
    {
        aead_cipher_ref ref;

        st = aead_cipher_ref_init(&ref, key, allow_sm4, !allow_sm4);
        if (st != AEAD_OK) {
            return st;
        }
    }
    st = gcm_init(&s, key, nonce, nonce_len, aad_len, 1, in_len, 1, tag_len, 1);
    if (st != AEAD_OK) {
        return st;
    }
    if (aad_len != 0u) {
        st = gcm_aad(&s, aad, aad_len);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    if (in_len != 0u) {
        /* Decrypt into the caller's buffer.  On failure the whole range is
         * zeroised below, which is what makes the plaintext unobservable. */
        if (verify_only) {
            /* AEAD_FLAG_VERIFY_ONLY: no output buffer was supplied, so the
             * tentative plaintext is produced into a bounded scratch buffer
             * and discarded.  The tag covers the ciphertext, not the
             * plaintext, so this changes nothing about the result. */
            uint8_t scratch[256];
            size_t off = 0u;

            while (off < in_len) {
                size_t n = in_len - off;

                if (n > sizeof(scratch)) {
                    n = sizeof(scratch);
                }
                st = gcm_update(&s, in + off, n, scratch, sizeof(scratch),
                                &written);
                aead_secure_zero(scratch, sizeof(scratch));
                if (st != AEAD_OK) {
                    aead_secure_zero(&s, sizeof(s));
                    return st;
                }
                off += n;
            }
        } else {
            st = gcm_update(&s, in, in_len, out, out_cap, &written);
            if (st != AEAD_OK) {
                aead_secure_zero(&s, sizeof(s));
                return st;
            }
        }
    }
    st = gcm_final_decrypt(&s, out, out_cap, &fin, tag, tag_len);
    aead_secure_zero(&s, sizeof(s));
    if (st == AEAD_ERR_AUTH_FAILED) {
        if (!verify_only) {
            /* Contract: the ENTIRE out[0 .. out_cap) range is zeroised. */
            aead_secure_zero(out, out_cap);
        }
        return st;
    }
    return st;
}

/* ------------------------------------------------------------------ */
/* Public entry points                                                 */
/* ------------------------------------------------------------------ */

aead_status aead_gcm_seal(const aead_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          uint8_t *tag, size_t tag_len)
{
    return gcm_seal_impl(key, 0, nonce, nonce_len, aad, aad_len, in, in_len,
                         out, out_cap, tag, tag_len);
}

aead_status aead_gcm_open(const aead_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          const uint8_t *tag, size_t tag_len)
{
    return gcm_open_impl(key, 0, nonce, nonce_len, aad, aad_len, in, in_len,
                         out, out_cap, tag, tag_len);
}

aead_status aead_sm4_gcm_seal(const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              const uint8_t *aad, size_t aad_len,
                              const uint8_t *in, size_t in_len,
                              uint8_t *out, size_t out_cap,
                              uint8_t *tag, size_t tag_len)
{
    return gcm_seal_impl(key, 1, nonce, nonce_len, aad, aad_len, in, in_len,
                         out, out_cap, tag, tag_len);
}

aead_status aead_sm4_gcm_open(const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              const uint8_t *aad, size_t aad_len,
                              const uint8_t *in, size_t in_len,
                              uint8_t *out, size_t out_cap,
                              const uint8_t *tag, size_t tag_len)
{
    return gcm_open_impl(key, 1, nonce, nonce_len, aad, aad_len, in, in_len,
                         out, out_cap, tag, tag_len);
}

aead_status aead_gcm_stream_init(aead_gcm_stream *st, const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len)
{
    return gcm_init(gcm_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, 0);
}

aead_status aead_gcm_stream_init_decrypt(aead_gcm_stream *st,
                                         const aead_key *key,
                                         const uint8_t *nonce, size_t nonce_len,
                                         size_t aad_len, int aad_len_known,
                                         size_t msg_len, int msg_len_known,
                                         size_t tag_len)
{
    return gcm_init(gcm_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, 1);
}

aead_status aead_gcm_stream_aad(aead_gcm_stream *st, const uint8_t *aad,
                                size_t len)
{
    return gcm_aad(st, aad, len);
}

aead_status aead_gcm_stream_update(aead_gcm_stream *st, const uint8_t *in,
                                   size_t len, uint8_t *out, size_t out_cap,
                                   size_t *out_len)
{
    return gcm_update(st, in, len, out, out_cap, out_len);
}

aead_status aead_gcm_stream_final_encrypt(aead_gcm_stream *st, uint8_t *out,
                                          size_t out_cap, size_t *out_len,
                                          uint8_t *tag, size_t tag_len)
{
    return gcm_final_encrypt(st, out, out_cap, out_len, tag, tag_len);
}

aead_status aead_gcm_stream_final_decrypt(aead_gcm_stream *st, uint8_t *out,
                                          size_t out_cap, size_t *out_len,
                                          const uint8_t *tag, size_t tag_len)
{
    return gcm_final_decrypt(st, out, out_cap, out_len, tag, tag_len);
}

void aead_gcm_stream_clear(aead_gcm_stream *st)
{
    gcm_clear(st);
}

/* ------------------------------------------------------------------ */
/* Internal hooks used by aead_any_stream                              */
/* ------------------------------------------------------------------ */

aead_status aead_gcm_any_init(void *st, const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              size_t aad_len, int aad_len_known, size_t msg_len,
                              int msg_len_known, size_t tag_len, int decrypt)
{
    return gcm_init(gcm_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, decrypt);
}

aead_status aead_gcm_any_aad(void *st, const uint8_t *aad, size_t len)
{
    return gcm_aad(st, aad, len);
}

aead_status aead_gcm_any_update(void *st, const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len)
{
    return gcm_update(st, in, len, out, out_cap, out_len);
}

aead_status aead_gcm_any_final_encrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, uint8_t *tag,
                                       size_t tag_len)
{
    return gcm_final_encrypt(st, out, out_cap, out_len, tag, tag_len);
}

aead_status aead_gcm_any_final_decrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, const uint8_t *tag,
                                       size_t tag_len)
{
    return gcm_final_decrypt(st, out, out_cap, out_len, tag, tag_len);
}

void aead_gcm_any_clear(void *st)
{
    gcm_clear(st);
}
