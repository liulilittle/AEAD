/*
 * test_aead_ocb.c -- AES-OCB (RFC 7253) correctness.
 *
 * Coverage:
 *   - all 17 RFC 7253 Appendix A tuples (16 with a 128-bit tag, 1 with a
 *     96-bit tag),
 *   - tag lengths 8..16 (the RFC's tuples only cover 16 and 12, so 8..11 and
 *     13..15 are checked for round-trip consistency rather than against an
 *     external vector, and the 96-bit case pins the nonce encoding),
 *   - nonce lengths 1..15,
 *   - segmentation invariance, including the documented "update may emit up to
 *     15 fewer bytes" behaviour: the concatenation of every update() output
 *     plus final() must equal the one-shot ciphertext,
 *   - negative: tampered tag/AAD/ciphertext, nonce_len 0 and 16, tag_len 7 and
 *     17, out_cap, overlap, verify-only, and the final-call zeroisation rule.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_modes_internal.h"
#include "test_key_fixture.h"

#include "vectors/kat_ocb.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define MAXB 512u

static size_t dec(const char *hex, uint8_t *buf, size_t cap)
{
    size_t n = 0u;

    if (hex == NULL || hex[0] == '\0') {
        return 0u;
    }
    if (aead_hex_decode(hex, buf, cap, &n) != 0) {
        return (size_t)-1;
    }
    return n;
}

AEAD_TEST(aead_ocb_kat)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_OCB_COUNT; i++) {
        const kat_ocb_t *v = &kat_ocb[i];
        uint8_t key[32];
        uint8_t nonce[16];
        uint8_t aad[MAXB];
        uint8_t pt[MAXB];
        uint8_t want_ct[MAXB];
        uint8_t want_tag[16];
        uint8_t ct[MAXB];
        uint8_t tag[16];
        uint8_t back[MAXB];
        aead_key k;
        size_t klen;
        size_t nlen;
        size_t alen;
        size_t plen;
        size_t clen;
        size_t tlen;
        aead_cipher cipher;
        aead_status st;

        klen = dec(v->key, key, sizeof(key));
        nlen = dec(v->iv, nonce, sizeof(nonce));
        alen = dec(v->aad, aad, sizeof(aad));
        plen = dec(v->pt, pt, sizeof(pt));
        clen = dec(v->ct, want_ct, sizeof(want_ct));
        tlen = dec(v->tag, want_tag, sizeof(want_tag));
        AEAD_CHECK_EQ_U64(plen, clen);
        AEAD_CHECK(tlen == (size_t)v->taglen);
        cipher = klen == 16u ? AEAD_CIPHER_AES_128
               : klen == 24u ? AEAD_CIPHER_AES_192 : AEAD_CIPHER_AES_256;
        AEAD_CHECK(aead_test_key_set(&k, cipher, key, klen) == AEAD_OK);

        memset(ct, 0, sizeof(ct));
        st = aead_ocb_seal(&k, nonce, nlen, alen ? aad : NULL, alen,
                           plen ? pt : NULL, plen, ct, sizeof(ct), tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(ct, want_ct, plen);
        AEAD_CHECK_EQ_MEM(tag, want_tag, tlen);

        st = aead_ocb_open(&k, nonce, nlen, alen ? aad : NULL, alen,
                           clen ? ct : NULL, clen, back, sizeof(back),
                           want_tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(back, pt, plen);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, KAT_OCB_COUNT);
}

/*
 * Every tag length 8..16 must round-trip.  NOTE: unlike a simple MAC
 * truncation, OCB's ciphertext core AND tag both depend on TAGLEN, because
 * TAGLEN is encoded in the nonce-derived Offset_0 (RFC 7253 section 5: "the
 * ciphertext core and all of the bits of the tag do depend on the tag
 * length").  So the 8-byte case is NOT a prefix of the 16-byte case; only the
 * round-trip and the 96-bit KAT in kat_ocb.h can pin it.
 */
AEAD_TEST(aead_ocb_tag_lengths)
{
    uint8_t key[16];
    uint8_t nonce[15];
    uint8_t aad[20];
    uint8_t pt[40];
    uint8_t ct[40];
    uint8_t tag[16];
    uint8_t back[40];
    aead_key k;
    size_t tlen;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 3u + 1u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 5u + 0x40u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x70u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 7u + 0x90u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (tlen = 8u; tlen <= 16u; tlen++) {
        memset(ct, 0, sizeof(ct));
        memset(tag, 0, sizeof(tag));
        st = aead_ocb_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                           sizeof(pt), ct, sizeof(ct), tag, tlen);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_ocb_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                           sizeof(ct), back, sizeof(back), tag, tlen);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));

        /* A structurally invalid tag length is rejected before any work. */
        AEAD_CHECK_EQ_U64(aead_ocb_open(&k, nonce, sizeof(nonce), aad,
                                        sizeof(aad), ct, sizeof(ct), back,
                                        sizeof(back), tag, 7u),
                          AEAD_ERR_TAG_LEN);

        /* A tampered tag must fail. */
        {
            uint8_t bad[16];

            memcpy(bad, tag, 16u);
            bad[0] ^= 0x01u;
            st = aead_ocb_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                               sizeof(ct), back, sizeof(back), bad, tlen);
            AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
        }
    }
}

/* Nonce lengths 1..15 must all work; the tag-length-dependent nonce encoding
 * means a wrong encoding shows up as a KAT failure above, and here as a
 * round-trip failure for the short-nonce cases. */
AEAD_TEST(aead_ocb_nonce_lengths)
{
    uint8_t key[16];
    uint8_t nonce[16];
    uint8_t pt[32];
    uint8_t ct[32];
    uint8_t tag[16];
    uint8_t back[32];
    aead_key k;
    size_t nlen;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 0x21u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 11u + 0x33u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 13u + 0x55u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (nlen = 1u; nlen <= 15u; nlen++) {
        st = aead_ocb_seal(&k, nonce, nlen, NULL, 0u, pt, sizeof(pt), ct,
                           sizeof(ct), tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_ocb_open(&k, nonce, nlen, NULL, 0u, ct, sizeof(ct), back,
                           sizeof(back), tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
    }
}

/* ------------------------------------------------------------------ */
/* Segmentation (with the documented hold-back)                        */
/* ------------------------------------------------------------------ */

static const size_t frag_schedules[][16] = {
    { 1u, 0u },
    { 15u, 0u },
    { 16u, 0u },
    { 17u, 0u },
    { 1u, 2u, 3u, 5u, 7u, 11u, 13u, 0u },
    { 64u, 1u, 15u, 16u, 17u, 0u }
};
#define FRAG_COUNT ((int)(sizeof(frag_schedules) / sizeof(frag_schedules[0])))

AEAD_TEST(aead_ocb_segmentation_invariance)
{
    static const size_t lens[] = { 0u, 1u, 15u, 16u, 17u, 31u, 32u, 33u, 47u,
                                   64u, 65u, 100u, 128u, 129u, 255u };
    static const size_t aad_lens[] = { 0u, 1u, 15u, 16u, 17u, 32u, 33u };
    static const size_t tag_lens[] = { 16u, 12u, 8u };
    uint8_t key[16];
    uint8_t nonce[15];
    uint8_t aad[64];
    uint8_t pt[MAXB];
    uint8_t one_ct[MAXB];
    uint8_t one_tag[16];
    uint8_t frag_ct[MAXB];
    uint8_t frag_tag[16];
    aead_key k;
    size_t li;
    size_t ai;
    size_t ti;
    int fi;
    int cases = 0;

    for (li = 0u; li < sizeof(key); li++) {
        key[li] = (uint8_t)(li * 3u + 0x11u);
    }
    for (li = 0u; li < sizeof(nonce); li++) {
        nonce[li] = (uint8_t)(li * 7u + 0x22u);
    }
    for (li = 0u; li < sizeof(aad); li++) {
        aad[li] = (uint8_t)(li * 5u + 0x33u);
    }
    for (li = 0u; li < MAXB; li++) {
        pt[li] = (uint8_t)(li * 9u + 0x44u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
        for (ai = 0u; ai < sizeof(aad_lens) / sizeof(aad_lens[0]); ai++) {
            for (ti = 0u; ti < sizeof(tag_lens) / sizeof(tag_lens[0]); ti++) {
                size_t plen = lens[li];
                size_t alen = aad_lens[ai];
                size_t tlen = tag_lens[ti];
                aead_status st;

                st = aead_ocb_seal(&k, nonce, sizeof(nonce),
                                   alen ? aad : NULL, alen, plen ? pt : NULL,
                                   plen, one_ct, sizeof(one_ct), one_tag, tlen);
                AEAD_CHECK(st == AEAD_OK);
                if (st != AEAD_OK) {
                    continue;
                }
                for (fi = 0; fi < FRAG_COUNT; fi++) {
                    aead_ocb_stream s;
                    size_t off = 0u;
                    size_t si = 0u;
                    size_t written = 0u;
                    size_t out_len = 0u;
                    uint8_t back[MAXB];
                    size_t back_off = 0u;

                    memset(frag_ct, 0, sizeof(frag_ct));
                    memset(frag_tag, 0, sizeof(frag_tag));
                    st = aead_ocb_stream_init(&s, &k, nonce, sizeof(nonce),
                                              alen, 1, plen, 1, tlen);
                    AEAD_CHECK(st == AEAD_OK);
                    if (alen != 0u) {
                        st = aead_ocb_stream_aad(&s, aad, alen);
                        AEAD_CHECK(st == AEAD_OK);
                    }
                    while (off < plen) {
                        size_t n = frag_schedules[fi][si];

                        if (n == 0u) {
                            si = 0u;
                            n = frag_schedules[fi][si];
                        }
                        if (n > plen - off) {
                            n = plen - off;
                        }
                        st = aead_ocb_stream_update(&s, pt + off, n,
                                                    frag_ct + written,
                                                    MAXB - written, &out_len);
                        AEAD_CHECK(st == AEAD_OK);
                        /* The contract allows out_len <= n, never more. */
                        AEAD_CHECK(out_len <= n);
                        written += out_len;
                        off += n;
                        si++;
                    }
                    st = aead_ocb_stream_final_encrypt(&s, frag_ct + written,
                                                       MAXB - written,
                                                       &out_len, frag_tag,
                                                       tlen);
                    AEAD_CHECK(st == AEAD_OK);
                    written += out_len;
                    AEAD_CHECK_EQ_U64(written, plen);
                    AEAD_CHECK_EQ_MEM(frag_ct, one_ct, plen);
                    AEAD_CHECK_EQ_MEM(frag_tag, one_tag, tlen);
                    aead_ocb_stream_clear(&s);
                    cases++;

                    /* Decrypt side, with the same hold-back. */
                    memset(back, 0, sizeof(back));
                    st = aead_ocb_stream_init_decrypt(&s, &k, nonce,
                                                      sizeof(nonce), alen, 1,
                                                      plen, 1, tlen);
                    AEAD_CHECK(st == AEAD_OK);
                    if (alen != 0u) {
                        st = aead_ocb_stream_aad(&s, aad, alen);
                        AEAD_CHECK(st == AEAD_OK);
                    }
                    off = 0u;
                    si = 0u;
                    back_off = 0u;
                    while (off < plen) {
                        size_t n = frag_schedules[fi][si];

                        if (n == 0u) {
                            si = 0u;
                            n = frag_schedules[fi][si];
                        }
                        if (n > plen - off) {
                            n = plen - off;
                        }
                        st = aead_ocb_stream_update(&s, one_ct + off, n,
                                                    back + back_off,
                                                    MAXB - back_off, &out_len);
                        AEAD_CHECK(st == AEAD_OK);
                        back_off += out_len;
                        off += n;
                        si++;
                    }
                    st = aead_ocb_stream_final_decrypt(&s, back + back_off,
                                                       MAXB - back_off,
                                                       &out_len, one_tag,
                                                       tlen);
                    AEAD_CHECK(st == AEAD_OK);
                    back_off += out_len;
                    AEAD_CHECK_EQ_U64(back_off, plen);
                    AEAD_CHECK_EQ_MEM(back, pt, plen);
                    aead_ocb_stream_clear(&s);
                }
            }
        }
    }
    AEAD_CHECK(cases >= 900);
}

/* ------------------------------------------------------------------ */
/* Negative                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_ocb_negative)
{
    uint8_t key[16];
    uint8_t nonce[15];
    uint8_t aad[20];
    uint8_t pt[40];
    uint8_t ct[40];
    uint8_t tag[16];
    uint8_t bad[16];
    uint8_t back[40];
    aead_key k;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 7u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x60u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0xB0u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 11u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    st = aead_ocb_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                       sizeof(pt), ct, sizeof(ct), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);

    memcpy(bad, tag, 16u);
    bad[1] ^= 0x40u;
    memset(back, 0xEE, sizeof(back));
    st = aead_ocb_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                       sizeof(ct), back, sizeof(back), bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0u);
    }

    {
        uint8_t bad_aad[20];

        memcpy(bad_aad, aad, sizeof(aad));
        bad_aad[0] ^= 0x01u;
        st = aead_ocb_open(&k, nonce, sizeof(nonce), bad_aad, sizeof(bad_aad),
                           ct, sizeof(ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }
    {
        uint8_t bad_ct[40];

        memcpy(bad_ct, ct, sizeof(ct));
        bad_ct[39] ^= 0x01u;
        st = aead_ocb_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), bad_ct,
                           sizeof(bad_ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }

    /* nonce 0 and 16 are out of range. */
    AEAD_CHECK_EQ_U64(aead_ocb_seal(&k, nonce, 0u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 16u),
                      AEAD_ERR_NONCE_LEN);
    AEAD_CHECK_EQ_U64(aead_ocb_seal(&k, nonce, 16u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 16u),
                      AEAD_ERR_NONCE_LEN);
    /* tag 7 and 17 are out of range. */
    AEAD_CHECK_EQ_U64(aead_ocb_seal(&k, nonce, sizeof(nonce), NULL, 0u, pt, 1u,
                                    back, sizeof(back), tag, 7u),
                      AEAD_ERR_TAG_LEN);
    AEAD_CHECK_EQ_U64(aead_ocb_seal(&k, nonce, sizeof(nonce), NULL, 0u, pt, 1u,
                                    back, sizeof(back), tag, 17u),
                      AEAD_ERR_TAG_LEN);

    /* out_cap, nothing written. */
    memset(back, 0x77, sizeof(back));
    st = aead_ocb_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                       sizeof(pt), back, sizeof(pt) - 1u, tag, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_BUFFER_TOO_SMALL);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0x77u);
    }

    /* Overlap. */
    {
        uint8_t buf[128];

        memcpy(buf, pt, sizeof(pt));
        st = aead_ocb_seal(&k, nonce, sizeof(nonce), NULL, 0u, buf, 32u,
                           buf + 5, 64u, tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_OVERLAP);
    }

    /* In-place. */
    {
        uint8_t buf[40];
        uint8_t tag2[16];

        memcpy(buf, pt, sizeof(pt));
        st = aead_ocb_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), buf,
                           sizeof(buf), buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, ct, sizeof(ct));
        AEAD_CHECK_EQ_MEM(tag2, tag, 16u);
        st = aead_ocb_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), buf,
                           sizeof(buf), buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, pt, sizeof(pt));
    }

    /* Verify-only. */
    st = aead_ocb_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                       sizeof(ct), NULL, 0u, tag, 16u);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_ocb_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                       sizeof(ct), NULL, 0u, bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);

    /* final_decrypt on failure zeroises exactly what IT wrote. */
    {
        aead_ocb_stream s;
        size_t out_len = 0u;
        uint8_t tail[16];

        memset(tail, 0x5A, sizeof(tail));
        st = aead_ocb_stream_init_decrypt(&s, &k, nonce, sizeof(nonce), 0u, 1,
                                          sizeof(pt), 1, 16u);
        AEAD_CHECK(st == AEAD_OK);
        /* Feed 35 bytes: 32 are emitted, 3 stay in the carry, so final()
         * writes 3 bytes into `tail` before discovering the bad tag. */
        st = aead_ocb_stream_update(&s, ct, 35u, back, sizeof(back), &out_len);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, 32u);
        st = aead_ocb_stream_final_decrypt(&s, tail, sizeof(tail), &out_len,
                                           bad, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
        AEAD_CHECK_EQ_U64(out_len, 0u);
        /* Only the bytes this call wrote are zeroised (3 here); the rest of
         * the caller's buffer is untouched, which is what the contract says. */
        for (i = 0u; i < 3u; i++) {
            AEAD_CHECK(tail[i] == 0u);
        }
        for (i = 3u; i < sizeof(tail); i++) {
            AEAD_CHECK(tail[i] == 0x5Au);
        }
        aead_ocb_stream_clear(&s);
    }
}
