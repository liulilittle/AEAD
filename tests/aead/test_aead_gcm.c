/*
 * test_aead_gcm.c -- AES-GCM / SM4-GCM correctness.
 *
 * Coverage:
 *   - every vector in tests/vectors/kat_gcm.h (seal and open),
 *   - the SM4-GCM vector in kat_sm4.h,
 *   - segmentation invariance: the same message pushed through update() in
 *     six different fragmentations must give the one-shot ciphertext and tag,
 *   - negative: tampered tag, tampered AAD, tampered ciphertext, wrong tag_len,
 *     wrong nonce_len, small out_cap, partial overlap, and the guarantee that
 *     a failed open leaves no plaintext,
 *   - J0 derivation for non-96-bit nonces (KAT cases 5/6/11/12/17/18),
 *   - empty plaintext and empty AAD.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_modes_internal.h"
#include "test_key_fixture.h"

#include "vectors/kat_gcm.h"
#include "vectors/kat_sm4.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define MAXB 512u

/*
 * Buffer for the fused-kernel test.  The 512-bit VAES backend fuses CTR and
 * GHASH in 1024-byte groups (16 AES registers x 4 lanes), so any test whose
 * largest message is 512 bytes never reaches that path -- which is exactly how
 * a corrupted fused kernel passed the whole suite.  These sizes straddle the
 * group boundary: below, exactly one group, one group plus a tail, and many.
 */
#define FUSED_MAX 16640u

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

/* ------------------------------------------------------------------ */
/* KAT                                                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_gcm_kat_seal_open)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_GCM_COUNT; i++) {
        const kat_gcm_t *v = &kat_gcm[i];
        uint8_t key[32];
        uint8_t nonce[64];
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
        aead_status st;

        klen = dec(v->key, key, sizeof(key));
        nlen = dec(v->iv, nonce, sizeof(nonce));
        alen = dec(v->aad, aad, sizeof(aad));
        plen = dec(v->pt, pt, sizeof(pt));
        clen = dec(v->ct, want_ct, sizeof(want_ct));
        tlen = dec(v->tag, want_tag, sizeof(want_tag));
        AEAD_CHECK(klen != (size_t)-1 && nlen != (size_t)-1
                   && alen != (size_t)-1 && plen != (size_t)-1
                   && clen != (size_t)-1 && tlen == (size_t)v->taglen);
        if (klen == (size_t)-1 || nlen == (size_t)-1) {
            continue;
        }
        AEAD_CHECK_EQ_U64(plen, clen);

        AEAD_CHECK(aead_test_key_set(&k, klen == 16u ? AEAD_CIPHER_AES_128
                                       : klen == 24u ? AEAD_CIPHER_AES_192
                                                     : AEAD_CIPHER_AES_256,
                                     key, klen) == AEAD_OK);

        memset(ct, 0xAA, sizeof(ct));
        st = aead_gcm_seal(&k, nonce, nlen, alen ? aad : NULL, alen,
                           plen ? pt : NULL, plen, ct, sizeof(ct), tag,
                           (size_t)v->taglen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(ct, want_ct, plen);
        AEAD_CHECK_EQ_MEM(tag, want_tag, (size_t)v->taglen);

        memset(back, 0x55, sizeof(back));
        st = aead_gcm_open(&k, nonce, nlen, alen ? aad : NULL, alen,
                           clen ? ct : NULL, clen, back, sizeof(back),
                           want_tag, (size_t)v->taglen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(back, pt, plen);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, KAT_GCM_COUNT);
}

AEAD_TEST(aead_sm4_gcm_kat)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_SM4_COUNT; i++) {
        const kat_sm4_t *v = &kat_sm4[i];
        uint8_t key[32];
        uint8_t nonce[64];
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
        aead_status st;

        if (strstr(v->extra, "SM4-GCM") == NULL) {
            continue;
        }
        klen = dec(v->key, key, sizeof(key));
        nlen = dec(v->iv, nonce, sizeof(nonce));
        alen = dec(v->aad, aad, sizeof(aad));
        plen = dec(v->pt, pt, sizeof(pt));
        clen = dec(v->ct, want_ct, sizeof(want_ct));
        tlen = dec(v->tag, want_tag, sizeof(want_tag));
        AEAD_CHECK(klen == 16u && nlen == 12u && tlen == 16u);
        AEAD_CHECK_EQ_U64(plen, clen);
        AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_SM4, key, klen) == AEAD_OK);

        st = aead_sm4_gcm_seal(&k, nonce, nlen, aad, alen, pt, plen, ct,
                               sizeof(ct), tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(ct, want_ct, plen);
        AEAD_CHECK_EQ_MEM(tag, want_tag, tlen);

        st = aead_sm4_gcm_open(&k, nonce, nlen, aad, alen, ct, clen, back,
                               sizeof(back), tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(back, pt, plen);

        /* The AES entry point must refuse an SM4 key rather than silently
         * treating it as AES. */
        AEAD_CHECK(aead_gcm_seal(&k, nonce, nlen, aad, alen, pt, plen, ct,
                                 sizeof(ct), tag, tlen) == AEAD_ERR_STATE);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 1);
}

/* ------------------------------------------------------------------ */
/* Segmentation invariance                                             */
/* ------------------------------------------------------------------ */

/* Fragmentation schedules.  A zero entry terminates the schedule. */
static const size_t frag_schedules[][16] = {
    { 1u, 0u },
    { 15u, 0u },
    { 16u, 0u },
    { 17u, 0u },
    { 1u, 2u, 3u, 5u, 7u, 11u, 13u, 0u },
    { 64u, 1u, 15u, 16u, 17u, 0u },
    { 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 0u }
};
#define FRAG_COUNT ((int)(sizeof(frag_schedules) / sizeof(frag_schedules[0])))

static aead_status stream_roundtrip(const aead_key *k,
                                    const uint8_t *nonce, size_t nlen,
                                    const uint8_t *aad, size_t alen,
                                    const uint8_t *pt, size_t plen,
                                    const size_t *sched,
                                    uint8_t *ct_out, uint8_t *tag_out,
                                    size_t tag_len)
{
    aead_gcm_stream s;
    uint8_t scratch[MAXB];
    size_t off = 0u;
    size_t out_len = 0u;
    size_t si = 0u;
    aead_status st;

    st = aead_gcm_stream_init(&s, k, nonce, nlen, alen, 1, plen, 1, tag_len);
    if (st != AEAD_OK) {
        return st;
    }
    if (alen != 0u) {
        st = aead_gcm_stream_aad(&s, aad, alen);
        if (st != AEAD_OK) {
            return st;
        }
    }
    while (off < plen) {
        size_t n = sched[si];

        if (n == 0u) {
            si = 0u;             /* restart the schedule */
            n = sched[si];
        }
        if (n > plen - off) {
            n = plen - off;
        }
        st = aead_gcm_stream_update(&s, pt + off, n, scratch, sizeof(scratch),
                                    &out_len);
        if (st != AEAD_OK) {
            return st;
        }
        /* GCM must emit exactly what it consumes. */
        if (out_len != n) {
            return AEAD_ERR_INTERNAL;
        }
        memcpy(ct_out + off, scratch, n);
        off += n;
        si++;
    }
    st = aead_gcm_stream_final_encrypt(&s, scratch, sizeof(scratch), &out_len,
                                       tag_out, tag_len);
    aead_gcm_stream_clear(&s);
    return st;
}

/*
 * Same round trip as stream_roundtrip(), but the AAD is delivered in pieces.
 *
 * gcm_update_aad() carries three branches: finish a buffered partial block,
 * hash whole blocks, then buffer the remainder.  Every caller in this suite
 * passes the AAD in one call, so only the middle branch is ever reached and
 * the continuation branch is dead in the test suite: with it disabled
 * (`if (0 && off != 0u)`) the whole file still reported 8/8 green -- measured,
 * round 714.  aad_sched must be a NUL-terminated schedule of piece sizes; a
 * piece may exceed what is left, in which case the tail is used.
 */
static aead_status stream_roundtrip_aad_fragments(const aead_key *k,
                                                  const uint8_t *nonce,
                                                  size_t nlen,
                                                  const uint8_t *aad,
                                                  size_t alen,
                                                  const size_t *aad_sched,
                                                  size_t nfrag,
                                                  const uint8_t *pt,
                                                  size_t plen,
                                                  uint8_t *ct_out,
                                                  size_t *ct_len,
                                                  uint8_t *tag_out,
                                                  size_t tag_len)
{
    aead_gcm_stream s;
    uint8_t scratch[MAXB];
    size_t out_len = 0u;
    size_t ai = 0u;
    size_t fed = 0u;
    aead_status st;

    st = aead_gcm_stream_init(&s, k, nonce, nlen, alen, 1, plen, 1, tag_len);
    if (st != AEAD_OK) {
        return st;
    }
    while (fed < alen) {
        size_t n = aad_sched[ai % nfrag];

        if (n > alen - fed) {
            n = alen - fed;
        }
        st = aead_gcm_stream_aad(&s, aad + fed, n);
        if (st != AEAD_OK) {
            aead_gcm_stream_clear(&s);
            return st;
        }
        fed += n;
        ai++;
    }
    st = aead_gcm_stream_update(&s, plen ? pt : NULL, plen, scratch,
                                sizeof(scratch), &out_len);
    if (st != AEAD_OK || out_len != plen) {
        aead_gcm_stream_clear(&s);
        return (st != AEAD_OK) ? st : AEAD_ERR_INTERNAL;
    }
    memcpy(ct_out, scratch, plen);
    *ct_len = out_len;
    st = aead_gcm_stream_final_encrypt(&s, scratch, sizeof(scratch), &out_len,
                                       tag_out, tag_len);
    aead_gcm_stream_clear(&s);
    return st;
}

AEAD_TEST(aead_gcm_segmentation_invariance)
{
    static const size_t lens[] = { 0u, 1u, 15u, 16u, 17u, 31u, 32u, 33u, 63u,
                                   64u, 65u, 100u, 127u, 128u, 129u, 200u, 256u };
    static const size_t aad_lens[] = { 0u, 1u, 15u, 16u, 17u, 32u, 33u };
    uint8_t key[16];
    uint8_t nonce[12];
    uint8_t aad[MAXB];
    uint8_t pt[MAXB];
    uint8_t one_ct[MAXB];
    uint8_t one_tag[16];
    uint8_t frag_ct[MAXB];
    uint8_t frag_tag[16];
    uint8_t back[MAXB];
    aead_key k;
    size_t li;
    size_t ai;
    int fi;
    int cases = 0;

    for (li = 0u; li < sizeof(key); li++) {
        key[li] = (uint8_t)(li * 7u + 3u);
    }
    for (li = 0u; li < sizeof(nonce); li++) {
        nonce[li] = (uint8_t)(0xA0u + li);
    }
    for (li = 0u; li < MAXB; li++) {
        aad[li] = (uint8_t)(li * 11u + 5u);
        pt[li] = (uint8_t)(li * 13u + 7u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
        for (ai = 0u; ai < sizeof(aad_lens) / sizeof(aad_lens[0]); ai++) {
            size_t plen = lens[li];
            size_t alen = aad_lens[ai];
            aead_status st;

            memset(one_ct, 0, sizeof(one_ct));
            st = aead_gcm_seal(&k, nonce, 12u, alen ? aad : NULL, alen,
                               plen ? pt : NULL, plen, one_ct, sizeof(one_ct),
                               one_tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK) {
                continue;
            }

            for (fi = 0; fi < FRAG_COUNT; fi++) {
                memset(frag_ct, 0, sizeof(frag_ct));
                memset(frag_tag, 0, sizeof(frag_tag));
                st = stream_roundtrip(&k, nonce, 12u, alen ? aad : NULL, alen,
                                      plen ? pt : NULL, plen,
                                      frag_schedules[fi], frag_ct, frag_tag,
                                      16u);
                AEAD_CHECK(st == AEAD_OK);
                AEAD_CHECK_EQ_MEM(frag_ct, one_ct, plen);
                AEAD_CHECK_EQ_MEM(frag_tag, one_tag, 16u);
                cases++;

                /* And the fragmented ciphertext must open in one shot. */
                memset(back, 0, sizeof(back));
                st = aead_gcm_open(&k, nonce, 12u, alen ? aad : NULL, alen,
                                   frag_ct, plen, back, sizeof(back), frag_tag,
                                   16u);
                AEAD_CHECK(st == AEAD_OK);
                AEAD_CHECK_EQ_MEM(back, pt, plen);
            }
        }
    }
    AEAD_CHECK(cases >= 800);
}

/*
 * AAD that arrives in pieces must hash exactly like AAD that arrives at once.
 *
 * The reference output is the one-shot seal of the same AAD, so this asserts
 * equivalence with the already-KAT-covered path rather than with a second
 * hand-written vector.  Piece sizes deliberately straddle the 16-byte block
 * boundary (1, 15, 16, 17, 31) and include a schedule that lands exactly on
 * the boundary, which is the case where the buffered continuation must buffer
 * rather than hash.
 */
AEAD_TEST(aead_gcm_aad_segmented)
{
    static const size_t aad_lens[] = { 1u, 15u, 16u, 17u, 31u, 32u, 33u, 64u, 65u };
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
    static uint8_t pt[37];
    uint8_t key[16];
    uint8_t nonce[12];
    uint8_t aad[80];
    uint8_t one_ct[37];
    uint8_t one_tag[16];
    uint8_t frag_ct[37];
    uint8_t frag_tag[16];
    aead_key k;
    size_t i;
    size_t li;
    size_t si;
    int cases = 0;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 9u + 1u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(0x30u + i);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i * 17u + 2u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 5u + 11u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (li = 0u; li < sizeof(aad_lens) / sizeof(aad_lens[0]); li++) {
        size_t alen = aad_lens[li];
        aead_status st;

        memset(one_ct, 0, sizeof(one_ct));
        memset(one_tag, 0, sizeof(one_tag));
        st = aead_gcm_seal(&k, nonce, 12u, aad, alen, pt, sizeof(pt), one_ct,
                           sizeof(one_ct), one_tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            continue;
        }

        for (si = 0u; si < sizeof(schedules) / sizeof(schedules[0]); si++) {
            size_t got_len = 0u;

            memset(frag_ct, 0, sizeof(frag_ct));
            memset(frag_tag, 0, sizeof(frag_tag));
            st = stream_roundtrip_aad_fragments(&k, nonce, 12u, aad, alen,
                                                schedules[si].sched,
                                                schedules[si].nfrag, pt,
                                                sizeof(pt), frag_ct, &got_len,
                                                frag_tag, 16u);
            AEAD_CHECK_MSG(st == AEAD_OK, schedules[si].name);
            AEAD_CHECK_EQ_U64(got_len, sizeof(pt));
            AEAD_CHECK_EQ_MEM(frag_ct, one_ct, sizeof(pt));
            AEAD_CHECK_EQ_MEM(frag_tag, one_tag, 16u);
            cases++;

            /* And the fragmented-AAD ciphertext must open against the same
             * one-shot AAD: the tag must be independent of the split. */
            {
                uint8_t back[37];

                memset(back, 0, sizeof(back));
                st = aead_gcm_open(&k, nonce, 12u, aad, alen, frag_ct,
                                   sizeof(pt), back, sizeof(back), frag_tag,
                                   16u);
                AEAD_CHECK(st == AEAD_OK);
                AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
            }
        }
    }
    AEAD_CHECK(cases >= 50);
}

/* Decrypt-side segmentation must also be invariant. */
AEAD_TEST(aead_gcm_segmentation_invariance_decrypt)
{
    static const size_t lens[] = { 1u, 15u, 16u, 17u, 64u, 65u, 129u };
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t aad[40];
    uint8_t pt[MAXB];
    uint8_t ct[MAXB];
    uint8_t tag[16];
    uint8_t frag_pt[MAXB];
    aead_key k;
    size_t li;
    int fi;

    for (li = 0u; li < sizeof(key); li++) {
        key[li] = (uint8_t)(0x30u + li);
    }
    for (li = 0u; li < sizeof(nonce); li++) {
        nonce[li] = (uint8_t)(0x10u + li);
    }
    for (li = 0u; li < sizeof(aad); li++) {
        aad[li] = (uint8_t)(0xC0u + li);
    }
    for (li = 0u; li < MAXB; li++) {
        pt[li] = (uint8_t)(li ^ 0x5Au);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_256, key, 32u) == AEAD_OK);

    for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
        size_t plen = lens[li];
        aead_status st;

        st = aead_gcm_seal(&k, nonce, 12u, aad, sizeof(aad), pt, plen, ct,
                           sizeof(ct), tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            continue;
        }

        for (fi = 0; fi < FRAG_COUNT; fi++) {
            aead_gcm_stream s;
            size_t off = 0u;
            size_t si = 0u;
            size_t out_len = 0u;

            memset(frag_pt, 0, sizeof(frag_pt));
            st = aead_gcm_stream_init_decrypt(&s, &k, nonce, 12u,
                                              sizeof(aad), 1, plen, 1, 16u);
            AEAD_CHECK(st == AEAD_OK);
            st = aead_gcm_stream_aad(&s, aad, sizeof(aad));
            AEAD_CHECK(st == AEAD_OK);
            while (off < plen) {
                size_t n = frag_schedules[fi][si];

                if (n == 0u) {
                    si = 0u;
                    n = frag_schedules[fi][si];
                }
                if (n > plen - off) {
                    n = plen - off;
                }
                st = aead_gcm_stream_update(&s, ct + off, n, frag_pt + off,
                                            MAXB - off, &out_len);
                AEAD_CHECK(st == AEAD_OK);
                AEAD_CHECK_EQ_U64(out_len, n);
                off += n;
                si++;
            }
            st = aead_gcm_stream_final_decrypt(&s, frag_pt + plen, 0u, &out_len,
                                               tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            AEAD_CHECK_EQ_MEM(frag_pt, pt, plen);
            aead_gcm_stream_clear(&s);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Negative tests                                                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_gcm_negative)
{
    uint8_t key[16];
    uint8_t nonce[12];
    uint8_t aad[20];
    uint8_t pt[64];
    uint8_t ct[64];
    uint8_t tag[16];
    uint8_t back[64];
    uint8_t bad[16];
    aead_key k;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 1u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x40u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x80u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 3u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    st = aead_gcm_seal(&k, nonce, 12u, aad, sizeof(aad), pt, sizeof(pt), ct,
                       sizeof(ct), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);

    /* Tampered tag. */
    memcpy(bad, tag, 16u);
    bad[0] ^= 0x01u;
    memset(back, 0xEE, sizeof(back));
    st = aead_gcm_open(&k, nonce, 12u, aad, sizeof(aad), ct, sizeof(ct), back,
                       sizeof(back), bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0u);      /* whole out_cap zeroised */
    }

    /* Tampered AAD. */
    {
        uint8_t bad_aad[20];

        memcpy(bad_aad, aad, sizeof(aad));
        bad_aad[7] ^= 0x80u;
        st = aead_gcm_open(&k, nonce, 12u, bad_aad, sizeof(bad_aad), ct,
                           sizeof(ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }

    /* Tampered ciphertext. */
    {
        uint8_t bad_ct[64];

        memcpy(bad_ct, ct, sizeof(ct));
        bad_ct[sizeof(ct) - 1u] ^= 0x01u;
        st = aead_gcm_open(&k, nonce, 12u, aad, sizeof(aad), bad_ct,
                           sizeof(bad_ct), back, sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }

    /* Wrong tag length: 5, 6, 7, 9, 10, 11 are structurally invalid. */
    AEAD_CHECK_EQ_U64(aead_gcm_seal(&k, nonce, 12u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 5u),
                      AEAD_ERR_TAG_LEN);
    AEAD_CHECK_EQ_U64(aead_gcm_seal(&k, nonce, 12u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 7u),
                      AEAD_ERR_TAG_LEN);
    AEAD_CHECK_EQ_U64(aead_gcm_seal(&k, nonce, 12u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 0u),
                      AEAD_ERR_TAG_LEN);
    AEAD_CHECK_EQ_U64(aead_gcm_seal(&k, nonce, 12u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 17u),
                      AEAD_ERR_TAG_LEN);
    /* Every valid length must work and round-trip. */
    {
        static const size_t ok_tags[] = { 4u, 8u, 12u, 13u, 14u, 15u, 16u };
        size_t t;

        for (t = 0u; t < sizeof(ok_tags) / sizeof(ok_tags[0]); t++) {
            uint8_t t16[16];

            memset(t16, 0, sizeof(t16));
            st = aead_gcm_seal(&k, nonce, 12u, aad, sizeof(aad), pt, sizeof(pt),
                               back, sizeof(back), t16, ok_tags[t]);
            AEAD_CHECK(st == AEAD_OK);
            st = aead_gcm_open(&k, nonce, 12u, aad, sizeof(aad), back,
                               sizeof(pt), back, sizeof(back), t16,
                               ok_tags[t]);
            AEAD_CHECK(st == AEAD_OK);
        }
    }

    /* Wrong nonce lengths. */
    AEAD_CHECK_EQ_U64(aead_gcm_seal(&k, nonce, 0u, NULL, 0u, pt, 1u, back,
                                    sizeof(back), tag, 16u),
                      AEAD_ERR_NONCE_LEN);

    /* out_cap too small: nothing written. */
    memset(back, 0x77, sizeof(back));
    st = aead_gcm_seal(&k, nonce, 12u, aad, sizeof(aad), pt, sizeof(pt), back,
                       sizeof(pt) - 1u, tag, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_BUFFER_TOO_SMALL);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0x77u);
    }

    /* NULL out on decrypt with input is allowed: VERIFY_ONLY semantics. */
    st = aead_gcm_open(&k, nonce, 12u, aad, sizeof(aad), ct, sizeof(ct), NULL,
                       0u, tag, 16u);
    AEAD_CHECK(st == AEAD_OK);

    /* Verify-only with a bad tag must fail. */
    memcpy(bad, tag, 16u);
    bad[15] ^= 0x80u;
    st = aead_gcm_open(&k, nonce, 12u, aad, sizeof(aad), ct, sizeof(ct), NULL,
                       0u, bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);

    /* Seal still requires an output buffer: VERIFY_ONLY is decrypt-only. */
    AEAD_CHECK_EQ_U64(aead_gcm_seal(&k, nonce, 12u, aad, sizeof(aad), pt,
                                    sizeof(pt), NULL, 0u, tag, 16u),
                      AEAD_ERR_NULL_PTR);

    /* Partial overlap must be rejected before any write. */
    {
        uint8_t buf[128];

        memset(buf, 0, sizeof(buf));
        memcpy(buf, pt, sizeof(pt));
        st = aead_gcm_seal(&k, nonce, 12u, NULL, 0u, buf, 32u, buf + 8, 64u,
                           tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_OVERLAP);
    }

    /* Exact in-place must work and match. */
    {
        uint8_t buf[64];
        uint8_t tag2[16];

        memcpy(buf, pt, sizeof(pt));
        st = aead_gcm_seal(&k, nonce, 12u, aad, sizeof(aad), buf, sizeof(buf),
                           buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, ct, sizeof(ct));
        AEAD_CHECK_EQ_MEM(tag2, tag, 16u);
        st = aead_gcm_open(&k, nonce, 12u, aad, sizeof(aad), buf, sizeof(buf),
                           buf, sizeof(buf), tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, pt, sizeof(pt));
    }

    /* Invalid key context. */
    {
        aead_key zeroed;

        memset(&zeroed, 0, sizeof(zeroed));
        AEAD_CHECK_EQ_U64(aead_gcm_seal(&zeroed, nonce, 12u, NULL, 0u, pt, 1u,
                                        back, sizeof(back), tag, 16u),
                          AEAD_ERR_CTX_CORRUPT);
    }
}

/* ------------------------------------------------------------------ */
/* Stream state machine                                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_gcm_stream_state_rules)
{
    uint8_t key[16];
    uint8_t nonce[12];
    uint8_t aad[8];
    uint8_t pt[32];
    uint8_t out[64];
    uint8_t tag[16];
    aead_gcm_stream s;
    aead_key k;
    size_t out_len = 0u;
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 9u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = 0u;
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)i;
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 5u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    st = aead_gcm_stream_init(&s, &k, nonce, 12u, 0u, 0, 0u, 0, 16u);
    AEAD_CHECK(st == AEAD_OK);

    /* update(len == 0) is a pure no-op and must not leave the AAD phase. */
    st = aead_gcm_stream_update(&s, NULL, 0u, NULL, 0u, &out_len);
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK_EQ_U64(out_len, 0u);
    st = aead_gcm_stream_aad(&s, aad, sizeof(aad));
    AEAD_CHECK(st == AEAD_OK);

    /* out_cap < len: BUFFER_TOO_SMALL and nothing written. */
    memset(out, 0x33, sizeof(out));
    st = aead_gcm_stream_update(&s, pt, 16u, out, 15u, &out_len);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(out[0] == 0x33u);

    /* After data, AAD is out of order. */
    st = aead_gcm_stream_update(&s, pt, 16u, out, sizeof(out), &out_len);
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK_EQ_U64(out_len, 16u);
    st = aead_gcm_stream_aad(&s, aad, sizeof(aad));
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_STATE);

    /* final twice is STATE. */
    st = aead_gcm_stream_final_encrypt(&s, out, sizeof(out), &out_len, tag, 16u);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_gcm_stream_final_encrypt(&s, out, sizeof(out), &out_len, tag, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_STATE);
    st = aead_gcm_stream_update(&s, pt, 1u, out, sizeof(out), &out_len);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_STATE);

    /* A cleared context is rejected. */
    aead_gcm_stream_clear(&s);
    st = aead_gcm_stream_update(&s, pt, 1u, out, sizeof(out), &out_len);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_CTX_CORRUPT);

    /* The tag length announced at init must be the one used at final. */
    st = aead_gcm_stream_init(&s, &k, nonce, 12u, 0u, 0, 0u, 0, 12u);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_gcm_stream_final_encrypt(&s, out, sizeof(out), &out_len, tag, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_TAG_LEN);
    aead_gcm_stream_clear(&s);
}

/* J0 for a non-96-bit nonce must equal GHASH-derived J0, which the KAT cases
 * with 8- and 60-byte nonces already exercise.  This test pins the specific
 * property that a 12-byte nonce and an 8-byte nonce of the same prefix give
 * DIFFERENT ciphertext (i.e. the fast path is not used for 8 bytes). */
AEAD_TEST(aead_gcm_nonce_paths_differ)
{
    uint8_t key[16];
    uint8_t n12[12];
    uint8_t n8[8];
    uint8_t pt[16];
    uint8_t c1[16];
    uint8_t c2[16];
    uint8_t t1[16];
    uint8_t t2[16];
    aead_key k;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)i;
        pt[i] = (uint8_t)(0xF0u + i);
        if (i < 12u) {
            n12[i] = (uint8_t)(0x20u + i);
        }
        if (i < 8u) {
            n8[i] = (uint8_t)(0x20u + i);
        }
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);
    AEAD_CHECK(aead_gcm_seal(&k, n12, 12u, NULL, 0u, pt, 16u, c1, 16u, t1,
                             16u) == AEAD_OK);
    AEAD_CHECK(aead_gcm_seal(&k, n8, 8u, NULL, 0u, pt, 16u, c2, 16u, t2,
                             16u) == AEAD_OK);
    AEAD_CHECK(memcmp(c1, c2, 16u) != 0);
    AEAD_CHECK(memcmp(t1, t2, 16u) != 0);
}

/* ------------------------------------------------------------------ */
/* Fused bulk path                                                     */
/* ------------------------------------------------------------------ */

/*
 * The 512-bit VAES backend fuses CTR and GHASH over 1024-byte groups.  Before
 * this test existed every message in this file was <= 512 bytes, so the fused
 * kernel was never entered and a deliberate one-block counter error in it
 * passed the entire suite (see discover D-2026-10-22-65).
 *
 * Every size here is checked against the portable path byte for byte, in both
 * directions, in place and out of place, with a tail to exercise the handoff
 * between the fused loop and the separate kernels.  The test forces each
 * available backend in turn so the fused path and the two-pass path are both
 * covered on the same inputs.
 */
/*
 * The declared-length ceiling enforced by *_stream_init.
 *
 * aead_gcm.c:195/aad and :198/msg reject a *declared* length above
 * AEAD_GCM_MAX_BYTES with LENGTH_LIMIT before any state is written.  No test
 * ever passed an over-limit length, so both branches were dead in the suite
 * (process W719: disabling either left all 9 tests green).  The declared
 * length is a parameter, so the check is reachable without allocating 64 GiB.
 *
 * Contract pinned here:
 *   - the boundary is inclusive: exactly MAX_BYTES is accepted,
 *   - MAX_BYTES + 1 is LENGTH_LIMIT, on both the AAD and the message axis,
 *   - the same holds for the decrypt direction (same constructor),
 *   - a10_known == 0 means "unknown": the declared value must be ignored,
 *     even when it is absurd.
 */
AEAD_TEST(aead_gcm_declared_length_limit)
{
    uint8_t key[16];
    uint8_t nonce[12];
    aead_key k;
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 0x21u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x31u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

#if SIZE_MAX > 0xFFFFFFFFu
    {
        /* Declared inside the guard: on a 32-bit size_t the whole block is
         * compiled out and an outer declaration would be unused (-Werror). */
        aead_gcm_stream s;
        const size_t lim = (size_t)AEAD_GCM_MAX_BYTES;

        /* Exactly at the limit is legal on every axis ... */
        AEAD_CHECK_EQ_U64(aead_gcm_stream_init(&s, &k, nonce, sizeof(nonce),
                                               lim, 1, 0u, 1, 16u), AEAD_OK);
        aead_gcm_stream_clear(&s);
        AEAD_CHECK_EQ_U64(aead_gcm_stream_init(&s, &k, nonce, sizeof(nonce),
                                               0u, 1, lim, 1, 16u), AEAD_OK);
        aead_gcm_stream_clear(&s);
        /* ... and in the decrypt direction, which shares gcm_init. */
        AEAD_CHECK_EQ_U64(aead_gcm_stream_init_decrypt(&s, &k, nonce,
                                                       sizeof(nonce), lim, 1,
                                                       0u, 1, 16u), AEAD_OK);
        aead_gcm_stream_clear(&s);

        /* One byte past it is an error, not a silent wrap. */
        AEAD_CHECK_EQ_U64(aead_gcm_stream_init(&s, &k, nonce, sizeof(nonce),
                                               lim + 1u, 1, 0u, 1, 16u),
                          AEAD_ERR_LENGTH_LIMIT);
        AEAD_CHECK_EQ_U64(aead_gcm_stream_init(&s, &k, nonce, sizeof(nonce),
                                               0u, 1, lim + 1u, 1, 16u),
                          AEAD_ERR_LENGTH_LIMIT);
        AEAD_CHECK_EQ_U64(aead_gcm_stream_init_decrypt(&s, &k, nonce,
                                                       sizeof(nonce), 0u, 1,
                                                       lim + 1u, 1, 16u),
                          AEAD_ERR_LENGTH_LIMIT);

        /* `known == 0` must suppress the check entirely: an unknown declared
         * length of SIZE_MAX is still accepted, the ceiling is applied to the
         * bytes actually fed instead. */
        AEAD_CHECK_EQ_U64(aead_gcm_stream_init(&s, &k, nonce, sizeof(nonce),
                                               SIZE_MAX, 0, SIZE_MAX, 0, 16u),
                          AEAD_OK);
        aead_gcm_stream_clear(&s);
    }
#endif
}

AEAD_TEST(aead_gcm_fused_bulk_path)
{
    /* 1024 = one fused group; 1025 = group + 1-byte tail; 2048 = two groups;
     * 4096, 8192 and 16384 are the sizes a TLS record actually uses. */
    static const size_t lens[] = { 1024u, 1025u, 1039u, 2048u, 2049u,
                                   4096u, 8192u, 16383u, 16384u, 16640u };
    static uint8_t pt[FUSED_MAX];
    static uint8_t want_ct[FUSED_MAX];
    static uint8_t got_ct[FUSED_MAX];
    static uint8_t back[FUSED_MAX];
    uint8_t key[16];
    uint8_t nonce[12];
    uint8_t aad[32];
    uint8_t want_tag[16];
    uint8_t got_tag[16];
    aead_key k;
    size_t li;
    int b;
    int usable = 0;

    for (li = 0u; li < sizeof(key); li++) {
        key[li] = (uint8_t)(li * 9u + 1u);
    }
    for (li = 0u; li < sizeof(nonce); li++) {
        nonce[li] = (uint8_t)(0x30u + li);
    }
    for (li = 0u; li < sizeof(aad); li++) {
        aad[li] = (uint8_t)(li * 3u + 2u);
    }
    for (li = 0u; li < FUSED_MAX; li++) {
        pt[li] = (uint8_t)(li * 17u + 9u);
    }

    /* Portable reference.  NOTE: aead_test_key_set() pins the key to
     * AEAD_BACKEND_SOFT, so it can never exercise an accelerated backend.
     * Use aead_key_init() instead: it latches the backend that
     * aead_backend_force() selected, which is the whole point of this test. */
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_SOFT) == AEAD_OK);
    AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
        size_t n = lens[li];

        AEAD_CHECK(aead_gcm_seal(&k, nonce, 12u, aad, sizeof(aad), pt, n,
                                 want_ct, sizeof(want_ct), want_tag,
                                 16u) == AEAD_OK);

        /* Re-run the same message on every usable backend and compare. */
        for (b = 0; b < (int)AEAD_BACKEND_COUNT; b++) {
            aead_backend be = (aead_backend)b;
            aead_status st;

            if (aead_backend_compiled(be) == 0
                || aead_backend_available(be) == 0) {
                continue;
            }
            if (aead_backend_force(be) != AEAD_OK) {
                continue;
            }
            usable++;
            AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_AES_128, key,
                                     16u) == AEAD_OK);
            memset(got_ct, 0, sizeof(got_ct));
            st = aead_gcm_seal(&k, nonce, 12u, aad, sizeof(aad), pt, n, got_ct,
                               sizeof(got_ct), got_tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            AEAD_CHECK_EQ_MEM(got_ct, want_ct, n);
            AEAD_CHECK_EQ_MEM(got_tag, want_tag, 16u);

            /* Round trip. */
            st = aead_gcm_open(&k, nonce, 12u, aad, sizeof(aad), got_ct, n,
                               back, sizeof(back), got_tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, pt, n);

            /* In place: seal overwrites the plaintext, open restores it. */
            memcpy(back, pt, n);
            st = aead_gcm_seal(&k, nonce, 12u, aad, sizeof(aad), back, n, back,
                               sizeof(back), got_tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, want_ct, n);
            st = aead_gcm_open(&k, nonce, 12u, aad, sizeof(aad), back, n, back,
                               sizeof(back), got_tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, pt, n);

            /* One flipped ciphertext byte must be rejected. */
            memcpy(got_ct, want_ct, n);
            got_ct[n / 2u] ^= 0x01u;
            st = aead_gcm_open(&k, nonce, 12u, aad, sizeof(aad), got_ct, n,
                               back, sizeof(back), want_tag, 16u);
            AEAD_CHECK(st == AEAD_ERR_AUTH_FAILED);
        }
    }
    AEAD_CHECK(usable > 0);
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
}
