/*
 * test_aead_eax.c -- AES-EAX correctness.
 *
 * Coverage:
 *   - all nine EAX paper Appendix G vectors (tag length 16),
 *   - tag truncation: the leftmost `tag_len` bytes of the full tag, checked
 *     against pycryptodome-derived values in the KAT list and by construction,
 *   - segmentation invariance in both directions,
 *   - negative: tampered tag/AAD/ciphertext, tag_len 0 and 17, nonce_len 0,
 *     out_cap, overlap, verify-only.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_modes_internal.h"
#include "test_key_fixture.h"

#include "vectors/kat_eax.h"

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

AEAD_TEST(aead_eax_kat)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_EAX_COUNT; i++) {
        const kat_eax_t *v = &kat_eax[i];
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
        size_t clen;
        size_t tlen;
        aead_status st;

        AEAD_CHECK(dec(v->key, key, sizeof(key)) == 16u);
        nlen = dec(v->iv, nonce, sizeof(nonce));
        alen = dec(v->aad, aad, sizeof(aad));
        plen = dec(v->pt, pt, sizeof(pt));
        clen = dec(v->ct, want_ct, sizeof(want_ct));
        tlen = dec(v->tag, want_tag, sizeof(want_tag));
        AEAD_CHECK_EQ_U64(plen, clen);
        AEAD_CHECK(tlen == (size_t)v->taglen);
        AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u)
                   == AEAD_OK);

        memset(ct, 0, sizeof(ct));
        st = aead_eax_seal(&k, nonce, nlen, alen ? aad : NULL, alen,
                           plen ? pt : NULL, plen, ct, sizeof(ct), tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(ct, want_ct, plen);
        AEAD_CHECK_EQ_MEM(tag, want_tag, tlen);

        st = aead_eax_open(&k, nonce, nlen, alen ? aad : NULL, alen,
                           clen ? ct : NULL, clen, back, sizeof(back),
                           want_tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(back, pt, plen);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, KAT_EAX_COUNT);
}

/* Truncated tags are the leftmost bytes of the full tag (EAX paper s4). */
AEAD_TEST(aead_eax_tag_truncation)
{
    static const size_t tag_lens[] = { 1u, 2u, 4u, 8u, 12u, 15u, 16u };
    uint8_t key[16];
    uint8_t nonce[16];
    uint8_t aad[24];
    uint8_t pt[40];
    uint8_t full_ct[40];
    uint8_t full_tag[16];
    uint8_t ct[40];
    uint8_t tag[16];
    uint8_t back[40];
    aead_key k;
    size_t ti;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 7u + 2u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 5u + 0x31u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x60u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 3u + 0x90u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    st = aead_eax_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                       sizeof(pt), full_ct, sizeof(full_ct), full_tag, 16u);
    AEAD_CHECK(st == AEAD_OK);

    for (ti = 0u; ti < sizeof(tag_lens) / sizeof(tag_lens[0]); ti++) {
        size_t tlen = tag_lens[ti];

        st = aead_eax_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                           sizeof(pt), ct, sizeof(ct), tag, tlen);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(ct, full_ct, sizeof(ct));
        AEAD_CHECK_EQ_MEM(tag, full_tag, tlen);
        st = aead_eax_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                           sizeof(ct), back, sizeof(back), tag, tlen);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
    }
}

/* ------------------------------------------------------------------ */
/* Segmentation                                                        */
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

AEAD_TEST(aead_eax_segmentation_invariance)
{
    static const size_t lens[] = { 0u, 1u, 15u, 16u, 17u, 32u, 33u, 64u, 100u,
                                   128u, 129u, 255u };
    static const size_t aad_lens[] = { 0u, 1u, 15u, 16u, 17u, 32u };
    static const size_t tag_lens[] = { 16u, 8u, 1u };
    uint8_t key[16];
    uint8_t nonce[16];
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
        key[li] = (uint8_t)(li * 5u + 3u);
    }
    for (li = 0u; li < sizeof(nonce); li++) {
        nonce[li] = (uint8_t)(li * 9u + 0x11u);
    }
    for (li = 0u; li < sizeof(aad); li++) {
        aad[li] = (uint8_t)(li * 7u + 0x22u);
    }
    for (li = 0u; li < MAXB; li++) {
        pt[li] = (uint8_t)(li * 11u + 0x33u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
        for (ai = 0u; ai < sizeof(aad_lens) / sizeof(aad_lens[0]); ai++) {
            for (ti = 0u; ti < sizeof(tag_lens) / sizeof(tag_lens[0]); ti++) {
                size_t plen = lens[li];
                size_t alen = aad_lens[ai];
                size_t tlen = tag_lens[ti];
                aead_status st;

                st = aead_eax_seal(&k, nonce, sizeof(nonce),
                                   alen ? aad : NULL, alen, plen ? pt : NULL,
                                   plen, one_ct, sizeof(one_ct), one_tag, tlen);
                AEAD_CHECK(st == AEAD_OK);
                if (st != AEAD_OK) {
                    continue;
                }
                for (fi = 0; fi < FRAG_COUNT; fi++) {
                    aead_eax_stream s;
                    size_t off = 0u;
                    size_t si = 0u;
                    size_t out_len = 0u;
                    uint8_t back[MAXB];

                    memset(frag_ct, 0, sizeof(frag_ct));
                    memset(frag_tag, 0, sizeof(frag_tag));
                    st = aead_eax_stream_init(&s, &k, nonce, sizeof(nonce),
                                              alen, 1, plen, 1, tlen);
                    AEAD_CHECK(st == AEAD_OK);
                    if (alen != 0u) {
                        st = aead_eax_stream_aad(&s, aad, alen);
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
                        st = aead_eax_stream_update(&s, pt + off, n,
                                                    frag_ct + off, MAXB - off,
                                                    &out_len);
                        AEAD_CHECK(st == AEAD_OK);
                        AEAD_CHECK_EQ_U64(out_len, n);
                        off += n;
                        si++;
                    }
                    st = aead_eax_stream_final_encrypt(&s, frag_ct + plen, 0u,
                                                       &out_len, frag_tag,
                                                       tlen);
                    AEAD_CHECK(st == AEAD_OK);
                    AEAD_CHECK_EQ_MEM(frag_ct, one_ct, plen);
                    AEAD_CHECK_EQ_MEM(frag_tag, one_tag, tlen);
                    aead_eax_stream_clear(&s);
                    cases++;

                    /* Decrypt side. */
                    memset(back, 0, sizeof(back));
                    st = aead_eax_stream_init_decrypt(&s, &k, nonce,
                                                      sizeof(nonce), alen, 1,
                                                      plen, 1, tlen);
                    AEAD_CHECK(st == AEAD_OK);
                    if (alen != 0u) {
                        st = aead_eax_stream_aad(&s, aad, alen);
                        AEAD_CHECK(st == AEAD_OK);
                    }
                    off = 0u;
                    si = 0u;
                    while (off < plen) {
                        size_t n = frag_schedules[fi][si];

                        if (n == 0u) {
                            si = 0u;
                            n = frag_schedules[fi][si];
                        }
                        if (n > plen - off) {
                            n = plen - off;
                        }
                        st = aead_eax_stream_update(&s, one_ct + off, n,
                                                    back + off, MAXB - off,
                                                    &out_len);
                        AEAD_CHECK(st == AEAD_OK);
                        off += n;
                        si++;
                    }
                    st = aead_eax_stream_final_decrypt(&s, back + plen, 0u,
                                                       &out_len, one_tag,
                                                       tlen);
                    AEAD_CHECK(st == AEAD_OK);
                    AEAD_CHECK_EQ_MEM(back, pt, plen);
                    aead_eax_stream_clear(&s);
                }
            }
        }
    }
    AEAD_CHECK(cases >= 500);
}

/* ------------------------------------------------------------------ */
/* Negative                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_eax_negative)
{
    uint8_t key[16];
    uint8_t nonce[16];
    uint8_t aad[20];
    uint8_t pt[48];
    uint8_t ct[48];
    uint8_t tag[16];
    uint8_t bad[16];
    uint8_t back[48];
    aead_key k;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 3u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x70u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0xA0u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 5u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    st = aead_eax_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                       sizeof(pt), ct, sizeof(ct), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);

    memcpy(bad, tag, 16u);
    bad[0] ^= 0x01u;
    memset(back, 0xEE, sizeof(back));
    st = aead_eax_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                       sizeof(ct), back, sizeof(back), bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0u);
    }

    {
        uint8_t bad_aad[20];

        memcpy(bad_aad, aad, sizeof(aad));
        bad_aad[5] ^= 0x10u;
        st = aead_eax_open(&k, nonce, sizeof(nonce), bad_aad, sizeof(bad_aad),
                           ct, sizeof(ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }
    {
        uint8_t bad_ct[48];

        memcpy(bad_ct, ct, sizeof(ct));
        bad_ct[0] ^= 0x01u;
        st = aead_eax_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), bad_ct,
                           sizeof(bad_ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }

    /* tag_len 0 and 17 are out of range. */
    AEAD_CHECK_EQ_U64(aead_eax_seal(&k, nonce, sizeof(nonce), NULL, 0u, pt, 1u,
                                    back, sizeof(back), tag, 0u),
                      AEAD_ERR_TAG_LEN);
    AEAD_CHECK_EQ_U64(aead_eax_seal(&k, nonce, sizeof(nonce), NULL, 0u, pt, 1u,
                                    back, sizeof(back), tag, 17u),
                      AEAD_ERR_TAG_LEN);

    /* nonce_len 0 is invalid for EAX. */
    AEAD_CHECK_EQ_U64(aead_eax_seal(&k, nonce, 0u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 16u),
                      AEAD_ERR_NONCE_LEN);

    /* out_cap, nothing written. */
    memset(back, 0x77, sizeof(back));
    st = aead_eax_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                       sizeof(pt), back, sizeof(pt) - 1u, tag, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_BUFFER_TOO_SMALL);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0x77u);
    }

    /* Overlap. */
    {
        uint8_t buf[128];

        memcpy(buf, pt, sizeof(pt));
        st = aead_eax_seal(&k, nonce, sizeof(nonce), NULL, 0u, buf, 32u,
                           buf + 8, 64u, tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_OVERLAP);
    }

    /* In-place. */
    {
        uint8_t buf[48];
        uint8_t tag2[16];

        memcpy(buf, pt, sizeof(pt));
        st = aead_eax_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), buf,
                           sizeof(buf), buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, ct, sizeof(ct));
        AEAD_CHECK_EQ_MEM(tag2, tag, 16u);
        st = aead_eax_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), buf,
                           sizeof(buf), buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, pt, sizeof(pt));
    }

    /* Verify-only. */
    st = aead_eax_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                       sizeof(ct), NULL, 0u, tag, 16u);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_eax_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                       sizeof(ct), NULL, 0u, bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
}
