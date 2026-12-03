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

/*
 * AAD that arrives in pieces must hash exactly like AAD that arrives at once.
 *
 * aead_ocb_segmentation_invariance varies the *message* fragmentation over
 * 0/1/15/16/17/32/33-byte AAD lengths, but every one of those calls delivers
 * the AAD in a single aead_ocb_stream_aad().  gcm_aad() carries a
 * "carry-in from the previous call" path (the `16u - s->buflen` fill loop),
 * and on OCB that path was entirely unverified: zeroing `s->buflen` at function
 * entry -- which breaks any AAD split across calls, and nothing else -- left
 * all five tests in this file green (measured, round 715).
 *
 * Pieces are chosen to straddle the 16-byte block boundary and to land exactly
 * on it.  The reference is the one-shot aead_ocb_seal() of the same AAD, which
 * is already pinned by the RFC 7253 vectors above, so this asserts equivalence
 * with a KAT-covered path rather than with a second hand-written vector.
 */
/*
 * The output-capacity check on the final call, and the "failed final is
 * retryable" invariant it enables.
 *
 * aead_ocb_stream_final_encrypt() can emit more than the caller reserved: OCB
 * holds back up to 15 bytes from update() because it cannot tell whether more
 * message follows, so final() has to flush both those held bytes and the
 * trailing partial block.  The check is
 *
 *     total = pendlen + buflen;
 *     if (out_cap < total) return AEAD_ERR_BUFFER_TOO_SMALL;   // nothing written
 *
 * and nothing reached it: all three existing final() calls in this file pass
 * the full remaining buffer, and the generic aead_seal() path rejects short
 * buffers before ever getting here.  Measured (round 718): writing the held
 * bytes before returning the error left every AEAD suite green, so "the error
 * path does not touch the output" and "the error path leaves the context
 * usable" were both unverified.
 *
 * This test drives both: each capacity from 0 up to the exact requirement must
 * fail with BUFFER_TOO_SMALL and leave the caller's buffer untouched, and then
 * the very same context must still succeed with a sufficient buffer and
 * produce the one-shot ciphertext.
 */
AEAD_TEST(aead_ocb_final_out_cap_boundary)
{
    static const size_t plens[] = { 17u, 31u, 32u, 33u, 48u };
    static const size_t aad_lens[] = { 0u, 5u, 16u, 17u };
    uint8_t key[16];
    uint8_t nonce[15];
    static uint8_t aad[24];
    static uint8_t pt[48];
    uint8_t one_ct[48];
    uint8_t one_tag[16];
    uint8_t got[48];
    uint8_t tag[16];
    aead_key k;
    size_t li;
    size_t ai;
    unsigned i;
    int cases = 0;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 5u + 0x6Bu);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 9u + 0x1Du);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i * 21u + 0x53u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 11u + 0x07u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (li = 0u; li < sizeof(plens) / sizeof(plens[0]); li++) {
        size_t plen = plens[li];

        for (ai = 0u; ai < sizeof(aad_lens) / sizeof(aad_lens[0]); ai++) {
            size_t alen = aad_lens[ai];
            aead_ocb_stream s2;
            size_t out_len = 0u;
            size_t written = 0u;
            size_t need;
            size_t cap;
            aead_status st;

            /* One-shot reference for this (plen, alen). */
            memset(one_ct, 0, sizeof(one_ct));
            memset(one_tag, 0, sizeof(one_tag));
            st = aead_ocb_seal(&k, nonce, sizeof(nonce), alen ? aad : NULL,
                               alen, pt, plen, one_ct, sizeof(one_ct), one_tag,
                               16u);
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK) {
                continue;
            }

            /* How many bytes final() owes: drive one context, feeding the
             * message in a shape that makes update() hold bytes back, and
             * record what final() emits. */
            st = aead_ocb_stream_init(&s2, &k, nonce, sizeof(nonce), alen, 1,
                                      plen, 1, 16u);
            AEAD_CHECK(st == AEAD_OK);
            if (alen != 0u) {
                AEAD_CHECK(aead_ocb_stream_aad(&s2, aad, alen) == AEAD_OK);
            }
            AEAD_CHECK(aead_ocb_stream_update(&s2, pt, plen, got,
                                              sizeof(got), &out_len) == AEAD_OK);
            written = out_len;
            memset(tag, 0, sizeof(tag));
            st = aead_ocb_stream_final_encrypt(&s2, got + written,
                                               sizeof(got) - written, &out_len,
                                               tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            need = out_len;
            aead_ocb_stream_clear(&s2);
            AEAD_CHECK_EQ_MEM(got, one_ct, plen);
            AEAD_CHECK_EQ_MEM(tag, one_tag, 16u);

            /* Every capacity strictly below `need` must fail and write
             * nothing; the context must then still finish with `need`. */
            for (cap = 0u; cap < need; cap++) {
                size_t k2;

                st = aead_ocb_stream_init(&s2, &k, nonce, sizeof(nonce), alen,
                                          1, plen, 1, 16u);
                AEAD_CHECK(st == AEAD_OK);
                if (st != AEAD_OK) {
                    break;
                }
                if (alen != 0u) {
                    AEAD_CHECK(aead_ocb_stream_aad(&s2, aad, alen) == AEAD_OK);
                }
                AEAD_CHECK(aead_ocb_stream_update(&s2, pt, plen, got,
                                                  sizeof(got), &out_len)
                           == AEAD_OK);
                written = out_len;
                memset(got + written, 0x5C, need + 1u);
                memset(tag, 0, sizeof(tag));
                st = aead_ocb_stream_final_encrypt(&s2, got + written, cap,
                                                   &out_len, tag, 16u);
                AEAD_CHECK_EQ_U64(st, AEAD_ERR_BUFFER_TOO_SMALL);
                for (k2 = 0u; k2 < need + 1u; k2++) {
                    AEAD_CHECK(got[written + k2] == 0x5Cu);
                }
                AEAD_CHECK_EQ_MEM(tag, (const uint8_t *)"\0\0\0\0\0\0\0\0"
                                  "\0\0\0\0\0\0\0\0", 16u);

                /* The same context must finish once given room. */
                st = aead_ocb_stream_final_encrypt(&s2, got + written, need,
                                                   &out_len, tag, 16u);
                AEAD_CHECK_MSG(st == AEAD_OK,
                               "a failed final() must leave the context usable");
                if (st == AEAD_OK) {
                    AEAD_CHECK_EQ_U64(out_len, need);
                    written += out_len;
                    AEAD_CHECK_EQ_MEM(got, one_ct, plen);
                    AEAD_CHECK_EQ_MEM(tag, one_tag, 16u);
                }
                aead_ocb_stream_clear(&s2);
            }
            cases++;
        }
    }
    AEAD_CHECK(cases >= 15);
}

AEAD_TEST(aead_ocb_aad_segmented)
{
    static const size_t aad_lens[] = { 1u, 15u, 16u, 17u, 31u, 32u, 33u, 48u, 64u, 65u };
    static const size_t sched_a[] = { 1u };
    static const size_t sched_b[] = { 15u };
    static const size_t sched_c[] = { 16u };
    static const size_t sched_d[] = { 17u };
    static const size_t sched_e[] = { 1u, 15u };
    static const size_t sched_f[] = { 7u, 9u, 3u, 13u };
    static const struct {
        const size_t *sched;
        size_t nfrag;
        const char *name;
    } schedules[] = {
        { sched_a, 1u, "1-byte pieces" },
        { sched_b, 1u, "15-byte pieces" },
        { sched_c, 1u, "16-byte pieces" },
        { sched_d, 1u, "17-byte pieces" },
        { sched_e, 2u, "1 then 15" },
        { sched_f, 4u, "7/9/3/13" }
    };
    static const size_t tag_lens[] = { 16u, 12u };
    static uint8_t pt[53];
    uint8_t key[16];
    uint8_t nonce[15];
    uint8_t aad[80];
    uint8_t one_ct[53];
    uint8_t one_tag[16];
    uint8_t frag_ct[53];
    uint8_t frag_tag[16];
    aead_key k;
    size_t i;
    size_t li;
    size_t si;
    size_t ti;
    int cases = 0;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 11u + 0x5Au);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 3u + 0x2Bu);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i * 19u + 0x71u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 7u + 0x13u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (li = 0u; li < sizeof(aad_lens) / sizeof(aad_lens[0]); li++) {
        size_t alen = aad_lens[li];

        for (ti = 0u; ti < sizeof(tag_lens) / sizeof(tag_lens[0]); ti++) {
            size_t tlen = tag_lens[ti];
            aead_status st;

            memset(one_ct, 0, sizeof(one_ct));
            memset(one_tag, 0, sizeof(one_tag));
            st = aead_ocb_seal(&k, nonce, sizeof(nonce), aad, alen, pt,
                               sizeof(pt), one_ct, sizeof(one_ct), one_tag,
                               tlen);
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK) {
                continue;
            }

            for (si = 0u; si < sizeof(schedules) / sizeof(schedules[0]); si++) {
                aead_ocb_stream s2;
                uint8_t back[53];
                size_t fed = 0u;
                size_t ai = 0u;
                size_t out_len = 0u;
                size_t written = 0u;

                memset(frag_ct, 0, sizeof(frag_ct));
                memset(frag_tag, 0, sizeof(frag_tag));
                st = aead_ocb_stream_init(&s2, &k, nonce, sizeof(nonce), alen,
                                          1, sizeof(pt), 1, tlen);
                AEAD_CHECK(st == AEAD_OK);
                while (fed < alen) {
                    size_t n = schedules[si].sched[ai % schedules[si].nfrag];

                    if (n > alen - fed) {
                        n = alen - fed;
                    }
                    st = aead_ocb_stream_aad(&s2, aad + fed, n);
                    AEAD_CHECK_MSG(st == AEAD_OK, schedules[si].name);
                    if (st != AEAD_OK) {
                        break;
                    }
                    fed += n;
                    ai++;
                }
                if (st == AEAD_OK) {
                    st = aead_ocb_stream_update(&s2, pt, sizeof(pt), frag_ct,
                                                sizeof(frag_ct), &out_len);
                    AEAD_CHECK(st == AEAD_OK);
                    written += out_len;
                    st = aead_ocb_stream_final_encrypt(&s2, frag_ct + written,
                                                       sizeof(frag_ct) - written,
                                                       &out_len, frag_tag, tlen);
                    AEAD_CHECK(st == AEAD_OK);
                    written += out_len;
                    AEAD_CHECK_EQ_U64(written, sizeof(pt));
                    AEAD_CHECK_EQ_MEM(frag_ct, one_ct, sizeof(pt));
                    AEAD_CHECK_EQ_MEM(frag_tag, one_tag, tlen);
                }
                aead_ocb_stream_clear(&s2);

                /* The tag must not depend on how the AAD was split, so the
                 * fragmented-AAD ciphertext opens against the one-shot AAD. */
                memset(back, 0, sizeof(back));
                st = aead_ocb_open(&k, nonce, sizeof(nonce), aad, alen, frag_ct,
                                   sizeof(pt), back, sizeof(back), frag_tag,
                                   tlen);
                AEAD_CHECK(st == AEAD_OK);
                AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
                cases++;
            }
        }
    }
    AEAD_CHECK(cases >= 100);
}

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
