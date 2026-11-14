/*
 * aead_siv.c -- AES-SIV (RFC 5297).
 *
 * S2V (RFC 5297 section 2.4) over components S_1 .. S_n, with the PLAINTEXT
 * always last:
 *
 *   D = CMAC(K1, <zero>)
 *   for i in 1 .. n-1:  D = dbl(D) xor CMAC(K1, S_i)
 *   if len(S_n) >= 128:  T = S_n xorend D
 *   else:                T = dbl(D) xor pad(S_n)
 *   V = CMAC(K1, T)
 *
 * "xorend" means xor D onto the LAST 16 bytes of S_n, which is why the final
 * component cannot be CMACed naively: the block that receives the xor is the
 * last one.  aead_siv_s2v_tail below therefore streams the final component
 * while holding back the last 32 bytes, so arbitrary message sizes work
 * without buffering the whole plaintext.
 *
 * The nonce, when present, is the LAST AD component and the plaintext is still
 * the last S2V component (RFC 5297 section 2.6, example A.2).  Treating the
 * nonce as the final component instead would produce a valid-looking tag that
 * matches no vector.
 *
 * CTR (section 2.5) uses K2, starts at V, and clears the 31st and 63rd bits
 * (1-based) before incrementing.  This implementation increments the full
 * 128-bit counter, which is indistinguishable from the 32/64-bit forms as long
 * as no carry reaches the cleared bits; the published 2^36 - 16 byte message
 * limit guarantees that.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_modes_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* CTR with K2                                                         */
/* ------------------------------------------------------------------ */

static void siv_ctr_inc(uint8_t ctr[16])
{
    int i;

    for (i = 15; i >= 0; i--) {
        ctr[i] = (uint8_t)(ctr[i] + 1u);
        if (ctr[i] != 0u) {
            break;
        }
    }
}

/*
 * Initialise the CTR counter from the SIV tag.  RFC 5297 section 2.6 clears
 * bit 63 and bit 31 so that the 32-bit and 64-bit counter interpretations
 * cannot overflow into the tag-derived prefix.
 */
static void siv_ctr_init(const uint8_t v[16], uint8_t ctr[16])
{
    memcpy(ctr, v, 16u);
    ctr[8] = (uint8_t)(ctr[8] & 0x7fu);      /* clear bit 63 (1-based) */
    ctr[12] = (uint8_t)(ctr[12] & 0x7fu);    /* clear bit 31 (1-based) */
}

/*
 * Encrypt `len` bytes, continuing from `ctr` and leaving it advanced.  Callers
 * that process a message in several pieces MUST use this form and keep one
 * counter across the pieces: restarting from the tag on every piece would
 * reuse keystream block 0 and corrupt every piece after the first.  That is
 * exactly the defect that made aead_siv_open() reject every message longer
 * than 256 bytes (see the chunked decrypt loop below).
 */
static void siv_ctr_stream(const uint8_t *rk2, unsigned rounds, uint8_t ctr[16],
                           const uint8_t *in, size_t len, uint8_t *out)
{
    uint8_t ks[16];
    size_t off = 0u;

    while (off < len) {
        size_t n = len - off;
        size_t j;

        if (n > 16u) {
            n = 16u;
        }
        aead_aes_encrypt_block_soft(ks, ctr, rk2, rounds);
        for (j = 0u; j < n; j++) {
            uint8_t b = in[off + j];

            out[off + j] = (uint8_t)(b ^ ks[j]);
        }
        siv_ctr_inc(ctr);
        off += n;
    }
    aead_secure_zero(ks, sizeof(ks));
}

/* One-shot CTR over a whole message. */
static void siv_ctr(const uint8_t *rk2, unsigned rounds, const uint8_t v[16],
                    const uint8_t *in, size_t len, uint8_t *out)
{
    uint8_t ctr[16];

    siv_ctr_init(v, ctr);
    siv_ctr_stream(rk2, rounds, ctr, in, len, out);
    aead_secure_zero(ctr, sizeof(ctr));
}

/* ------------------------------------------------------------------ */
/* S2V                                                                 */
/* ------------------------------------------------------------------ */

/* CMAC K1/K2 come from E(K1, 0), which the aead_siv_key does not store, so
 * derive them once per operation. */
static void siv_subkeys(const uint8_t *rk1, unsigned rounds, uint8_t k1[16],
                        uint8_t k2[16])
{
    aead_cmac_subkeys(k1, k2, rk1, rounds);
}

static void siv_cbc_block(const uint8_t *rk, unsigned rounds, uint8_t chain[16],
                          const uint8_t block[16])
{
    uint8_t x[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        x[i] = (uint8_t)(chain[i] ^ block[i]);
    }
    aead_aes_encrypt_block_soft(chain, x, rk, rounds);
    aead_secure_zero(x, sizeof(x));
}

/* CMAC last-block step over a held 16-byte block (buflen == 16 -> K1,
 * otherwise K2 xor 0x80 padding). */
static void siv_cmac_last(const uint8_t *rk, unsigned rounds, uint8_t chain[16],
                          const uint8_t buf[16], size_t buflen,
                          const uint8_t k1[16], const uint8_t k2[16])
{
    uint8_t last[16];
    unsigned i;

    if (buflen == 16u) {
        for (i = 0u; i < 16u; i++) {
            last[i] = (uint8_t)(buf[i] ^ k1[i]);
        }
    } else {
        memset(last, 0, 16u);
        memcpy(last, buf, buflen);
        last[buflen] = 0x80u;
        for (i = 0u; i < 16u; i++) {
            last[i] = (uint8_t)(last[i] ^ k2[i]);
        }
    }
    siv_cbc_block(rk, rounds, chain, last);
    aead_secure_zero(last, sizeof(last));
}

/* One full CMAC over a buffer. */
static void siv_cmac(const uint8_t *rk, unsigned rounds, const uint8_t k1[16],
                     const uint8_t k2[16], const uint8_t *msg, size_t len,
                     uint8_t out[16])
{
    uint8_t chain[16];
    uint8_t buf[16];
    size_t complete;
    size_t off = 0u;

    memset(chain, 0, 16u);
    complete = len / 16u;
    if (len != 0u && len % 16u == 0u) {
        complete--;
    }
    while (off < complete * 16u) {
        siv_cbc_block(rk, rounds, chain, msg + off);
        off += 16u;
    }
    if (len != 0u && len % 16u == 0u) {
        memcpy(buf, msg + off, 16u);
        siv_cmac_last(rk, rounds, chain, buf, 16u, k1, k2);
    } else {
        memset(buf, 0, 16u);
        memcpy(buf, msg + off, len - off);
        siv_cmac_last(rk, rounds, chain, buf, len - off, k1, k2);
    }
    memcpy(out, chain, 16u);
    aead_secure_zero(chain, sizeof(chain));
    aead_secure_zero(buf, sizeof(buf));
}

/* pad(X) = X || 1 || 0* out to 16 bytes. */
static void siv_pad(uint8_t out[16], const uint8_t *x, size_t len)
{
    memset(out, 0, 16u);
    if (len != 0u) {
        memcpy(out, x, len);
    }
    out[len] = 0x80u;
}

/* D = CMAC(<zero>) then dbl/xor for each non-final component. */
static void siv_chain_components(const uint8_t *rk1, unsigned rounds,
                                 const uint8_t k1[16], const uint8_t k2[16],
                                 const aead_buf *ad, size_t ad_count,
                                 const uint8_t *nonce, size_t nonce_len,
                                 uint8_t d[16])
{
    uint8_t zero[16];
    uint8_t tmp[16];
    size_t i;

    memset(zero, 0, 16u);
    siv_cmac(rk1, rounds, k1, k2, zero, 16u, d);
    for (i = 0u; i < ad_count; i++) {
        siv_cmac(rk1, rounds, k1, k2, ad[i].ptr, ad[i].len, tmp);
        aead_dbl_128(d, d);
        aead_xor16(d, tmp);
    }
    if (nonce_len != 0u) {
        siv_cmac(rk1, rounds, k1, k2, nonce, nonce_len, tmp);
        aead_dbl_128(d, d);
        aead_xor16(d, tmp);
    }
    aead_secure_zero(zero, sizeof(zero));
    aead_secure_zero(tmp, sizeof(tmp));
}

/*
 * Streaming final component.  Holds at most 32 trailing bytes and keeps the
 * invariant that `buflen - (total % 16)` is a multiple of 16, which is what
 * makes the "hash every complete block, then treat the last 16 bytes (or the
 * trailing partial block) specially" rule work for any fragmentation.
 */
typedef struct siv_tail {
    uint8_t chain[16];
    uint8_t buf[32];
    size_t  buflen;
    size_t  total;
} siv_tail;

static void siv_tail_init(siv_tail *t)
{
    memset(t->chain, 0, 16u);
    memset(t->buf, 0, 32u);
    t->buflen = 0u;
    t->total = 0u;
}

static void siv_tail_update(const uint8_t *rk, unsigned rounds, siv_tail *t,
                            const uint8_t *data, size_t len)
{
    t->total += len;
    while (len != 0u) {
        size_t room = 32u - t->buflen;
        size_t take = (len < room) ? len : room;

        memcpy(t->buf + t->buflen, data, take);
        t->buflen += take;
        data += take;
        len -= take;

        /*
         * Keep buflen <= 31 so there is always room for the last partial
         * block plus the preceding complete block.  Hashing the OLDEST 16
         * bytes is safe: those are complete blocks that no final step can
         * need again.
         */
        while (t->buflen > 31u) {
            siv_cbc_block(rk, rounds, t->chain, t->buf);
            memmove(t->buf, t->buf + 16u, t->buflen - 16u);
            t->buflen -= 16u;
        }
    }
}

/*
 * Finish: V = CMAC(T).
 *
 *   len(S_n) >= 16:  T = S_n xorend D, i.e. xor D onto the LAST 16 BYTES of
 *                    S_n.  That range is NOT block-aligned in general (a
 *                    47-byte component has its last 16 bytes starting at
 *                    offset 31), so the xor has to be applied to the byte
 *                    string before it is blocked, not to a block.
 *   len(S_n) <  16:  T = dbl(D) xor pad(S_n).
 *
 * The held window is at most 32 bytes, which always covers the last 16 bytes
 * plus at most one preceding partial block, so nothing needed here was ever
 * hashed away.
 */
static void siv_tail_final(const uint8_t *rk, unsigned rounds, siv_tail *t,
                           const uint8_t k1[16], const uint8_t k2[16],
                           const uint8_t d_in[16], uint8_t v[16])
{
    uint8_t d[16];
    uint8_t tail[32];
    size_t n = t->buflen;
    size_t i;

    memcpy(d, d_in, 16u);

    if (t->total >= 16u) {
        memcpy(tail, t->buf, n);
        /* xorend: xor D onto the last 16 bytes of the component. */
        for (i = 0u; i < 16u; i++) {
            tail[n - 16u + i] = (uint8_t)(tail[n - 16u + i] ^ d[i]);
        }
        /* Hash every complete block except the last one, then the CMAC last
         * block. */
        {
            size_t off = 0u;
            size_t complete = n / 16u;

            if (n % 16u == 0u && complete != 0u) {
                complete--;
            }
            while (off < complete * 16u) {
                siv_cbc_block(rk, rounds, t->chain, tail + off);
                off += 16u;
            }
            {
                uint8_t last[16];

                if (n % 16u == 0u) {
                    memcpy(last, tail + off, 16u);
                    siv_cmac_last(rk, rounds, t->chain, last, 16u, k1, k2);
                } else {
                    size_t rem = n - off;

                    memset(last, 0, 16u);
                    memcpy(last, tail + off, rem);
                    siv_cmac_last(rk, rounds, t->chain, last, rem, k1, k2);
                }
                aead_secure_zero(last, sizeof(last));
            }
        }
        aead_secure_zero(tail, sizeof(tail));
    } else {
        uint8_t padded[16];

        siv_pad(padded, t->buf, t->total);
        aead_dbl_128(d, d);
        aead_xor16(d, padded);
        siv_cmac_last(rk, rounds, t->chain, d, 16u, k1, k2);
        aead_secure_zero(padded, sizeof(padded));
    }
    memcpy(v, t->chain, 16u);
    aead_secure_zero(d, sizeof(d));
    aead_secure_zero(t->chain, sizeof(t->chain));
    aead_secure_zero(t->buf, sizeof(t->buf));
}

/* ------------------------------------------------------------------ */
/* Key access                                                          */
/* ------------------------------------------------------------------ */

static void siv_schedules(const aead_siv_key *key, const uint8_t **rk1,
                          const uint8_t **rk2, unsigned *rounds)
{
    const uint8_t *p = key->opaque;

    *rk1 = p + AEAD_SIV_OFF_SCHED1 + AEAD_KEY_OFF_RK;
    *rk2 = p + AEAD_SIV_OFF_SCHED2 + AEAD_KEY_OFF_RK;
    *rounds = (unsigned)((const aead_hdr *)(const void *)p)->rounds;
}

/* ------------------------------------------------------------------ */
/* Shared argument validation                                          */
/* ------------------------------------------------------------------ */

static aead_status siv_check(const aead_siv_key *key, const aead_buf *ad,
                             size_t ad_count, const uint8_t *nonce,
                             size_t nonce_len, const uint8_t *in, size_t in_len,
                             size_t tag_len)
{
    size_t i;

    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    {
        /* Propagate the specific reason (CTX_CORRUPT vs NOT_SUPPORTED for an
         * SM4 key, which has no standardised SIV). */
        aead_status kst = aead_siv_key_check(key, NULL, NULL, NULL);

        if (kst != AEAD_OK) {
            return kst;
        }
    }
    if (nonce == NULL && nonce_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (in == NULL && in_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    if (tag_len != 16u) {
        return AEAD_ERR_TAG_LEN;
    }
    if (ad_count > AEAD_SIV_MAX_AD) {
        return AEAD_ERR_AD_COUNT;
    }
    if (ad == NULL && ad_count != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    for (i = 0u; i < ad_count; i++) {
        if (ad[i].ptr == NULL && ad[i].len != 0u) {
            return AEAD_ERR_NULL_PTR;
        }
    }
    if (AEAD_LEN_EXCEEDS(in_len, AEAD_SIV_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Seal                                                                */
/* ------------------------------------------------------------------ */

static aead_status siv_seal_impl(const aead_siv_key *key, const aead_buf *ad,
                                 size_t ad_count, const uint8_t *nonce,
                                 size_t nonce_len, const uint8_t *in,
                                 size_t in_len, uint8_t *out, size_t out_cap,
                                 uint8_t *tag, size_t tag_len)
{
    const uint8_t *rk1;
    const uint8_t *rk2;
    unsigned rounds;
    uint8_t k1[16];
    uint8_t k2[16];
    uint8_t d[16];
    uint8_t v[16];
    siv_tail t;
    aead_status st;

    st = siv_check(key, ad, ad_count, nonce, nonce_len, in, in_len, tag_len);
    if (st != AEAD_OK) {
        return st;
    }
    if (tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out_cap < in_len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (aead_partial_overlap(out, in_len, in, in_len)) {
        return AEAD_ERR_OVERLAP;
    }
    if (aead_ranges_overlap(out, in_len, tag, tag_len)) {
        return AEAD_ERR_OVERLAP;
    }

    siv_schedules(key, &rk1, &rk2, &rounds);
    siv_subkeys(rk1, rounds, k1, k2);
    siv_chain_components(rk1, rounds, k1, k2, ad, ad_count, nonce, nonce_len, d);

    siv_tail_init(&t);
    siv_tail_update(rk1, rounds, &t, in, in_len);
    siv_tail_final(rk1, rounds, &t, k1, k2, d, v);

    siv_ctr(rk2, rounds, v, in, in_len, out);
    memcpy(tag, v, 16u);

    aead_secure_zero(k1, sizeof(k1));
    aead_secure_zero(k2, sizeof(k2));
    aead_secure_zero(d, sizeof(d));
    aead_secure_zero(v, sizeof(v));
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Open                                                                */
/* ------------------------------------------------------------------ */

static aead_status siv_open_impl(const aead_siv_key *key, const aead_buf *ad,
                                 size_t ad_count, const uint8_t *nonce,
                                 size_t nonce_len, const uint8_t *in,
                                 size_t in_len, uint8_t *out, size_t out_cap,
                                 const uint8_t *tag, size_t tag_len)
{
    const uint8_t *rk1;
    const uint8_t *rk2;
    unsigned rounds;
    uint8_t k1[16];
    uint8_t k2[16];
    uint8_t d[16];
    uint8_t v[16];
    uint8_t want[16];
    uint8_t ctr[16];
    uint8_t chunk[256];
    siv_tail t;
    aead_status st;
    int bad = 0;
    size_t off = 0u;

    st = siv_check(key, ad, ad_count, nonce, nonce_len, in, in_len, tag_len);
    if (st != AEAD_OK) {
        return st;
    }
    if (tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out != NULL) {
        if (out_cap < in_len) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        if (aead_partial_overlap(out, in_len, in, in_len)) {
            return AEAD_ERR_OVERLAP;
        }
        if (aead_ranges_overlap(out, in_len, tag, tag_len)) {
            return AEAD_ERR_OVERLAP;
        }
    }

    siv_schedules(key, &rk1, &rk2, &rounds);
    siv_subkeys(rk1, rounds, k1, k2);
    siv_chain_components(rk1, rounds, k1, k2, ad, ad_count, nonce, nonce_len, d);

    /*
     * SIV authenticates the PLAINTEXT, so the plaintext must be recovered
     * before the tag can be checked.  Decrypt in chunks while streaming the
     * plaintext into S2V, so no message-sized buffer is needed even for
     * AEAD_FLAG_VERIFY_ONLY.
     */
    memcpy(v, tag, 16u);
    siv_ctr_init(v, ctr);
    siv_tail_init(&t);
    while (off < in_len) {
        size_t n = in_len - off;

        if (n > sizeof(chunk)) {
            n = sizeof(chunk);
        }
        siv_ctr_stream(rk2, rounds, ctr, in + off, n, chunk);
        if (out != NULL) {
            memcpy(out + off, chunk, n);
        }
        siv_tail_update(rk1, rounds, &t, chunk, n);
        off += n;
    }
    aead_secure_zero(chunk, sizeof(chunk));

    siv_tail_final(rk1, rounds, &t, k1, k2, d, want);
    bad = aead_tag_equal(want, tag, 16u);

    aead_secure_zero(k1, sizeof(k1));
    aead_secure_zero(k2, sizeof(k2));
    aead_secure_zero(d, sizeof(d));
    aead_secure_zero(v, sizeof(v));
    aead_secure_zero(ctr, sizeof(ctr));
    aead_secure_zero(want, sizeof(want));

    if (bad != 0) {
        if (out != NULL) {
            aead_secure_zero(out, out_cap);
        }
        return AEAD_ERR_AUTH_FAILED;
    }
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Public entry points                                                 */
/* ------------------------------------------------------------------ */

aead_status aead_siv_seal_ad(const aead_siv_key *key, const aead_buf *ad,
                             size_t ad_count, const uint8_t *in, size_t in_len,
                             uint8_t *out, size_t out_cap, uint8_t *tag,
                             size_t tag_len)
{
    return siv_seal_impl(key, ad, ad_count, NULL, 0u, in, in_len, out, out_cap,
                         tag, tag_len);
}

aead_status aead_siv_open_ad(const aead_siv_key *key, const aead_buf *ad,
                             size_t ad_count, const uint8_t *in, size_t in_len,
                             uint8_t *out, size_t out_cap, const uint8_t *tag,
                             size_t tag_len)
{
    return siv_open_impl(key, ad, ad_count, NULL, 0u, in, in_len, out, out_cap,
                         tag, tag_len);
}

/*
 * The 11-argument form carries one contiguous `aad` plus a nonce.  RFC 5297
 * treats the nonce as an additional AD component placed after the caller's
 * AD and before the plaintext, so it is passed as `nonce`/`nonce_len` and the
 * plaintext remains the last S2V component.
 */
aead_status aead_siv_seal(const aead_siv_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          uint8_t *tag, size_t tag_len)
{
    aead_buf comps[1];

    if (aad == NULL && aad_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    comps[0].ptr = aad;
    comps[0].len = aad_len;
    return siv_seal_impl(key, comps, aad_len != 0u ? 1u : 0u, nonce, nonce_len,
                         in, in_len, out, out_cap, tag, tag_len);
}

aead_status aead_siv_open(const aead_siv_key *key,
                          const uint8_t *nonce, size_t nonce_len,
                          const uint8_t *aad, size_t aad_len,
                          const uint8_t *in, size_t in_len,
                          uint8_t *out, size_t out_cap,
                          const uint8_t *tag, size_t tag_len)
{
    aead_buf comps[1];

    if (aad == NULL && aad_len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    comps[0].ptr = aad;
    comps[0].len = aad_len;
    return siv_open_impl(key, comps, aad_len != 0u ? 1u : 0u, nonce, nonce_len,
                         in, in_len, out, out_cap, tag, tag_len);
}

/* Internal entry points used by aead_seal()/aead_open(). */
aead_status aead_siv_seal_extra(const aead_siv_key *key, const aead_buf *ad,
                                size_t ad_count, const uint8_t *nonce,
                                size_t nonce_len, const uint8_t *in,
                                size_t in_len, uint8_t *out, size_t out_cap,
                                uint8_t *tag, size_t tag_len)
{
    return siv_seal_impl(key, ad, ad_count, nonce, nonce_len, in, in_len, out,
                         out_cap, tag, tag_len);
}

aead_status aead_siv_open_extra(const aead_siv_key *key, const aead_buf *ad,
                                size_t ad_count, const uint8_t *nonce,
                                size_t nonce_len, const uint8_t *in,
                                size_t in_len, uint8_t *out, size_t out_cap,
                                const uint8_t *tag, size_t tag_len)
{
    return siv_open_impl(key, ad, ad_count, nonce, nonce_len, in, in_len, out,
                         out_cap, tag, tag_len);
}

/* ------------------------------------------------------------------ */
/* SIV key context (public API, aead_aead.h)                           */
/* ------------------------------------------------------------------ */

/*
 * 832-byte two-key context:
 *   header 16 | schedule 1 (MAC / S2V key) 384 | schedule 2 (CTR key) 384 |
 *   pad 48
 *
 * The caller passes ONE buffer of 2 * key_size bytes: key[0..n) becomes the
 * MAC/S2V key and key[n..2n) the CTR key (RFC 5297 section 2.4).  Both halves
 * are expanded eagerly so aead_siv_key is immutable and shareable across
 * threads, exactly like aead_key.
 *
 * SM4 is rejected with AEAD_ERR_NOT_SUPPORTED: there is no standardised
 * SM4-SIV, and aead_siv_key_check() already answers the same way for an SM4
 * context, so accepting one here would only move the failure later.
 */
static aead_status siv_key_init_common(aead_siv_key *key_ctx,
                                       aead_cipher cipher,
                                       const uint8_t *key, size_t key_len,
                                       aead_backend backend)
{
    uint8_t *s1;
    uint8_t *s2;
    size_t half;
    unsigned rounds1 = 0u;
    unsigned rounds2 = 0u;
    aead_backend chosen = AEAD_BACKEND_AUTO;
    aead_status st;
    uint8_t zero[16];
    uint8_t h[16];
    uint8_t l1[16];
    uint8_t l2[16];

    if (key_ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    aead_secure_zero(key_ctx, sizeof(*key_ctx));
    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    switch (cipher) {
    case AEAD_CIPHER_AES_128: half = 16u; break;
    case AEAD_CIPHER_AES_192: half = 24u; break;
    case AEAD_CIPHER_AES_256: half = 32u; break;
    case AEAD_CIPHER_SM4:
        return AEAD_ERR_NOT_SUPPORTED;
    default:
        return AEAD_ERR_INVALID_ARG;
    }
    if (key_len != 2u * half) {
        return AEAD_ERR_KEY_LEN;
    }
    st = aead_backend_resolve(backend, &chosen);
    if (st != AEAD_OK) {
        return st;
    }

    s1 = key_ctx->opaque + AEAD_SIV_OFF_SCHED1;
    s2 = key_ctx->opaque + AEAD_SIV_OFF_SCHED2;
    aead_aes_expand_key(s1 + AEAD_KEY_OFF_RK, key, half, &rounds1);
    aead_aes_expand_key(s2 + AEAD_KEY_OFF_RK, key + half, half, &rounds2);

    /* H = E(K, 0) for each half; SIV itself does not read these slots, but
     * filling them keeps the two schedules indistinguishable from aead_key
     * contexts for any future consumer. */
    memset(zero, 0, sizeof(zero));
    aead_aes_encrypt_block_soft(h, zero, s1 + AEAD_KEY_OFF_RK, rounds1);
    memcpy(s1 + AEAD_KEY_OFF_H, h, 16u);
    aead_aes_encrypt_block_soft(h, zero, s2 + AEAD_KEY_OFF_RK, rounds2);
    memcpy(s2 + AEAD_KEY_OFF_H, h, 16u);

    /* CMAC K1/K2 = dbl(H), dbl(dbl(H)), same doubling as aead_key_init. */
    {
        uint32_t msb;
        uint32_t mask;
        unsigned i;

        memcpy(l1, s1 + AEAD_KEY_OFF_H, 16u);
        msb = (uint32_t)(l1[0] >> 7);
        mask = 0u - msb;
        for (i = 0u; i + 1u < 16u; i++) {
            l1[i] = (uint8_t)((l1[i] << 1) | (uint8_t)(l1[i + 1u] >> 7));
        }
        l1[15] = (uint8_t)(l1[15] << 1);
        l1[15] = (uint8_t)(l1[15] ^ (uint8_t)(0x87u & mask));
        memcpy(l2, l1, 16u);
        msb = (uint32_t)(l2[0] >> 7);
        mask = 0u - msb;
        for (i = 0u; i + 1u < 16u; i++) {
            l2[i] = (uint8_t)((l2[i] << 1) | (uint8_t)(l2[i + 1u] >> 7));
        }
        l2[15] = (uint8_t)(l2[15] << 1);
        l2[15] = (uint8_t)(l2[15] ^ (uint8_t)(0x87u & mask));
        memcpy(s1 + AEAD_KEY_OFF_CMAC_K1, l1, 16u);
        memcpy(s1 + AEAD_KEY_OFF_CMAC_K2, l2, 16u);
    }

    aead_hdr_init(key_ctx, AEAD_CTX_KIND_SIV_KEY, cipher, chosen,
                  (uint8_t)rounds1, (uint8_t)half, 0u);
    aead_secure_zero(h, sizeof(h));
    aead_secure_zero(l1, sizeof(l1));
    aead_secure_zero(l2, sizeof(l2));
    aead_secure_zero(zero, sizeof(zero));
    return AEAD_OK;
}

aead_status aead_siv_key_init(aead_siv_key *key_ctx, aead_cipher cipher,
                              const uint8_t *key, size_t key_len)
{
    return siv_key_init_common(key_ctx, cipher, key, key_len,
                               AEAD_BACKEND_AUTO);
}

aead_status aead_siv_key_init_ex(aead_siv_key *key_ctx, aead_cipher cipher,
                                 const uint8_t *key, size_t key_len,
                                 aead_backend backend)
{
    return siv_key_init_common(key_ctx, cipher, key, key_len, backend);
}

void aead_siv_key_clear(aead_siv_key *key_ctx)
{
    if (key_ctx == NULL) {
        return;
    }
    aead_secure_zero(key_ctx, sizeof(*key_ctx));
}
