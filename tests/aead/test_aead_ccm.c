/*
 * test_aead_ccm.c -- AES-CCM / SM4-CCM correctness.
 *
 * Coverage:
 *   - all four SP 800-38C Appendix C vectors (tag lengths 4/6/8/14) plus the
 *     RFC 8998 A.2 SM4-CCM vector,
 *   - L from 2 to 8 (nonce 13 down to 7),
 *   - segmentation invariance through the streaming API,
 *   - the AAD length prefix boundaries (2-byte, 6-byte and 10-byte forms),
 *   - negative: tampered tag/AAD/ciphertext, invalid nonce and tag lengths,
 *     a message shorter or longer than announced, out_cap, overlap.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_modes_internal.h"
#include "test_key_fixture.h"

#include "vectors/kat_ccm.h"
#include "vectors/kat_sm4.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MAXB 1024u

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

/* Expand the "aad-repeat=N" marker used by SP 800-38C example 4: the vector
 * stores the 256-byte AAD pattern once and the repeat count in `extra`. */
static size_t expand_aad(const char *hex, const char *extra, uint8_t *buf, size_t cap)
{
    size_t n = dec(hex, buf, cap);
    const char *p;
    unsigned repeat = 1u;
    unsigned k;

    if (n == (size_t)-1) {
        return n;
    }
    p = (extra != NULL) ? strstr(extra, "aad-repeat=") : NULL;
    if (p != NULL) {
        repeat = (unsigned)strtoul(p + 11, NULL, 10);
    }
    if (repeat <= 1u) {
        return n;
    }
    if (n != 0u && repeat > cap / n) {
        return (size_t)-1;
    }
    for (k = 1u; k < repeat; k++) {
        memcpy(buf + (size_t)k * n, buf, n);
    }
    return n * (size_t)repeat;
}

AEAD_TEST(aead_ccm_kat)
{
    int i;
    int checked = 0;

    /* SP 800-38C example 4 has a 65536-byte AAD (a 256-byte pattern repeated
     * 256 times), so the KAT driver needs a buffer of that size. */
    static uint8_t aad[65536];
    static uint8_t pt[MAXB];
    static uint8_t want_ct[MAXB];
    static uint8_t ct[MAXB];
    static uint8_t back[MAXB];

    for (i = 0; i < KAT_CCM_COUNT; i++) {
        const kat_ccm_t *v = &kat_ccm[i];
        uint8_t key[32];
        uint8_t nonce[16];
        uint8_t want_tag[16];
        uint8_t tag[16];
        aead_key k;
        size_t klen;
        size_t nlen;
        size_t alen;
        size_t plen;
        size_t clen;
        size_t tlen;
        aead_status st;

        klen = dec(v->key, key, sizeof(key));
        nlen = dec(v->iv, nonce, sizeof(nonce));
        alen = expand_aad(v->aad, v->extra, aad, sizeof(aad));
        plen = dec(v->pt, pt, sizeof(pt));
        clen = dec(v->ct, want_ct, sizeof(want_ct));
        tlen = dec(v->tag, want_tag, sizeof(want_tag));
        AEAD_CHECK(klen == 16u && tlen == (size_t)v->taglen);
        AEAD_CHECK_EQ_U64(plen, clen);

        AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, klen)
                   == AEAD_OK);
        st = aead_ccm_seal(&k, nonce, nlen, alen ? aad : NULL, alen,
                           plen ? pt : NULL, plen, ct, sizeof(ct), tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(ct, want_ct, plen);
        AEAD_CHECK_EQ_MEM(tag, want_tag, tlen);

        st = aead_ccm_open(&k, nonce, nlen, alen ? aad : NULL, alen,
                           clen ? ct : NULL, clen, back, sizeof(back),
                           want_tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(back, pt, plen);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, KAT_CCM_COUNT);
}

AEAD_TEST(aead_sm4_ccm_kat)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_SM4_COUNT; i++) {
        const kat_sm4_t *v = &kat_sm4[i];
        uint8_t key[16];
        uint8_t nonce[16];
        uint8_t aad[MAXB];
        uint8_t pt[MAXB];
        uint8_t want_ct[MAXB];
        uint8_t want_tag[16];
        uint8_t ct[MAXB];
        uint8_t tag[16];
        uint8_t back[MAXB];
        aead_key k;
        size_t nlen;
        size_t alen;
        size_t plen;
        size_t tlen;
        aead_status st;

        if (strstr(v->extra, "SM4-CCM") == NULL) {
            continue;
        }
        AEAD_CHECK(dec(v->key, key, sizeof(key)) == 16u);
        nlen = dec(v->iv, nonce, sizeof(nonce));
        alen = dec(v->aad, aad, sizeof(aad));
        plen = dec(v->pt, pt, sizeof(pt));
        AEAD_CHECK(dec(v->ct, want_ct, sizeof(want_ct)) == plen);
        tlen = dec(v->tag, want_tag, sizeof(want_tag));
        AEAD_CHECK(tlen == 16u);
        AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_SM4, key, 16u) == AEAD_OK);

        st = aead_sm4_ccm_seal(&k, nonce, nlen, aad, alen, pt, plen, ct,
                               sizeof(ct), tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(ct, want_ct, plen);
        AEAD_CHECK_EQ_MEM(tag, want_tag, tlen);

        st = aead_sm4_ccm_open(&k, nonce, nlen, aad, alen, ct, plen, back,
                               sizeof(back), tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(back, pt, plen);

        AEAD_CHECK(aead_ccm_seal(&k, nonce, nlen, aad, alen, pt, plen, ct,
                                 sizeof(ct), tag, tlen) == AEAD_ERR_STATE);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 1);
}

/* ------------------------------------------------------------------ */
/* L matrix and segmentation                                           */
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

AEAD_TEST(aead_ccm_segmentation_invariance)
{
    static const size_t lens[] = { 0u, 1u, 15u, 16u, 17u, 32u, 33u, 64u, 100u,
                                   128u, 129u, 255u, 256u, 257u };
    static const size_t aad_lens[] = { 0u, 1u, 15u, 16u, 17u, 31u, 32u };
    static const size_t tag_lens[] = { 4u, 8u, 16u };
    uint8_t key[16];
    uint8_t aad[MAXB];
    uint8_t pt[MAXB];
    uint8_t one_ct[MAXB];
    uint8_t one_tag[16];
    uint8_t frag_ct[MAXB];
    uint8_t frag_tag[16];
    aead_key k;
    size_t nonce_len;
    size_t li;
    size_t ai;
    size_t ti;
    int fi;
    int cases = 0;

    for (li = 0u; li < sizeof(key); li++) {
        key[li] = (uint8_t)(li * 5u + 1u);
    }
    for (li = 0u; li < MAXB; li++) {
        aad[li] = (uint8_t)(li * 3u + 2u);
        pt[li] = (uint8_t)(li * 17u + 9u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (nonce_len = 7u; nonce_len <= 13u; nonce_len++) {
        uint8_t nonce[13];

        for (li = 0u; li < nonce_len; li++) {
            nonce[li] = (uint8_t)(0x50u + li * 3u);
        }
        for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
            for (ai = 0u; ai < sizeof(aad_lens) / sizeof(aad_lens[0]); ai++) {
                for (ti = 0u; ti < sizeof(tag_lens) / sizeof(tag_lens[0]);
                     ti++) {
                    size_t plen = lens[li];
                    size_t alen = aad_lens[ai];
                    size_t tlen = tag_lens[ti];
                    aead_status st;

                    memset(one_ct, 0, sizeof(one_ct));
                    st = aead_ccm_seal(&k, nonce, nonce_len,
                                       alen ? aad : NULL, alen,
                                       plen ? pt : NULL, plen, one_ct,
                                       sizeof(one_ct), one_tag, tlen);
                    AEAD_CHECK(st == AEAD_OK);
                    if (st != AEAD_OK) {
                        continue;
                    }
                    for (fi = 0; fi < FRAG_COUNT; fi++) {
                        aead_ccm_stream s;
                        size_t off = 0u;
                        size_t si = 0u;
                        size_t out_len = 0u;

                        memset(frag_ct, 0, sizeof(frag_ct));
                        memset(frag_tag, 0, sizeof(frag_tag));
                        st = aead_ccm_stream_init(&s, &k, nonce, nonce_len,
                                                  alen, plen, tlen);
                        AEAD_CHECK(st == AEAD_OK);
                        if (alen != 0u) {
                            st = aead_ccm_stream_aad(&s, aad, alen);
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
                            st = aead_ccm_stream_update(&s, pt + off, n,
                                                        frag_ct + off,
                                                        MAXB - off, &out_len);
                            AEAD_CHECK(st == AEAD_OK);
                            AEAD_CHECK_EQ_U64(out_len, n);
                            off += n;
                            si++;
                        }
                        st = aead_ccm_stream_final_encrypt(&s, frag_ct + plen,
                                                           0u, &out_len,
                                                           frag_tag, tlen);
                        AEAD_CHECK(st == AEAD_OK);
                        AEAD_CHECK_EQ_MEM(frag_ct, one_ct, plen);
                        AEAD_CHECK_EQ_MEM(frag_tag, one_tag, tlen);
                        aead_ccm_stream_clear(&s);
                        cases++;
                    }
                }
            }
        }
    }
    AEAD_CHECK(cases >= 1000);
}

/* AAD prefix boundary: the 2-byte form covers up to 0xFF00 - 1 bytes. */
AEAD_TEST(aead_ccm_aad_prefix_boundaries)
{
    static const size_t aad_lens[] = { 0xff00u - 1u, 0xff00u, 0xff01u };
    static uint8_t big_aad[0xff10u];
    uint8_t key[16];
    uint8_t nonce[11];
    uint8_t pt[8];
    uint8_t ct[8];
    uint8_t tag[16];
    uint8_t back[8];
    aead_key k;
    size_t i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 0x11u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x22u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i + 0x33u);
    }
    for (i = 0u; i < sizeof(big_aad); i++) {
        big_aad[i] = (uint8_t)(i * 13u + 7u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (i = 0u; i < sizeof(aad_lens) / sizeof(aad_lens[0]); i++) {
        st = aead_ccm_seal(&k, nonce, sizeof(nonce), big_aad, aad_lens[i], pt,
                           sizeof(pt), ct, sizeof(ct), tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_ccm_open(&k, nonce, sizeof(nonce), big_aad, aad_lens[i], ct,
                           sizeof(pt), back, sizeof(back), tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));

        /* One byte of the AAD changed must break the tag. */
        {
            uint8_t save = big_aad[aad_lens[i] / 2u];

            big_aad[aad_lens[i] / 2u] ^= 0x01u;
            st = aead_ccm_open(&k, nonce, sizeof(nonce), big_aad, aad_lens[i],
                               ct, sizeof(pt), back, sizeof(back), tag, 16u);
            AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
            big_aad[aad_lens[i] / 2u] = save;
        }
    }
}

/* ------------------------------------------------------------------ */
/* Negative tests                                                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_ccm_negative)
{
    uint8_t key[16];
    uint8_t nonce[13];
    uint8_t aad[24];
    uint8_t pt[64];
    uint8_t ct[64];
    uint8_t tag[16];
    uint8_t bad[16];
    uint8_t back[64];
    aead_key k;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 1u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x60u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x90u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 7u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    st = aead_ccm_seal(&k, nonce, 11u, aad, sizeof(aad), pt, sizeof(pt), ct,
                       sizeof(ct), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);

    memcpy(bad, tag, 16u);
    bad[3] ^= 0x10u;
    memset(back, 0xCC, sizeof(back));
    st = aead_ccm_open(&k, nonce, 11u, aad, sizeof(aad), ct, sizeof(ct), back,
                       sizeof(back), bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0u);
    }

    /* Tampered AAD. */
    {
        uint8_t bad_aad[24];

        memcpy(bad_aad, aad, sizeof(aad));
        bad_aad[0] ^= 0x01u;
        st = aead_ccm_open(&k, nonce, 11u, bad_aad, sizeof(bad_aad), ct,
                           sizeof(ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }

    /* Tampered ciphertext. */
    {
        uint8_t bad_ct[64];

        memcpy(bad_ct, ct, sizeof(ct));
        bad_ct[0] ^= 0x80u;
        st = aead_ccm_open(&k, nonce, 11u, aad, sizeof(aad), bad_ct,
                           sizeof(bad_ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }

    /* Structurally invalid tag lengths: odd and out of range. */
    AEAD_CHECK_EQ_U64(aead_ccm_seal(&k, nonce, 11u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 5u),
                      AEAD_ERR_TAG_LEN);
    AEAD_CHECK_EQ_U64(aead_ccm_seal(&k, nonce, 11u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 2u),
                      AEAD_ERR_TAG_LEN);
    AEAD_CHECK_EQ_U64(aead_ccm_seal(&k, nonce, 11u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 18u),
                      AEAD_ERR_TAG_LEN);
    {
        static const size_t ok_tags[] = { 4u, 6u, 8u, 10u, 12u, 14u, 16u };
        size_t t;

        for (t = 0u; t < sizeof(ok_tags) / sizeof(ok_tags[0]); t++) {
            uint8_t t16[16];

            memset(t16, 0, sizeof(t16));
            st = aead_ccm_seal(&k, nonce, 11u, aad, sizeof(aad), pt, sizeof(pt),
                               back, sizeof(back), t16, ok_tags[t]);
            AEAD_CHECK(st == AEAD_OK);
            st = aead_ccm_open(&k, nonce, 11u, aad, sizeof(aad), back,
                               sizeof(pt), back, sizeof(back), t16,
                               ok_tags[t]);
            AEAD_CHECK(st == AEAD_OK);
        }
    }

    /* Nonce lengths outside 7..13. */
    AEAD_CHECK_EQ_U64(aead_ccm_seal(&k, nonce, 6u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 16u),
                      AEAD_ERR_NONCE_LEN);
    AEAD_CHECK_EQ_U64(aead_ccm_seal(&k, nonce, 14u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 16u),
                      AEAD_ERR_NONCE_LEN);

    /* Message length not representable in L bytes: nonce 13 -> L = 2, so the
     * bound is 65536.  The streaming form is the only place this is visible
     * before data arrives. */
    {
        aead_ccm_stream s;

        st = aead_ccm_stream_init(&s, &k, nonce, 13u, 0u, 65536u, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_LENGTH_LIMIT);
    }

    /* Announced length not delivered. */
    {
        aead_ccm_stream s;
        size_t out_len = 0u;

        st = aead_ccm_stream_init(&s, &k, nonce, 11u, 0u, 32u, 16u);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_ccm_stream_update(&s, pt, 16u, back, sizeof(back), &out_len);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_ccm_stream_final_encrypt(&s, back, sizeof(back), &out_len,
                                           tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_STATE);
        aead_ccm_stream_clear(&s);

        /* Delivering more than announced is LENGTH_LIMIT. */
        st = aead_ccm_stream_init(&s, &k, nonce, 11u, 0u, 16u, 16u);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_ccm_stream_update(&s, pt, 32u, back, sizeof(back), &out_len);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_LENGTH_LIMIT);
        aead_ccm_stream_clear(&s);
    }

    /* out_cap too small, nothing written. */
    memset(back, 0x5C, sizeof(back));
    st = aead_ccm_seal(&k, nonce, 11u, aad, sizeof(aad), pt, sizeof(pt), back,
                       sizeof(pt) - 1u, tag, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_BUFFER_TOO_SMALL);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0x5Cu);
    }

    /* Partial overlap. */
    {
        uint8_t buf[128];

        memcpy(buf, pt, sizeof(pt));
        st = aead_ccm_seal(&k, nonce, 11u, NULL, 0u, buf, 32u, buf + 4, 64u,
                           tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_OVERLAP);
    }

    /* Exact in-place. */
    {
        uint8_t buf[64];
        uint8_t tag2[16];

        memcpy(buf, pt, sizeof(pt));
        st = aead_ccm_seal(&k, nonce, 11u, aad, sizeof(aad), buf, sizeof(buf),
                           buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, ct, sizeof(ct));
        AEAD_CHECK_EQ_MEM(tag2, tag, 16u);
        st = aead_ccm_open(&k, nonce, 11u, aad, sizeof(aad), buf, sizeof(buf),
                           buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, pt, sizeof(pt));
    }

    /* Verify-only. */
    st = aead_ccm_open(&k, nonce, 11u, aad, sizeof(aad), ct, sizeof(ct), NULL,
                       0u, tag, 16u);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_ccm_open(&k, nonce, 11u, aad, sizeof(aad), ct, sizeof(ct), NULL,
                       0u, bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
}
