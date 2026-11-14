/*
 * aead_ocb.c -- AES-OCB (RFC 7253).
 *
 * Key schedule used here, exactly as RFC 7253 section 4 defines it:
 *   L_* = ENCIPHER(K, 0^128)
 *   L_$ = double(L_*)
 *   L_0 = double(L_$)
 *   L_i = double(L_{i-1})
 *
 * NOTE ON THE PUBLIC KEY LAYOUT: include/aead/aead_common.h documents offset
 * 272 as "OCB L_* = dbl(E(K, 0^128))" and 288 as "L_$ = dbl(L_*)", i.e. both
 * slots are one doubling ahead of the RFC's names.  This file therefore
 * recomputes the three constants from H = E(K, 0) instead of reading those
 * slots, so the RFC's names mean what the RFC says.  Recorded in
 * src/aead/CONTRACT_NOTES.md.
 *
 * double() is the same field operation CMAC uses: shift left one bit and xor
 * 0x87 into the last byte when the bit shifted out was 1.
 *
 * Nonce encoding (RFC 7253 section 4.2):
 *   Nonce = num2str(TAGLEN mod 128, 7) || zeros(120 - bitlen(N)) || 1 || N
 *   bottom = last 6 bits
 *   Ktop   = ENCIPHER(K, Nonce[1..122] || 0^6)
 *   Stretch = Ktop || (Ktop[1..64] xor Ktop[9..72])       (24 bytes)
 *   Offset_0 = Stretch[1 + bottom .. 128 + bottom]
 *
 * Streaming: whole 16-byte blocks are processed eagerly, because a full block
 * is handled identically whether or not it turns out to be the last one.  Only
 * a trailing partial block is held back (at most 15 bytes), which is exactly
 * the "update may emit up to 15 fewer bytes" contract in aead_aead.h.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_any_internal.h"
#include "aead_modes_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* State flags. */
#define OCB_F_AAD_OPEN 0x01u
#define OCB_F_DATA     0x02u

static aead_ocb_state *ocb_of(void *st)
{
    return (aead_ocb_state *)st;
}

static aead_status ocb_ref(const aead_ocb_state *s, aead_cipher_ref *ref)
{
    return aead_cipher_ref_init_raw(ref, s->key + AEAD_KEY_OFF_RK,
                                    (unsigned)s->hdr.rounds,
                                    (aead_cipher)s->hdr.cipher,
                                    (aead_backend)s->hdr.backend);
}

/* Number of trailing zero bits of i (i >= 1). */
static unsigned ocb_ntz(uint64_t i)
{
    unsigned n = 0u;

    while ((i & 1u) == 0u) {
        i >>= 1;
        n++;
    }
    return n;
}

/* L_i = double^i(L_0).  ntz(i) stays below 64 for any reachable i. */
static void ocb_L(const aead_ocb_state *s, uint64_t i, uint8_t out[16])
{
    unsigned n = ocb_ntz(i);

    memcpy(out, s->L_zero, 16u);
    while (n-- != 0u) {
        uint8_t tmp[16];

        aead_dbl_128(tmp, out);
        memcpy(out, tmp, 16u);
    }
}

/* ------------------------------------------------------------------ */
/* Nonce -> Offset_0                                                   */
/* ------------------------------------------------------------------ */

static void ocb_offset0(const aead_cipher_ref *ref, const uint8_t *nonce,
                        size_t nonce_len, size_t tag_len, uint8_t offset[16])
{
    uint8_t nb[16];
    uint8_t ktop[16];
    uint8_t stretch[24];
    unsigned bottom;

    memset(nb, 0, 16u);
    /* 7-bit TAGLEN (in bits) modulo 128 occupies bits 0..6. */
    nb[0] = (uint8_t)(((tag_len * 8u) % 128u) << 1);
    /* The mandatory 1 bit sits at position 127 - 8*nonce_len, i.e. the LSB of
     * byte 15 - nonce_len. */
    nb[15u - nonce_len] |= 0x01u;
    memcpy(nb + 16u - nonce_len, nonce, nonce_len);

    bottom = (unsigned)(nb[15] & 0x3fu);

    /* Ktop = E(Nonce[1..122] || 0^6): clear the low six bits. */
    memcpy(ktop, nb, 16u);
    ktop[15] = (uint8_t)(ktop[15] & 0xc0u);
    aead_cipher_encrypt_block(ref, ktop, ktop);

    /*
     * Stretch = Ktop || (Ktop[1..64] xor Ktop[9..72]).
     * RFC bit indices start at 1, so Ktop[9..72] is Ktop shifted by EIGHT BITS,
     * i.e. one byte.  Using an eight-byte shift produces a plausible-looking
     * stream that matches no RFC vector.
     */
    memcpy(stretch, ktop, 16u);
    {
        unsigned i;

        for (i = 0u; i < 8u; i++) {
            stretch[16u + i] = (uint8_t)(ktop[i] ^ ktop[i + 1u]);
        }
    }
    /*
     * Offset_0 = Stretch[1 + bottom .. 128 + bottom].  That is a BIT slice of
     * the 192-bit string, not a byte slice: the start offset is `bottom` bits
     * into a big-endian bit string.  Reading whole bytes here works only when
     * bottom is a multiple of 8, which is why it must be shifted explicitly.
     */
    {
        unsigned bit = bottom & 7u;
        unsigned start = bottom >> 3;
        unsigned i;

        if (bit == 0u) {
            memcpy(offset, stretch + start, 16u);
        } else {
            for (i = 0u; i < 16u; i++) {
                offset[i] = (uint8_t)((stretch[start + i] << bit)
                                      | (stretch[start + i + 1u] >> (8u - bit)));
            }
        }
    }

    aead_secure_zero(nb, sizeof(nb));
    aead_secure_zero(ktop, sizeof(ktop));
    aead_secure_zero(stretch, sizeof(stretch));
}

/* ------------------------------------------------------------------ */
/* HASH(K, A) over the AAD, incremental                                */
/* ------------------------------------------------------------------ */

/* One whole AAD block at index i (1-based). */
static void ocb_aad_block(const aead_cipher_ref *ref, aead_ocb_state *s,
                          uint64_t i, const uint8_t block[16])
{
    uint8_t l[16];
    uint8_t x[16];

    ocb_L(s, i, l);
    aead_xor16(s->aad_offset, l);
    memcpy(x, block, 16u);
    aead_xor16(x, s->aad_offset);
    aead_cipher_encrypt_block(ref, x, x);
    aead_xor16(s->aad_sum, x);
    aead_secure_zero(l, sizeof(l));
    aead_secure_zero(x, sizeof(x));
}

/* Close the AAD: absorb the partial block (Offset_* = Offset_m xor L_*) and
 * leave aad_sum = HASH(K, A). */
static void ocb_close_aad(const aead_cipher_ref *ref, aead_ocb_state *s)
{
    if ((s->flags & OCB_F_AAD_OPEN) == 0u) {
        return;
    }
    if (s->buflen != 0u) {
        uint8_t l_star[16];
        uint8_t x[16];

        memcpy(l_star, s->L_star, 16u);
        aead_xor16(s->aad_offset, l_star);
        memset(x, 0, 16u);
        memcpy(x, s->buf, (size_t)s->buflen);
        x[s->buflen] = 0x80u;
        aead_xor16(x, s->aad_offset);
        aead_cipher_encrypt_block(ref, x, x);
        aead_xor16(s->aad_sum, x);
        aead_secure_zero(l_star, sizeof(l_star));
        aead_secure_zero(x, sizeof(x));
    }
    s->buflen = 0u;
    s->flags = (uint8_t)(s->flags & ~OCB_F_AAD_OPEN);
    s->flags |= OCB_F_DATA;
    s->blocks = 0u;              /* now counts MESSAGE blocks */
}

/* ------------------------------------------------------------------ */
/* Init                                                                */
/* ------------------------------------------------------------------ */

static aead_status ocb_init(aead_ocb_state *s, const aead_key *key,
                            const uint8_t *nonce, size_t nonce_len,
                            size_t aad_len, int aad_len_known, size_t msg_len,
                            int msg_len_known, size_t tag_len, int decrypt)
{
    aead_cipher_ref ref;
    aead_status st;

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
    if (nonce_len == 0u || nonce_len > AEAD_OCB_MAX_NONCE_BYTES) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (tag_len < 8u || tag_len > 16u) {
        return AEAD_ERR_TAG_LEN;
    }
    /*
     * AEAD_OCB_MAX_BLOCKS is a BLOCK count, and the original spelling was
     * `(len > MAX_BLOCKS) * 16`, whose truth value is `len > MAX_BLOCKS` --
     * the *16 multiplies the boolean, not the limit.  The limit check is
     * therefore against the block count; keep that semantics and let the
     * comparison itself be the condition.
     */
    if (aad_len_known && AEAD_LEN_EXCEEDS(aad_len, AEAD_OCB_MAX_BLOCKS)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (msg_len_known && AEAD_LEN_EXCEEDS(msg_len, AEAD_OCB_MAX_BLOCKS)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    memcpy(s->key, key->opaque, sizeof(s->key));
    aead_hdr_init(s, AEAD_CTX_KIND_OCB_STREAM, ref.cipher,
                  (aead_backend)AEAD_KEY_HDR(key)->backend,
                  AEAD_KEY_HDR(key)->rounds, AEAD_KEY_HDR(key)->key_len, 0u);
    s->hdr.state = (uint8_t)AEAD_STATE_READY;
    s->tag_len = (uint8_t)tag_len;
    s->dir_phase = AEAD_DP_MAKE(decrypt ? AEAD_DECRYPT : AEAD_ENCRYPT,
                                AEAD_PHASE_READY);
    s->flags = OCB_F_AAD_OPEN;

    st = ocb_ref(s, &ref);
    if (st != AEAD_OK) {
        aead_secure_zero(s, sizeof(*s));
        return st;
    }

    /* L_* = E(K, 0); L_$ = dbl(L_*); L_0 = dbl(L_$). */
    memset(s->L_star, 0, 16u);
    aead_cipher_encrypt_block(&ref, s->L_star, s->L_star);
    aead_dbl_128(s->L_dollar, s->L_star);
    aead_dbl_128(s->L_zero, s->L_dollar);

    memset(s->aad_offset, 0, 16u);
    memset(s->aad_sum, 0, 16u);
    memset(s->checksum, 0, 16u);
    ocb_offset0(&ref, nonce, nonce_len, tag_len, s->offset);
    return AEAD_OK;
}

static aead_status ocb_aad(void *vst, const uint8_t *aad, size_t len)
{
    aead_ocb_state *s = ocb_of(vst);
    aead_cipher_ref ref;
    aead_status st;
    size_t i = 0u;

    if (s == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_OCB_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if ((s->flags & OCB_F_AAD_OPEN) == 0u
        || s->hdr.state == (uint8_t)AEAD_STATE_DATA
        || s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    if (aad == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    st = ocb_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    s->hdr.state = (uint8_t)AEAD_STATE_AAD;

    while (i < len) {
        size_t need = 16u - (size_t)s->buflen;
        size_t n = (len - i < need) ? len - i : need;

        memcpy(s->buf + s->buflen, aad + i, n);
        s->buflen = (uint8_t)(s->buflen + (uint8_t)n);
        i += n;
        /*
         * HASH treats EVERY complete block as a whole block; only a trailing
         * partial block gets the L_* / 0x80 treatment.  So a complete block is
         * absorbed immediately even if it happens to be the last one, which is
         * what makes an AAD that is a multiple of 16 bytes correct.
         */
        if (s->buflen == 16u) {
            s->blocks++;
            ocb_aad_block(&ref, s, s->blocks, s->buf);
            s->buflen = 0u;
        }
    }
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Message                                                             */
/* ------------------------------------------------------------------ */

/* Process one complete message block: advance Offset, update Checksum, and
 * write the ciphertext (encrypt) or plaintext (decrypt) block to `out`. */
static aead_status ocb_msg_block(const aead_cipher_ref *ref, aead_ocb_state *s,
                                 const uint8_t block[16], uint8_t out[16],
                                 int decrypt)
{
    uint8_t l[16];
    uint8_t x[16];
    aead_status st = AEAD_OK;

    s->blocks++;
    ocb_L(s, s->blocks, l);
    aead_xor16(s->offset, l);
    memcpy(x, block, 16u);
    aead_xor16(x, s->offset);
    if (decrypt) {
        st = aead_cipher_decrypt_block(ref, x, x);
        if (st == AEAD_OK) {
            /* DECIPHER(C_i xor Offset_i) = P_i xor Offset_i. */
            aead_xor16(x, s->offset);
            memcpy(out, x, 16u);
            aead_xor16(s->checksum, x);
        }
    } else {
        aead_xor16(s->checksum, block);
        aead_cipher_encrypt_block(ref, x, x);
        aead_xor16(x, s->offset);
        memcpy(out, x, 16u);
    }
    aead_secure_zero(l, sizeof(l));
    aead_secure_zero(x, sizeof(x));
    return st;
}

static aead_status ocb_update(void *vst, const uint8_t *in, size_t len,
                              uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_ocb_state *s = ocb_of(vst);
    aead_cipher_ref ref;
    aead_status st;
    size_t i = 0u;
    size_t emitted = 0u;
    int decrypt;

    if (s == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_OCB_STREAM)) {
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
    if (s->blocks > AEAD_OCB_MAX_BLOCKS - 1u) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    st = ocb_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    if ((s->flags & OCB_F_DATA) == 0u) {
        ocb_close_aad(&ref, s);
    }
    s->hdr.state = (uint8_t)AEAD_STATE_DATA;
    decrypt = (AEAD_DP_DIR(s->dir_phase) == AEAD_DECRYPT);

    /*
     * Output discipline.  A complete block can be computed as soon as its
     * last input byte arrives, but the caller's buffer is only guaranteed to
     * hold `len` bytes and the contract caps *out_len at len.  So output is
     * queued in `pend` and drained as a byte stream, at most `len` bytes per
     * call.  Because at most 15 bytes are ever owed from a previous call,
     * pendlen after a call is at most 15 (and at most 31 mid-call), which is
     * why pend is 32 bytes.  final() drains whatever is left.
     */
#define OCB_DRAIN()                                                        \
    do {                                                                   \
        size_t room = len - emitted;                                       \
        size_t k = (s->pendlen < room) ? (size_t)s->pendlen : room;        \
        if (k != 0u) {                                                     \
            memcpy(out + emitted, s->pend, k);                             \
            memmove(s->pend, s->pend + k, (size_t)s->pendlen - k);         \
            s->pendlen = (uint8_t)(s->pendlen - (uint8_t)k);               \
            emitted += k;                                                  \
        }                                                                  \
    } while (0)

    OCB_DRAIN();

    while (i < len) {
        size_t need = 16u - (size_t)s->buflen;
        size_t n = (len - i < need) ? len - i : need;

        memcpy(s->buf + s->buflen, in + i, n);
        s->buflen = (uint8_t)(s->buflen + (uint8_t)n);
        i += n;

        if (s->buflen == 16u) {
            uint8_t blk[16];

            st = ocb_msg_block(&ref, s, s->buf, blk, decrypt);
            if (st != AEAD_OK) {
                return st;
            }
            memcpy(s->pend + s->pendlen, blk, 16u);
            s->pendlen = (uint8_t)(s->pendlen + 16u);
            s->buflen = 0u;
            aead_secure_zero(blk, sizeof(blk));
            OCB_DRAIN();
        }
    }
#undef OCB_DRAIN
    *out_len = emitted;
    return AEAD_OK;
}

/*
 * Final: emit the trailing partial block (if any) and produce/verify the tag.
 * `emitted_here` is the number of bytes written by THIS call, so a decrypt
 * failure can zeroise exactly those.
 */
static aead_status ocb_final(aead_ocb_state *s, uint8_t *out, size_t out_cap,
                             size_t *out_len, const uint8_t *tag_in,
                             uint8_t *tag_out, size_t tag_len, int decrypt)
{
    aead_cipher_ref ref;
    aead_status st;
    uint8_t tag[16];
    uint8_t x[16];
    size_t emitted = 0u;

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
    st = ocb_ref(s, &ref);
    if (st != AEAD_OK) {
        return st;
    }
    if ((s->flags & OCB_F_DATA) == 0u) {
        ocb_close_aad(&ref, s);
    }

    /*
     * Emit whatever update() still owes (at most 15 bytes) followed by the
     * trailing partial block.  buflen is always < 16 here because update()
     * processes a complete block the moment it becomes complete.
     */
    if (out != NULL) {
        size_t n = (size_t)s->buflen;
        size_t total = (size_t)s->pendlen + n;

        if (out_cap < total) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        if (s->pendlen != 0u) {
            memcpy(out, s->pend, (size_t)s->pendlen);
            emitted = (size_t)s->pendlen;
            s->pendlen = 0u;
        }
        if (n != 0u) {
            uint8_t pad[16];
            size_t j;

            aead_xor16(s->offset, s->L_star);
            aead_cipher_encrypt_block(&ref, pad, s->offset);
            memset(x, 0, 16u);
            for (j = 0u; j < n; j++) {
                uint8_t b = (uint8_t)(s->buf[j] ^ pad[j]);

                out[emitted + j] = b;
                x[j] = decrypt ? b : s->buf[j];
            }
            x[n] = 0x80u;
            aead_xor16(s->checksum, x);
            emitted += n;
            s->buflen = 0u;
            aead_secure_zero(pad, sizeof(pad));
        }
    } else if (s->pendlen != 0u || s->buflen != 0u) {
        /* Verify-only with pending output: still fold the partial block into
         * the checksum, discarding the bytes. */
        size_t n = (size_t)s->buflen;

        if (n != 0u) {
            uint8_t pad[16];
            size_t j;

            aead_xor16(s->offset, s->L_star);
            aead_cipher_encrypt_block(&ref, pad, s->offset);
            memset(x, 0, 16u);
            for (j = 0u; j < n; j++) {
                x[j] = decrypt ? (uint8_t)(s->buf[j] ^ pad[j]) : s->buf[j];
            }
            x[n] = 0x80u;
            aead_xor16(s->checksum, x);
            s->buflen = 0u;
            aead_secure_zero(pad, sizeof(pad));
        }
        s->pendlen = 0u;
    }

    /* tag = E(Checksum xor Offset xor L_$) xor HASH(K, A) */
    memcpy(x, s->checksum, 16u);
    aead_xor16(x, s->offset);
    aead_xor16(x, s->L_dollar);
    aead_cipher_encrypt_block(&ref, tag, x);
    aead_xor16(tag, s->aad_sum);

    aead_secure_zero(x, sizeof(x));
    if (decrypt) {
        int bad = aead_tag_equal(tag, tag_in, tag_len);

        aead_secure_zero(tag, sizeof(tag));
        if (bad != 0) {
            /* Zeroise exactly the trailing plaintext this call wrote. */
            if (out != NULL) {
                aead_secure_zero(out, emitted);
            }
            *out_len = 0u;
            s->hdr.state = (uint8_t)AEAD_STATE_FINAL;
            return AEAD_ERR_AUTH_FAILED;
        }
    } else {
        memcpy(tag_out, tag, tag_len);
        aead_secure_zero(tag, sizeof(tag));
    }
    *out_len = emitted;
    s->hdr.state = (uint8_t)AEAD_STATE_FINAL;
    return AEAD_OK;
}

static aead_status ocb_final_encrypt(void *vst, uint8_t *out, size_t out_cap,
                                     size_t *out_len, uint8_t *tag,
                                     size_t tag_len)
{
    aead_ocb_state *s = ocb_of(vst);

    if (s == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_OCB_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    return ocb_final(s, out, out_cap, out_len, NULL, tag, tag_len, 0);
}

static aead_status ocb_final_decrypt(void *vst, uint8_t *out, size_t out_cap,
                                     size_t *out_len, const uint8_t *tag,
                                     size_t tag_len)
{
    aead_ocb_state *s = ocb_of(vst);

    if (s == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(s, AEAD_CTX_KIND_OCB_STREAM)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (s->hdr.state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    return ocb_final(s, out, out_cap, out_len, tag, NULL, tag_len, 1);
}

static void ocb_clear(void *vst)
{
    if (vst != NULL) {
        aead_secure_zero(vst, AEAD_OCB_STREAM_BYTES);
    }
}

/* ------------------------------------------------------------------ */
/* One-shot                                                            */
/* ------------------------------------------------------------------ */

aead_status aead_ocb_seal(const aead_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          uint8_t *tag, size_t tag_len)
{
    aead_ocb_state s;
    aead_status st;
    size_t written = 0u;
    size_t fin = 0u;

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 0);
    if (st != AEAD_OK) {
        return st;
    }
    st = ocb_init(&s, key, nonce, nonce_len, aad_len, 1, in_len, 1, tag_len, 0);
    if (st != AEAD_OK) {
        return st;
    }
    if (aad_len != 0u) {
        st = ocb_aad(&s, aad, aad_len);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    if (in_len != 0u) {
        st = ocb_update(&s, in, in_len, out, out_cap, &written);
        if (st != AEAD_OK) {
            aead_secure_zero(&s, sizeof(s));
            return st;
        }
    }
    st = ocb_final(&s, out + written, out_cap - written, &fin, NULL, tag,
                   tag_len, 0);
    aead_secure_zero(&s, sizeof(s));
    return st;
}

aead_status aead_ocb_open(const aead_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          const uint8_t *tag, size_t tag_len)
{
    aead_ocb_state s;
    aead_status st;
    size_t written = 0u;
    size_t fin = 0u;
    int verify_only = (out == NULL);

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 1);
    if (st != AEAD_OK) {
        return st;
    }
    st = ocb_init(&s, key, nonce, nonce_len, aad_len, 1, in_len, 1, tag_len, 1);
    if (st != AEAD_OK) {
        return st;
    }
    if (aad_len != 0u) {
        st = ocb_aad(&s, aad, aad_len);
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
                st = ocb_update(&s, in + off, n, scratch, sizeof(scratch),
                                &written);
                aead_secure_zero(scratch, sizeof(scratch));
                if (st != AEAD_OK) {
                    aead_secure_zero(&s, sizeof(s));
                    return st;
                }
                off += n;
            }
        } else {
            st = ocb_update(&s, in, in_len, out, out_cap, &written);
            if (st != AEAD_OK) {
                aead_secure_zero(&s, sizeof(s));
                return st;
            }
        }
    }
    st = ocb_final(&s, verify_only ? NULL : out + written,
                   verify_only ? 0u : out_cap - written, &fin, tag, NULL,
                   tag_len, 1);
    aead_secure_zero(&s, sizeof(s));
    if (st == AEAD_ERR_AUTH_FAILED) {
        if (!verify_only) {
            aead_secure_zero(out, out_cap);
        }
        return st;
    }
    return st;
}

aead_status aead_ocb_stream_init(aead_ocb_stream *st, const aead_key *key,
                                 const uint8_t *nonce, size_t nonce_len,
                                 size_t aad_len, int aad_len_known,
                                 size_t msg_len, int msg_len_known,
                                 size_t tag_len)
{
    return ocb_init(ocb_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, 0);
}

aead_status aead_ocb_stream_init_decrypt(aead_ocb_stream *st,
                                         const aead_key *key,
                                         const uint8_t *nonce, size_t nonce_len,
                                         size_t aad_len, int aad_len_known,
                                         size_t msg_len, int msg_len_known,
                                         size_t tag_len)
{
    return ocb_init(ocb_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, 1);
}

aead_status aead_ocb_stream_aad(aead_ocb_stream *st, const uint8_t *aad,
                                size_t len)
{
    return ocb_aad(st, aad, len);
}

aead_status aead_ocb_stream_update(aead_ocb_stream *st, const uint8_t *in,
                                   size_t len, uint8_t *out, size_t out_cap,
                                   size_t *out_len)
{
    return ocb_update(st, in, len, out, out_cap, out_len);
}

aead_status aead_ocb_stream_final_encrypt(aead_ocb_stream *st, uint8_t *out,
                                          size_t out_cap, size_t *out_len,
                                          uint8_t *tag, size_t tag_len)
{
    return ocb_final_encrypt(st, out, out_cap, out_len, tag, tag_len);
}

aead_status aead_ocb_stream_final_decrypt(aead_ocb_stream *st, uint8_t *out,
                                          size_t out_cap, size_t *out_len,
                                          const uint8_t *tag, size_t tag_len)
{
    return ocb_final_decrypt(st, out, out_cap, out_len, tag, tag_len);
}

void aead_ocb_stream_clear(aead_ocb_stream *st)
{
    ocb_clear(st);
}

/* ------------------------------------------------------------------ */
/* aead_any_stream hooks                                               */
/* ------------------------------------------------------------------ */

aead_status aead_ocb_any_init(void *st, const aead_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              size_t aad_len, int aad_len_known, size_t msg_len,
                              int msg_len_known, size_t tag_len, int decrypt)
{
    return ocb_init(ocb_of(st), key, nonce, nonce_len, aad_len, aad_len_known,
                    msg_len, msg_len_known, tag_len, decrypt);
}

aead_status aead_ocb_any_aad(void *st, const uint8_t *aad, size_t len)
{
    return ocb_aad(st, aad, len);
}

aead_status aead_ocb_any_update(void *st, const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len)
{
    return ocb_update(st, in, len, out, out_cap, out_len);
}

aead_status aead_ocb_any_final_encrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, uint8_t *tag,
                                       size_t tag_len)
{
    return ocb_final_encrypt(st, out, out_cap, out_len, tag, tag_len);
}

aead_status aead_ocb_any_final_decrypt(void *st, uint8_t *out, size_t out_cap,
                                       size_t *out_len, const uint8_t *tag,
                                       size_t tag_len)
{
    return ocb_final_decrypt(st, out, out_cap, out_len, tag, tag_len);
}

void aead_ocb_any_clear(void *st)
{
    ocb_clear(st);
}
