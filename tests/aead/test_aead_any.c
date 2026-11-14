/*
 * test_aead_any.c -- aead_any_stream_* and the generic aead_seal()/aead_open().
 *
 * Coverage:
 *   - aead_any_stream_init + aad + update + final_encrypt for GCM, CCM, EAX
 *     and OCB must equal the per-mode one-shot output byte for byte,
 *   - aead_any_stream_mode() latches the mode and reports NONE for an
 *     uninitialised context,
 *   - SIV and GCM-SIV have no streaming form: AEAD_ERR_NOT_SUPPORTED,
 *   - CCM requires both lengths up front: AEAD_ERR_INVALID_ARG when a
 *     len_known flag is 0,
 *   - the generic aead_seal()/aead_open() parameter-struct entry point for
 *     every mode, including the AD-component list,
 *   - the tag/nonce/mode policy functions,
 *   - the mode/overhead/max-bytes introspection functions.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_modes_internal.h"
#include "aead_any_internal.h"
#include "test_key_fixture.h"

#include <aead/aead.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define MAXB 256u

/* ------------------------------------------------------------------ */
/* Policy functions                                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_any_policy)
{
    /* GCM admits exactly 4, 8, 12..16. */
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_GCM, 4u));
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_GCM, 8u));
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_GCM, 12u));
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_GCM, 16u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_GCM, 5u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_GCM, 6u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_GCM, 7u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_GCM, 9u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_GCM, 10u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_GCM, 11u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_GCM, 3u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_GCM, 17u));

    /* CCM: even, 4..16. */
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_CCM, 4u));
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_CCM, 16u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_CCM, 5u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_CCM, 2u));

    /* EAX 1..16, OCB 8..16, fixed modes exactly 16. */
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_EAX, 1u));
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_EAX, 16u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_EAX, 0u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_EAX, 17u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_OCB, 7u));
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_OCB, 8u));
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_OCB, 16u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_OCB, 17u));
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_SIV, 16u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_SIV, 15u));
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_GCM_SIV, 16u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_GCM_SIV, 12u));
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_CHACHA20_POLY1305, 16u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_CHACHA20_POLY1305, 8u));

    /* Safety recommendation: >= 12, or the fixed length. */
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_GCM, 16u));
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_GCM, 12u));
    AEAD_CHECK(!aead_tag_len_safe(AEAD_MODE_GCM, 4u));
    AEAD_CHECK(!aead_tag_len_safe(AEAD_MODE_GCM, 8u));
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_SIV, 16u));

    /* Nonce policy. */
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_GCM, 12u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_GCM, 1u));
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_GCM, 0u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_CCM, 7u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_CCM, 13u));
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_CCM, 6u));
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_CCM, 14u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_OCB, 15u));
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_OCB, 16u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_SIV, 0u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_SIV, 999u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_GCM_SIV, 12u));
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_GCM_SIV, 11u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_CHACHA20_POLY1305, 12u));
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_CHACHA20_POLY1305, 24u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_XCHACHA20_POLY1305, 24u));
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_XCHACHA20_POLY1305, 12u));

    /* Mode classification. */
    AEAD_CHECK(aead_mode_is_aead(AEAD_MODE_GCM));
    AEAD_CHECK(aead_mode_is_aead(AEAD_MODE_XCHACHA20_POLY1305));
    AEAD_CHECK(!aead_mode_is_aead(AEAD_MODE_CBC));
    AEAD_CHECK(!aead_mode_is_aead(AEAD_MODE_NONE));
    AEAD_CHECK(!aead_mode_is_aead(AEAD_MODE_COUNT));

    /* Overhead and limits. */
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_GCM, 16u), 16u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_GCM, 5u), 0u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_CBC, 16u), 0u);
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_GCM), AEAD_GCM_MAX_BYTES);
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_SIV), AEAD_SIV_MAX_BYTES);
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_GCM_SIV),
                      AEAD_GCM_SIV_MAX_BYTES);
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_CBC), 0u);
}

/* ------------------------------------------------------------------ */
/* aead_any_stream: equality with the per-mode one-shot                */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_any_stream_matches_oneshot)
{
    static const aead_mode modes[] = {
        AEAD_MODE_GCM, AEAD_MODE_CCM, AEAD_MODE_EAX, AEAD_MODE_OCB
    };
    static const size_t lens[] = { 0u, 1u, 15u, 16u, 17u, 33u, 64u, 100u };
    uint8_t key[16];
    uint8_t nonce[16];
    uint8_t aad[24];
    uint8_t pt[MAXB];
    uint8_t one_ct[MAXB];
    uint8_t one_tag[16];
    uint8_t any_ct[MAXB];
    uint8_t any_tag[16];
    aead_key k;
    size_t mi;
    size_t li;
    unsigned i;
    int cases = 0;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 3u + 1u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 5u + 0x11u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x22u);
    }
    for (i = 0u; i < MAXB; i++) {
        pt[i] = (uint8_t)(i * 7u + 0x33u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (mi = 0u; mi < sizeof(modes) / sizeof(modes[0]); mi++) {
        aead_mode mode = modes[mi];
        size_t nlen = (mode == AEAD_MODE_CCM) ? 11u : 12u;

        for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
            size_t plen = lens[li];
            aead_status st;

            /* One-shot reference through the per-mode function. */
            if (mode == AEAD_MODE_GCM) {
                st = aead_gcm_seal(&k, nonce, nlen, aad, sizeof(aad), pt, plen,
                                   one_ct, sizeof(one_ct), one_tag, 16u);
            } else if (mode == AEAD_MODE_CCM) {
                st = aead_ccm_seal(&k, nonce, nlen, aad, sizeof(aad), pt, plen,
                                   one_ct, sizeof(one_ct), one_tag, 16u);
            } else if (mode == AEAD_MODE_EAX) {
                st = aead_eax_seal(&k, nonce, nlen, aad, sizeof(aad), pt, plen,
                                   one_ct, sizeof(one_ct), one_tag, 16u);
            } else {
                st = aead_ocb_seal(&k, nonce, nlen, aad, sizeof(aad), pt, plen,
                                   one_ct, sizeof(one_ct), one_tag, 16u);
            }
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK) {
                continue;
            }

            /* The same message through aead_any_stream, in ragged pieces. */
            {
                aead_any_stream s;
                size_t off = 0u;
                size_t written = 0u;
                size_t out_len = 0u;
                static const size_t sched[] = { 1u, 2u, 15u, 3u, 17u, 5u };

                memset(any_ct, 0, sizeof(any_ct));
                st = aead_any_stream_init(&s, mode, &k, nonce, nlen,
                                          sizeof(aad), 1, plen, 1, 16u);
                AEAD_CHECK(st == AEAD_OK);
                AEAD_CHECK_EQ_U64(aead_any_stream_mode(&s), mode);
                st = aead_any_stream_aad(&s, aad, sizeof(aad));
                AEAD_CHECK(st == AEAD_OK);
                while (off < plen) {
                    size_t n = sched[(off / 7u) % 6u];

                    if (n > plen - off) {
                        n = plen - off;
                    }
                    st = aead_any_stream_update(&s, pt + off, n,
                                                any_ct + written,
                                                sizeof(any_ct) - written,
                                                &out_len);
                    AEAD_CHECK(st == AEAD_OK);
                    written += out_len;
                    off += n;
                }
                st = aead_any_stream_final_encrypt(&s, any_ct + written,
                                                   sizeof(any_ct) - written,
                                                   &out_len, any_tag, 16u);
                AEAD_CHECK(st == AEAD_OK);
                written += out_len;
                AEAD_CHECK_EQ_U64(written, plen);
                AEAD_CHECK_EQ_MEM(any_ct, one_ct, plen);
                AEAD_CHECK_EQ_MEM(any_tag, one_tag, 16u);
                aead_any_stream_clear(&s);
                AEAD_CHECK_EQ_U64(aead_any_stream_mode(&s), AEAD_MODE_NONE);
            }
            cases++;
        }
    }
    AEAD_CHECK(cases >= 30);
}

/* aead_any_stream decrypt must match the per-mode open. */
AEAD_TEST(aead_any_stream_decrypt)
{
    static const aead_mode modes[] = {
        AEAD_MODE_GCM, AEAD_MODE_CCM, AEAD_MODE_EAX, AEAD_MODE_OCB
    };
    uint8_t key[16];
    uint8_t nonce[16];
    uint8_t aad[20];
    uint8_t pt[80];
    uint8_t ct[80];
    uint8_t tag[16];
    uint8_t back[80];
    aead_key k;
    size_t mi;
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 0x40u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x60u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i * 3u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 9u + 1u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (mi = 0u; mi < sizeof(modes) / sizeof(modes[0]); mi++) {
        aead_mode mode = modes[mi];
        size_t nlen = (mode == AEAD_MODE_CCM) ? 11u : 12u;
        aead_status st;

        if (mode == AEAD_MODE_GCM) {
            st = aead_gcm_seal(&k, nonce, nlen, aad, sizeof(aad), pt,
                               sizeof(pt), ct, sizeof(ct), tag, 16u);
        } else if (mode == AEAD_MODE_CCM) {
            st = aead_ccm_seal(&k, nonce, nlen, aad, sizeof(aad), pt,
                               sizeof(pt), ct, sizeof(ct), tag, 16u);
        } else if (mode == AEAD_MODE_EAX) {
            st = aead_eax_seal(&k, nonce, nlen, aad, sizeof(aad), pt,
                               sizeof(pt), ct, sizeof(ct), tag, 16u);
        } else {
            st = aead_ocb_seal(&k, nonce, nlen, aad, sizeof(aad), pt,
                               sizeof(pt), ct, sizeof(ct), tag, 16u);
        }
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            continue;
        }

        {
            aead_any_stream s;
            size_t off = 0u;
            size_t written = 0u;
            size_t out_len = 0u;

            memset(back, 0, sizeof(back));
            st = aead_any_stream_init_decrypt(&s, mode, &k, nonce, nlen,
                                              sizeof(aad), 1, sizeof(pt), 1,
                                              16u);
            AEAD_CHECK(st == AEAD_OK);
            st = aead_any_stream_aad(&s, aad, sizeof(aad));
            AEAD_CHECK(st == AEAD_OK);
            while (off < sizeof(pt)) {
                size_t n = (sizeof(pt) - off < 13u) ? sizeof(pt) - off : 13u;

                st = aead_any_stream_update(&s, ct + off, n, back + written,
                                            sizeof(back) - written, &out_len);
                AEAD_CHECK(st == AEAD_OK);
                written += out_len;
                off += n;
            }
            st = aead_any_stream_final_decrypt(&s, back + written,
                                               sizeof(back) - written,
                                               &out_len, tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            written += out_len;
            AEAD_CHECK_EQ_U64(written, sizeof(pt));
            AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
            aead_any_stream_clear(&s);
        }

        /* A tampered tag must fail through the any path too. */
        {
            aead_any_stream s;
            size_t written = 0u;
            size_t out_len = 0u;
            uint8_t bad[16];

            memcpy(bad, tag, 16u);
            bad[0] ^= 0x01u;
            memset(back, 0xEE, sizeof(back));
            st = aead_any_stream_init_decrypt(&s, mode, &k, nonce, nlen,
                                              sizeof(aad), 1, sizeof(pt), 1,
                                              16u);
            AEAD_CHECK(st == AEAD_OK);
            st = aead_any_stream_aad(&s, aad, sizeof(aad));
            AEAD_CHECK(st == AEAD_OK);
            st = aead_any_stream_update(&s, ct, sizeof(ct), back,
                                        sizeof(back), &out_len);
            AEAD_CHECK(st == AEAD_OK);
            written += out_len;
            st = aead_any_stream_final_decrypt(&s, back + written,
                                               sizeof(back) - written,
                                               &out_len, bad, 16u);
            AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
            aead_any_stream_clear(&s);
        }
    }
}

AEAD_TEST(aead_any_stream_rejections)
{
    uint8_t key[16];
    uint8_t nonce[24];
    uint8_t pt[16];
    uint8_t out[32];
    aead_key k;
    aead_any_stream s;
    aead_status st;
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 1u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)i;
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)i;
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    /* SIV and GCM-SIV have no streaming form. */
    AEAD_CHECK_EQ_U64(aead_any_stream_init(&s, AEAD_MODE_SIV, &k, nonce, 16u,
                                           0u, 1, 0u, 1, 16u),
                      AEAD_ERR_NOT_SUPPORTED);
    AEAD_CHECK_EQ_U64(aead_any_stream_init(&s, AEAD_MODE_GCM_SIV, &k, nonce,
                                           12u, 0u, 1, 0u, 1, 16u),
                      AEAD_ERR_NOT_SUPPORTED);
    /* A non-AEAD mode is not supported. */
    AEAD_CHECK_EQ_U64(aead_any_stream_init(&s, AEAD_MODE_CBC, &k, nonce, 16u,
                                           0u, 1, 0u, 1, 16u),
                      AEAD_ERR_NOT_SUPPORTED);
    AEAD_CHECK_EQ_U64(aead_any_stream_init(&s, AEAD_MODE_NONE, &k, nonce, 16u,
                                           0u, 1, 0u, 1, 16u),
                      AEAD_ERR_NOT_SUPPORTED);

    /* CCM needs both totals up front. */
    AEAD_CHECK_EQ_U64(aead_any_stream_init(&s, AEAD_MODE_CCM, &k, nonce, 11u,
                                           0u, 0, 0u, 1, 16u),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_any_stream_init(&s, AEAD_MODE_CCM, &k, nonce, 11u,
                                           0u, 1, 0u, 0, 16u),
                      AEAD_ERR_INVALID_ARG);
    /* ... and works when both are known. */
    st = aead_any_stream_init(&s, AEAD_MODE_CCM, &k, nonce, 11u, 0u, 1, 16u, 1,
                              16u);
    AEAD_CHECK(st == AEAD_OK);
    aead_any_stream_clear(&s);

    /* An invalid tag length is caught by the dispatcher itself. */
    AEAD_CHECK_EQ_U64(aead_any_stream_init(&s, AEAD_MODE_GCM, &k, nonce, 12u,
                                           0u, 1, 0u, 1, 7u),
                      AEAD_ERR_TAG_LEN);

    /* Uninitialised context. */
    memset(&s, 0, sizeof(s));
    AEAD_CHECK_EQ_U64(aead_any_stream_mode(&s), AEAD_MODE_NONE);
    {
        size_t out_len = 0u;

        AEAD_CHECK_EQ_U64(aead_any_stream_update(&s, pt, 1u, out, sizeof(out),
                                                 &out_len),
                          AEAD_ERR_CTX_CORRUPT);
        AEAD_CHECK_EQ_U64(aead_any_stream_aad(&s, pt, 1u),
                          AEAD_ERR_CTX_CORRUPT);
        AEAD_CHECK_EQ_U64(aead_any_stream_final_encrypt(&s, out, sizeof(out),
                                                        &out_len, out, 16u),
                          AEAD_ERR_CTX_CORRUPT);
        AEAD_CHECK_EQ_U64(aead_any_stream_final_decrypt(&s, out, sizeof(out),
                                                        &out_len, out, 16u),
                          AEAD_ERR_CTX_CORRUPT);
    }
}

/* ------------------------------------------------------------------ */
/* Generic aead_seal / aead_open                                       */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_generic_seal_open)
{
    uint8_t key[16];
    uint8_t chacha_key[32];
    uint8_t nonce[24];
    uint8_t aad[16];
    uint8_t pt[48];
    uint8_t ct[48];
    uint8_t tag[16];
    uint8_t back[48];
    aead_key k;
    aead_buf ad[2];
    aead_aead_params p;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 3u + 2u);
    }
    for (i = 0u; i < sizeof(chacha_key); i++) {
        chacha_key[i] = (uint8_t)(i * 11u + 0x9Eu);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 5u + 1u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x11u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 7u + 0x33u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    /* Two AD components must concatenate for non-SIV modes. */
    ad[0].ptr = aad;
    ad[0].len = 6u;
    ad[1].ptr = aad + 6u;
    ad[1].len = 10u;

    memset(&p, 0, sizeof(p));
    p.mode = AEAD_MODE_GCM;
    p.key = &k;
    p.nonce = nonce;
    p.nonce_len = 12u;
    p.ad = ad;
    p.ad_count = 2u;
    p.in = pt;
    p.in_len = sizeof(pt);
    p.out = ct;
    p.out_cap = sizeof(ct);
    p.tag = tag;
    p.tag_len = 16u;

    st = aead_seal(&p);
    AEAD_CHECK(st == AEAD_OK);

    /* The same result as one contiguous AAD. */
    {
        uint8_t ct2[48];
        uint8_t tag2[16];

        AEAD_CHECK(aead_gcm_seal(&k, nonce, 12u, aad, sizeof(aad), pt,
                                 sizeof(pt), ct2, sizeof(ct2), tag2, 16u)
                   == AEAD_OK);
        AEAD_CHECK_EQ_MEM(ct, ct2, sizeof(ct));
        AEAD_CHECK_EQ_MEM(tag, tag2, 16u);
    }

    p.in = ct;
    p.out = back;
    p.out_cap = sizeof(back);
    st = aead_open(&p);
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));

    /* Every mode through the generic entry point, seal then open. */
    {
        static const aead_mode modes[] = {
            AEAD_MODE_GCM, AEAD_MODE_CCM, AEAD_MODE_EAX, AEAD_MODE_OCB,
            AEAD_MODE_CHACHA20_POLY1305
        };
        size_t mi;

        for (mi = 0u; mi < sizeof(modes) / sizeof(modes[0]); mi++) {
            aead_mode mode = modes[mi];

            memset(&p, 0, sizeof(p));
            p.mode = mode;
            p.key = &k;
            p.nonce = nonce;
            p.nonce_len = (mode == AEAD_MODE_CCM) ? 11u
                        : (mode == AEAD_MODE_CHACHA20_POLY1305) ? 12u : 12u;
            p.ad = ad;
            p.ad_count = 2u;
            p.in = pt;
            p.in_len = sizeof(pt);
            p.out = ct;
            p.out_cap = sizeof(ct);
            p.tag = tag;
            p.tag_len = 16u;
            if (mode == AEAD_MODE_CHACHA20_POLY1305) {
                p.key = NULL;
                p.raw_key = chacha_key;
            }
            st = aead_seal(&p);
            AEAD_CHECK_MSG(st == AEAD_OK, aead_mode_name(mode));
            if (st != AEAD_OK) {
                continue;
            }
            p.in = ct;
            p.out = back;
            p.out_cap = sizeof(back);
            st = aead_open(&p);
            AEAD_CHECK_MSG(st == AEAD_OK, aead_mode_name(mode));
            AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
        }
    }

    /* SIV and GCM-SIV through the generic entry point. */
    {
        aead_siv_key sk;
        uint8_t k32[32];

        memcpy(k32, key, 16u);
        memcpy(k32 + 16, key, 16u);
        AEAD_CHECK(aead_test_siv_key_set(&sk, AEAD_CIPHER_AES_128, k32, 32u)
                   == AEAD_OK);

        memset(&p, 0, sizeof(p));
        p.mode = AEAD_MODE_SIV;
        p.siv_key = &sk;
        p.nonce = nonce;
        p.nonce_len = 16u;
        p.ad = ad;
        p.ad_count = 2u;
        p.in = pt;
        p.in_len = sizeof(pt);
        p.out = ct;
        p.out_cap = sizeof(ct);
        p.tag = tag;
        p.tag_len = 16u;
        AEAD_CHECK(aead_seal(&p) == AEAD_OK);
        p.in = ct;
        p.out = back;
        p.out_cap = sizeof(back);
        AEAD_CHECK(aead_open(&p) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));

        /* Deterministic SIV: nonce_len == 0. */
        p.nonce = NULL;
        p.nonce_len = 0u;
        p.in = pt;
        p.out = ct;
        p.out_cap = sizeof(ct);
        AEAD_CHECK(aead_seal(&p) == AEAD_OK);
        p.in = ct;
        p.out = back;
        p.out_cap = sizeof(back);
        AEAD_CHECK(aead_open(&p) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));

        memset(&p, 0, sizeof(p));
        p.mode = AEAD_MODE_GCM_SIV;
        p.siv_key = &sk;
        p.nonce = nonce;
        p.nonce_len = 12u;
        p.ad = ad;
        p.ad_count = 2u;
        p.in = pt;
        p.in_len = sizeof(pt);
        p.out = ct;
        p.out_cap = sizeof(ct);
        p.tag = tag;
        p.tag_len = 16u;
        AEAD_CHECK(aead_seal(&p) == AEAD_OK);
        p.in = ct;
        p.out = back;
        p.out_cap = sizeof(back);
        AEAD_CHECK(aead_open(&p) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
    }

    /* Argument policy. */
    memset(&p, 0, sizeof(p));
    p.mode = AEAD_MODE_GCM;
    p.key = &k;
    p.nonce = nonce;
    p.nonce_len = 12u;
    p.in = pt;
    p.in_len = 4u;
    p.out = ct;
    p.out_cap = 4u;
    p.tag = tag;
    p.tag_len = 16u;
    p.flags = 0x8000u;
    AEAD_CHECK_EQ_U64(aead_seal(&p), AEAD_ERR_INVALID_ARG);
    p.flags = 0u;
    p.mode = AEAD_MODE_CBC;
    AEAD_CHECK_EQ_U64(aead_seal(&p), AEAD_ERR_NOT_SUPPORTED);
    p.mode = AEAD_MODE_GCM;
    p.key = NULL;
    AEAD_CHECK_EQ_U64(aead_seal(&p), AEAD_ERR_NULL_PTR);
    p.key = &k;
    p.tag = NULL;
    AEAD_CHECK_EQ_U64(aead_seal(&p), AEAD_ERR_NULL_PTR);
    p.tag = tag;
    p.out_cap = 2u;
    AEAD_CHECK_EQ_U64(aead_seal(&p), AEAD_ERR_BUFFER_TOO_SMALL);
    p.out_cap = 4u;
    p.tag_len = 5u;
    AEAD_CHECK_EQ_U64(aead_seal(&p), AEAD_ERR_TAG_LEN);
    p.tag_len = 16u;
    p.nonce_len = 0u;
    AEAD_CHECK_EQ_U64(aead_seal(&p), AEAD_ERR_NONCE_LEN);

    /* VERIFY_ONLY: out may be NULL. */
    p.nonce_len = 12u;
    p.out = NULL;
    p.out_cap = 0u;
    p.flags = AEAD_FLAG_VERIFY_ONLY;
    p.in_len = sizeof(pt);
    AEAD_CHECK_EQ_U64(aead_seal(&p), AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_gcm_seal(&k, nonce, 12u, NULL, 0u, pt, sizeof(pt), ct,
                             sizeof(ct), tag, 16u) == AEAD_OK);
    p.in = ct;
    AEAD_CHECK(aead_open(&p) == AEAD_OK);
}
