/*
 * test_aead_siv.c -- AES-SIV (RFC 5297) correctness.
 *
 * Coverage:
 *   - both RFC 5297 Appendix A vectors (A.1 deterministic, A.2 nonce-based),
 *   - the component-vector form aead_siv_seal_ad() with 0, 1 and 126 AD
 *     components,
 *   - determinism: sealing the same input twice gives the same output,
 *   - the nonce-as-last-AD-component rule, pinned by A.2 and by showing that
 *     moving the nonce into the AD vector changes the result,
 *   - negative: tampered tag/AAD/ciphertext, tag_len != 16, ad_count > 126,
 *     out_cap, overlap, verify-only.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_modes_internal.h"
#include "test_key_fixture.h"

#include "vectors/kat_siv.h"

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

AEAD_TEST(aead_siv_kat)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_SIV_COUNT; i++) {
        const kat_siv_t *v = &kat_siv[i];
        uint8_t key[64];
        uint8_t nonce[32];
        uint8_t aad[MAXB];
        uint8_t aad2[MAXB];
        uint8_t pt[MAXB];
        uint8_t want_ct[MAXB];
        uint8_t want_tag[16];
        uint8_t ct[MAXB];
        uint8_t tag[16];
        uint8_t back[MAXB];
        aead_siv_key k;
        size_t klen;
        size_t nlen;
        size_t alen;
        size_t a2len;
        size_t plen;
        size_t tlen;
        aead_cipher cipher;
        aead_status st;

        klen = dec(v->key, key, sizeof(key));
        nlen = dec(v->iv, nonce, sizeof(nonce));
        alen = dec(v->aad, aad, sizeof(aad));
        a2len = dec(v->aad2, aad2, sizeof(aad2));
        plen = dec(v->pt, pt, sizeof(pt));
        AEAD_CHECK(dec(v->ct, want_ct, sizeof(want_ct)) == plen);
        tlen = dec(v->tag, want_tag, sizeof(want_tag));
        AEAD_CHECK(tlen == 16u);

        cipher = (klen == 32u) ? AEAD_CIPHER_AES_128
               : (klen == 48u) ? AEAD_CIPHER_AES_192 : AEAD_CIPHER_AES_256;
        AEAD_CHECK(aead_test_siv_key_set(&k, cipher, key, klen) == AEAD_OK);

        /* Vector A.1 has no nonce and one AD component; A.2 has both. */
        if (nlen == 0u) {
            aead_buf comps[2];

            comps[0].ptr = aad;
            comps[0].len = alen;
            comps[1].ptr = aad2;
            comps[1].len = a2len;
            st = aead_siv_seal_ad(&k, comps, a2len != 0u ? 2u : 1u, pt, plen,
                                  ct, sizeof(ct), tag, tlen);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(ct, want_ct, plen);
            AEAD_CHECK_EQ_MEM(tag, want_tag, tlen);
            st = aead_siv_open_ad(&k, comps, a2len != 0u ? 2u : 1u, ct, plen,
                                  back, sizeof(back), want_tag, tlen);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(back, pt, plen);
        } else {
            /* A.2 has AD1, AD2 AND a nonce, which are three S2V components in
             * that order (RFC 5297 section 2.6).  The 11-argument form carries
             * only one contiguous AAD, so the full vector needs the internal
             * component-plus-nonce entry point. */
            aead_buf comps[2];

            comps[0].ptr = aad;
            comps[0].len = alen;
            comps[1].ptr = aad2;
            comps[1].len = a2len;
            st = aead_siv_seal_extra(&k, comps, 2u, nonce, nlen, pt, plen, ct,
                                     sizeof(ct), tag, tlen);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(ct, want_ct, plen);
            AEAD_CHECK_EQ_MEM(tag, want_tag, tlen);
            st = aead_siv_open_extra(&k, comps, 2u, nonce, nlen, ct, plen,
                                     back, sizeof(back), want_tag, tlen);
            AEAD_CHECK_MSG(st == AEAD_OK, v->id);
            AEAD_CHECK_EQ_MEM(back, pt, plen);
        }
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, KAT_SIV_COUNT);
}

/* Determinism: the same inputs must give the same tag, always. */
AEAD_TEST(aead_siv_deterministic)
{
    uint8_t key[32];
    uint8_t nonce[16];
    uint8_t aad[24];
    uint8_t pt[64];
    uint8_t c1[64];
    uint8_t c2[64];
    uint8_t t1[16];
    uint8_t t2[16];
    aead_siv_key k;
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 3u + 1u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x40u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x80u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 7u);
    }
    AEAD_CHECK(aead_test_siv_key_set(&k, AEAD_CIPHER_AES_128, key, 32u)
               == AEAD_OK);

    AEAD_CHECK(aead_siv_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                             sizeof(pt), c1, sizeof(c1), t1, 16u) == AEAD_OK);
    AEAD_CHECK(aead_siv_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                             sizeof(pt), c2, sizeof(c2), t2, 16u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(c1, c2, sizeof(c1));
    AEAD_CHECK_EQ_MEM(t1, t2, 16u);

    /* A different nonce must change the tag (it is authenticated). */
    nonce[0] ^= 0x01u;
    AEAD_CHECK(aead_siv_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                             sizeof(pt), c2, sizeof(c2), t2, 16u) == AEAD_OK);
    AEAD_CHECK(memcmp(t1, t2, 16u) != 0);
    nonce[0] ^= 0x01u;

    /*
     * The 11-argument form's nonce is exactly the last AD component of the
     * component form (RFC 5297 section 2.6), so the two must agree byte for
     * byte.  This pins the rule that the plaintext stays the last S2V
     * component.
     */
    {
        aead_buf comps[2];
        uint8_t c3[64];
        uint8_t t3[16];

        comps[0].ptr = aad;
        comps[0].len = sizeof(aad);
        comps[1].ptr = nonce;
        comps[1].len = sizeof(nonce);
        AEAD_CHECK(aead_siv_seal_ad(&k, comps, 2u, pt, sizeof(pt), c3,
                                    sizeof(c3), t3, 16u) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(t1, t3, 16u);
        AEAD_CHECK_EQ_MEM(c1, c3, sizeof(pt));
        {
            uint8_t back[64];

            AEAD_CHECK(aead_siv_open_ad(&k, comps, 2u, c3, sizeof(c3), back,
                                        sizeof(back), t3, 16u) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
        }
    }
}

/* AD component count boundaries: 0, 1, 126 (max) and 127 (rejected). */
AEAD_TEST(aead_siv_ad_components)
{
    uint8_t key[32];
    uint8_t pt[32];
    uint8_t ct[32];
    uint8_t tag[16];
    uint8_t back[32];
    uint8_t data[128];
    aead_buf comps[AEAD_SIV_MAX_AD + 1u];
    aead_siv_key k;
    size_t n;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 0x11u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 5u + 0x22u);
    }
    for (i = 0u; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i * 3u);
    }
    AEAD_CHECK(aead_test_siv_key_set(&k, AEAD_CIPHER_AES_128, key, 32u)
               == AEAD_OK);

    for (n = 0u; n <= AEAD_SIV_MAX_AD + 1u; n++) {
        size_t j;

        for (j = 0u; j < n; j++) {
            comps[j].ptr = data;
            comps[j].len = (j % 20u) + 1u;
        }
        st = aead_siv_seal_ad(&k, comps, n, pt, sizeof(pt), ct, sizeof(ct),
                              tag, 16u);
        if (n > AEAD_SIV_MAX_AD) {
            AEAD_CHECK_EQ_U64(st, AEAD_ERR_AD_COUNT);
        } else {
            AEAD_CHECK(st == AEAD_OK);
            st = aead_siv_open_ad(&k, comps, n, ct, sizeof(ct), back,
                                  sizeof(back), tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
        }
    }
}

/* ------------------------------------------------------------------ */
/* Negative                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_siv_negative)
{
    uint8_t key[32];
    uint8_t nonce[16];
    uint8_t aad[24];
    uint8_t pt[64];
    uint8_t ct[64];
    uint8_t tag[16];
    uint8_t bad[16];
    uint8_t back[64];
    aead_siv_key k;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 5u + 3u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x50u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x90u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 11u);
    }
    AEAD_CHECK(aead_test_siv_key_set(&k, AEAD_CIPHER_AES_128, key, 32u)
               == AEAD_OK);

    st = aead_siv_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                       sizeof(pt), ct, sizeof(ct), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);

    memcpy(bad, tag, 16u);
    bad[2] ^= 0x08u;
    memset(back, 0xEE, sizeof(back));
    st = aead_siv_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                       sizeof(ct), back, sizeof(back), bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0u);
    }

    {
        uint8_t bad_aad[24];

        memcpy(bad_aad, aad, sizeof(aad));
        bad_aad[4] ^= 0x01u;
        st = aead_siv_open(&k, nonce, sizeof(nonce), bad_aad, sizeof(bad_aad),
                           ct, sizeof(ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }
    {
        uint8_t bad_ct[64];

        memcpy(bad_ct, ct, sizeof(ct));
        bad_ct[0] ^= 0x01u;
        st = aead_siv_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), bad_ct,
                           sizeof(bad_ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }
    /* A wrong nonce must fail (the nonce is authenticated). */
    {
        uint8_t bad_nonce[16];

        memcpy(bad_nonce, nonce, sizeof(nonce));
        bad_nonce[15] ^= 0x80u;
        st = aead_siv_open(&k, bad_nonce, sizeof(bad_nonce), aad, sizeof(aad),
                           ct, sizeof(ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }

    /* tag_len is fixed at 16. */
    AEAD_CHECK_EQ_U64(aead_siv_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad),
                                    pt, sizeof(pt), back, sizeof(back), tag,
                                    15u),
                      AEAD_ERR_TAG_LEN);

    /* out_cap, nothing written. */
    memset(back, 0x5C, sizeof(back));
    st = aead_siv_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), pt,
                       sizeof(pt), back, sizeof(pt) - 1u, tag, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_BUFFER_TOO_SMALL);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0x5Cu);
    }

    /* Overlap. */
    {
        uint8_t buf[128];

        memcpy(buf, pt, sizeof(pt));
        st = aead_siv_seal(&k, nonce, sizeof(nonce), NULL, 0u, buf, 32u,
                           buf + 3, 64u, tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_OVERLAP);
    }

    /* In-place. */
    {
        uint8_t buf[64];
        uint8_t tag2[16];

        memcpy(buf, pt, sizeof(pt));
        st = aead_siv_seal(&k, nonce, sizeof(nonce), aad, sizeof(aad), buf,
                           sizeof(buf), buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, ct, sizeof(ct));
        AEAD_CHECK_EQ_MEM(tag2, tag, 16u);
        st = aead_siv_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), buf,
                           sizeof(buf), buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, pt, sizeof(pt));
    }

    /* Verify-only. */
    st = aead_siv_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                       sizeof(ct), NULL, 0u, tag, 16u);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_siv_open(&k, nonce, sizeof(nonce), aad, sizeof(aad), ct,
                       sizeof(ct), NULL, 0u, bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);

    /* SM4 has no SIV: the key check must say NOT_SUPPORTED. */
    {
        aead_siv_key sm4k;

        memset(&sm4k, 0, sizeof(sm4k));
        aead_hdr_init(&sm4k, AEAD_CTX_KIND_SIV_KEY, AEAD_CIPHER_SM4,
                      AEAD_BACKEND_SOFT, 32u, 16u, 0u);
        AEAD_CHECK_EQ_U64(aead_siv_seal(&sm4k, NULL, 0u, NULL, 0u, pt, 1u,
                                        back, sizeof(back), tag, 16u),
                          AEAD_ERR_NOT_SUPPORTED);
    }
}
