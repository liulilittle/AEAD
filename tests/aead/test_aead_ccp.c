/*
 * test_aead_ccp.c -- ChaCha20-Poly1305 and XChaCha20-Poly1305 (RFC 8439 and
 * draft-irtf-cfrg-xchacha).
 *
 * Coverage:
 *   - the RFC 8439 2.8.2 AEAD vector and the draft XChaCha20-Poly1305 vector,
 *   - segmentation invariance in both directions,
 *   - the little-endian length block, pinned by a direct comparison against
 *     an independent one-shot Poly1305 over AAD || pad || C || pad || lengths,
 *   - negative: tampered tag/AAD/ciphertext, wrong nonce lengths, wrong tag
 *     length, out_cap, overlap, verify-only.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_modes_internal.h"

#include "vectors/kat_chacha.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Large enough to reach the vector kernels (1024-byte ChaCha20
 * iteration, 512-byte Poly1305 group granularity). */
#define MAXB 8192u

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

AEAD_TEST(aead_ccp_kat)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_CHACHA_COUNT; i++) {
        const kat_chacha_t *v = &kat_chacha[i];
        uint8_t key[32];
        uint8_t nonce[32];
        uint8_t aad[MAXB];
        uint8_t pt[MAXB];
        uint8_t want_ct[MAXB];
        uint8_t want_tag[16];
        uint8_t ct[MAXB];
        uint8_t tag[16];
        uint8_t back[MAXB];
        size_t nlen;
        size_t alen;
        size_t plen;
        size_t clen;
        size_t tlen;
        aead_status st;

        if (strstr(v->extra, "Poly1305") == NULL
            && strstr(v->extra, "ChaCha20-Poly1305") == NULL) {
            continue;
        }
        if (v->taglen == 0) {
            continue;               /* raw Poly1305 / keystream vectors */
        }
        AEAD_CHECK(dec(v->key, key, sizeof(key)) == 32u);
        nlen = dec(v->iv, nonce, sizeof(nonce));
        alen = dec(v->aad, aad, sizeof(aad));
        plen = dec(v->pt, pt, sizeof(pt));
        clen = dec(v->ct, want_ct, sizeof(want_ct));
        tlen = dec(v->tag, want_tag, sizeof(want_tag));
        AEAD_CHECK_EQ_U64(plen, clen);
        AEAD_CHECK(tlen == 16u);

        memset(ct, 0, sizeof(ct));
        st = aead_chacha20_poly1305_seal(key, nonce, nlen,
                                        alen ? aad : NULL, alen,
                                        plen ? pt : NULL, plen, ct, sizeof(ct),
                                        tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(ct, want_ct, plen);
        AEAD_CHECK_EQ_MEM(tag, want_tag, tlen);

        st = aead_chacha20_poly1305_open(key, nonce, nlen,
                                        alen ? aad : NULL, alen,
                                        clen ? ct : NULL, clen, back,
                                        sizeof(back), want_tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(back, pt, plen);
        checked++;
    }
    /* RFC 8439 2.8.2 and the draft XChaCha20 A.3.1 vector. */
    AEAD_CHECK_EQ_U64(checked, 2);
}

/*
 * The Poly1305 length block must be little-endian.  Recompute the tag with the
 * one-shot Poly1305 over AAD || pad16 || C || pad16 || len(AAD) || len(C),
 * both lengths as 64-bit little-endian, and require an exact match.  If the
 * encoder were big-endian this check fails while the KATs above would also
 * fail, so the pair pins the convention from two directions.
 */
AEAD_TEST(aead_ccp_little_endian_length_block)
{
    static const size_t aad_lens[] = { 0u, 1u, 15u, 16u, 17u, 33u };
    static const size_t pt_lens[] = { 0u, 1u, 15u, 16u, 17u, 31u, 32u, 33u };
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t aad[64];
    uint8_t pt[64];
    uint8_t ct[64];
    uint8_t tag[16];
    uint8_t mac_input[256];
    uint8_t poly_key[64];
    uint8_t want[16];
    size_t ai;
    size_t pi;
    unsigned i;
    int cases = 0;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x70u + i);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(0x30u + i);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i * 5u + 1u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 9u + 3u);
    }

    for (ai = 0u; ai < sizeof(aad_lens) / sizeof(aad_lens[0]); ai++) {
        for (pi = 0u; pi < sizeof(pt_lens) / sizeof(pt_lens[0]); pi++) {
            size_t alen = aad_lens[ai];
            size_t plen = pt_lens[pi];
            size_t off = 0u;
            aead_status st;

            st = aead_chacha20_poly1305_seal(key, nonce, 12u,
                                            alen ? aad : NULL, alen,
                                            plen ? pt : NULL, plen, ct,
                                            sizeof(ct), tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK) {
                continue;
            }

            memcpy(mac_input, aad, alen);
            off = alen;
            while (off % 16u != 0u) {
                mac_input[off++] = 0u;
            }
            memcpy(mac_input + off, ct, plen);
            off += plen;
            while (off % 16u != 0u) {
                mac_input[off++] = 0u;
            }
            aead_store_le64(mac_input + off, (uint64_t)alen);
            off += 8u;
            aead_store_le64(mac_input + off, (uint64_t)plen);
            off += 8u;

            aead_chacha20_block_ietf(poly_key, key, nonce, 0u);
            aead_poly1305_soft(want, poly_key, mac_input, off);
            AEAD_CHECK_EQ_MEM(tag, want, 16u);

            /* And the big-endian variant must NOT match, which proves the
             * check above is sensitive to the encoding. */
            {
                uint8_t be[16];
                uint8_t bad[256];

                memcpy(bad, mac_input, off);
                aead_store_be64(bad + off - 16, (uint64_t)alen);
                aead_store_be64(bad + off - 8, (uint64_t)plen);
                aead_poly1305_soft(be, poly_key, bad, off);
                if (alen != 0u || plen != 0u) {
                    AEAD_CHECK(memcmp(be, want, 16u) != 0);
                }
            }
            cases++;
        }
    }
    AEAD_CHECK(cases >= 40);
}

/* ------------------------------------------------------------------ */
/* Segmentation                                                        */
/* ------------------------------------------------------------------ */

static const size_t frag_schedules[][16] = {
    { 1u, 0u },
    { 15u, 0u },
    { 16u, 0u },
    { 17u, 0u },
    { 63u, 1u, 0u },
    { 64u, 1u, 15u, 16u, 17u, 0u },
    { 1u, 2u, 3u, 5u, 7u, 11u, 13u, 0u },
    /* Fragments that cross the vector kernels' internal thresholds: the
     * AVX-512 ChaCha20 kernel takes 1024 bytes per iteration and the IFMA
     * Poly1305 kernel needs 512-byte multiples, so a schedule made only of
     * small pieces would never exercise either. */
    { 1024u, 0u },
    { 1025u, 7u, 64u, 65u, 0u },
    { 65u, 1024u, 1u, 511u, 0u }
};
#define FRAG_COUNT ((int)(sizeof(frag_schedules) / sizeof(frag_schedules[0])))

/*
 * I7 on the ChaCha20-Poly1305 stream: a zero-length call is a pure no-op and
 * must not advance the phase.
 *
 * ccp_update() closes the AAD phase lazily -- the first call that actually
 * carries message bytes runs ccp_close_aad(), which zero-pads and flushes the
 * pending AAD tail into Poly1305.  Nothing exercised a zero-length update
 * here: this suite has no update(..., 0) call at all, and CCP is not reachable
 * through aead_any_stream_* (it has its own entry points), so the generic test
 * cannot cover it either.  Measured (round 717): making the zero-length update
 * run ccp_close_aad() left all seven tests green.
 *
 * The assertion is differential: the same AAD and message are run twice, once
 * with update(NULL, 0) interleaved before any message byte and once without,
 * and the ciphertext plus tag must agree.  A handler that flushed the AAD tail
 * early would produce a different Poly1305 input and therefore a different tag.
 */
AEAD_TEST(aead_ccp_zero_length_calls_are_noops)
{
    static const size_t splits[] = { 0u, 1u, 15u, 16u, 17u, 33u };
    static uint8_t aad[48];
    static uint8_t pt[37];
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t ref_ct[37];
    uint8_t ref_tag[16];
    uint8_t got_ct[37];
    uint8_t got_tag[16];
    uint8_t back[37];
    size_t i;
    size_t si;
    int cases = 0;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 17u + 0x39u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 11u + 0x5Fu);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i * 7u + 0x23u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 3u + 0x47u);
    }

    /* Reference: no zero-length call anywhere. */
    {
        aead_ccp_stream s1;
        size_t out_len = 0u;
        aead_status st;

        memset(ref_ct, 0, sizeof(ref_ct));
        memset(ref_tag, 0, sizeof(ref_tag));
        st = aead_chacha20_poly1305_stream_init(&s1, key, nonce, sizeof(nonce),
                                                sizeof(aad), 1, sizeof(pt), 1);
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            return;
        }
        AEAD_CHECK(aead_chacha20_poly1305_stream_aad(&s1, aad, sizeof(aad))
                   == AEAD_OK);
        AEAD_CHECK(aead_chacha20_poly1305_stream_update(&s1, pt, sizeof(pt),
                                                        ref_ct, sizeof(ref_ct),
                                                        &out_len) == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, sizeof(pt));
        AEAD_CHECK(aead_chacha20_poly1305_stream_final_encrypt(
                       &s1, ref_ct + out_len, 0u, &out_len, ref_tag, 16u)
                   == AEAD_OK);
        aead_chacha20_poly1305_stream_clear(&s1);
    }

    for (si = 0u; si < sizeof(splits) / sizeof(splits[0]); si++) {
        size_t at = splits[si];
        aead_ccp_stream s2;
        size_t out_len = 0u;
        aead_status st;

        memset(got_ct, 0, sizeof(got_ct));
        memset(got_tag, 0, sizeof(got_tag));
        st = aead_chacha20_poly1305_stream_init(&s2, key, nonce, sizeof(nonce),
                                                sizeof(aad), 1, sizeof(pt), 1);
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            break;
        }

        /* Zero-length message update while the AAD phase is still open: it
         * must be accepted and must not flush the pending AAD tail. */
        AEAD_CHECK_MSG(aead_chacha20_poly1305_stream_update(
                           &s2, NULL, 0u, NULL, 0u, &out_len) == AEAD_OK,
                       "I7: update(NULL, 0) must be accepted");
        AEAD_CHECK_EQ_U64(out_len, 0u);

        if (at != 0u) {
            AEAD_CHECK_MSG(aead_chacha20_poly1305_stream_aad(&s2, aad, at)
                               == AEAD_OK,
                           "I7: update(0) must not close the AAD phase");
        }
        AEAD_CHECK(aead_chacha20_poly1305_stream_aad(&s2, NULL, 0u) == AEAD_OK);
        if (sizeof(aad) - at > 0u) {
            AEAD_CHECK(aead_chacha20_poly1305_stream_aad(&s2, aad + at,
                                                         sizeof(aad) - at)
                       == AEAD_OK);
        }
        AEAD_CHECK(aead_chacha20_poly1305_stream_aad(&s2, NULL, 0u) == AEAD_OK);

        /* Zero-length message update between the two halves. */
        AEAD_CHECK(aead_chacha20_poly1305_stream_update(&s2, NULL, 0u, NULL, 0u,
                                                        &out_len) == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, 0u);
        AEAD_CHECK(aead_chacha20_poly1305_stream_update(&s2, pt, sizeof(pt),
                                                        got_ct, sizeof(got_ct),
                                                        &out_len) == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, sizeof(pt));
        AEAD_CHECK(aead_chacha20_poly1305_stream_update(&s2, NULL, 0u, NULL, 0u,
                                                        &out_len) == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, 0u);
        AEAD_CHECK(aead_chacha20_poly1305_stream_final_encrypt(
                       &s2, got_ct + sizeof(pt), 0u, &out_len, got_tag, 16u)
                   == AEAD_OK);
        aead_chacha20_poly1305_stream_clear(&s2);

        AEAD_CHECK_EQ_MEM(got_ct, ref_ct, sizeof(pt));
        AEAD_CHECK_EQ_MEM(got_tag, ref_tag, 16u);

        /* And the result must still open. */
        memset(back, 0, sizeof(back));
        AEAD_CHECK(aead_chacha20_poly1305_open(key, nonce, sizeof(nonce), aad,
                                               sizeof(aad), got_ct, sizeof(pt),
                                               back, sizeof(back), got_tag,
                                               16u) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
        cases++;
    }
    AEAD_CHECK(cases >= 6);
}

/*
 * AAD that arrives in pieces must authenticate exactly like AAD that arrives
 * at once.
 *
 * aead_ccp_segmentation_invariance fragments the *message* but calls
 * aead_chacha20_poly1305_stream_aad() exactly once per context, so the AAD
 * carry-in path (p1305_absorb()'s `*buflen != 0` branch, entered from
 * ccp_aad() with `s->aad_len % 16`) was never executed by the suite.  On a
 * first all-at-once call `aad_len` is 0, so forcing the carry to zero is
 * invisible; it only corrupts a second AAD call.  Measured (round 715):
 * `buflen = 0u;` at that site left all six tests green.
 *
 * The reference is the one-shot aead_chacha20_poly1305_seal() of the same AAD,
 * already pinned by the RFC 8439 vectors in aead_ccp_kat, so this asserts
 * equivalence with a KAT-covered path rather than a second hand-written vector.
 */
AEAD_TEST(aead_ccp_aad_segmented)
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
    static uint8_t pt[61];
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t aad[80];
    uint8_t one_ct[61];
    uint8_t one_tag[16];
    uint8_t frag_ct[61];
    uint8_t frag_tag[16];
    size_t i;
    size_t li;
    size_t si;
    int cases = 0;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 13u + 0x81u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 5u + 0x41u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i * 23u + 0x37u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 3u + 0x19u);
    }

    for (li = 0u; li < sizeof(aad_lens) / sizeof(aad_lens[0]); li++) {
        size_t alen = aad_lens[li];
        aead_status st;

        memset(one_ct, 0, sizeof(one_ct));
        memset(one_tag, 0, sizeof(one_tag));
        st = aead_chacha20_poly1305_seal(key, nonce, sizeof(nonce), aad, alen,
                                         pt, sizeof(pt), one_ct,
                                         sizeof(one_ct), one_tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            continue;
        }

        for (si = 0u; si < sizeof(schedules) / sizeof(schedules[0]); si++) {
            aead_ccp_stream s2;
            uint8_t back[61];
            size_t fed = 0u;
            size_t ai = 0u;
            size_t out_len = 0u;

            memset(frag_ct, 0, sizeof(frag_ct));
            memset(frag_tag, 0, sizeof(frag_tag));
            st = aead_chacha20_poly1305_stream_init(&s2, key, nonce,
                                                    sizeof(nonce), alen, 1,
                                                    sizeof(pt), 1);
            AEAD_CHECK(st == AEAD_OK);
            while (fed < alen) {
                size_t n = schedules[si].sched[ai % schedules[si].nfrag];

                if (n > alen - fed) {
                    n = alen - fed;
                }
                st = aead_chacha20_poly1305_stream_aad(&s2, aad + fed, n);
                AEAD_CHECK_MSG(st == AEAD_OK, schedules[si].name);
                if (st != AEAD_OK) {
                    break;
                }
                fed += n;
                ai++;
            }
            if (st == AEAD_OK) {
                st = aead_chacha20_poly1305_stream_update(
                    &s2, pt, sizeof(pt), frag_ct, sizeof(frag_ct), &out_len);
                AEAD_CHECK(st == AEAD_OK);
                AEAD_CHECK_EQ_U64(out_len, sizeof(pt));
                st = aead_chacha20_poly1305_stream_final_encrypt(
                    &s2, frag_ct + out_len, 0u, &out_len, frag_tag, 16u);
                AEAD_CHECK(st == AEAD_OK);
                AEAD_CHECK_EQ_MEM(frag_ct, one_ct, sizeof(pt));
                AEAD_CHECK_EQ_MEM(frag_tag, one_tag, 16u);
            }
            aead_chacha20_poly1305_stream_clear(&s2);

            /* The tag must not depend on how the AAD was split. */
            memset(back, 0, sizeof(back));
            st = aead_chacha20_poly1305_open(key, nonce, sizeof(nonce), aad,
                                             alen, frag_ct, sizeof(pt), back,
                                             sizeof(back), frag_tag, 16u);
            AEAD_CHECK(st == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
            cases++;
        }
    }
    AEAD_CHECK(cases >= 50);
}

AEAD_TEST(aead_ccp_segmentation_invariance)
{
    static const size_t lens[] = { 0u, 1u, 15u, 16u, 17u, 63u, 64u, 65u, 127u,
                                   128u, 129u, 200u, 256u, 257u,
                                   /* lengths that drive the bulk kernels */
                                   511u, 512u, 513u, 1023u, 1024u, 1025u,
                                   2048u, 4095u, 4096u, 8191u, 8192u };
    static const size_t aad_lens[] = { 0u, 1u, 15u, 16u, 17u, 64u };
    static const size_t nonce_lens[] = { 12u, 24u };
    uint8_t key[32];
    uint8_t nonce[24];
    uint8_t aad[80];
    uint8_t pt[MAXB];
    uint8_t one_ct[MAXB];
    uint8_t one_tag[16];
    uint8_t frag_ct[MAXB];
    uint8_t frag_tag[16];
    size_t li;
    size_t ai;
    size_t ni;
    int fi;
    int cases = 0;

    for (li = 0u; li < sizeof(key); li++) {
        key[li] = (uint8_t)(li * 3u + 0x11u);
    }
    for (li = 0u; li < sizeof(nonce); li++) {
        nonce[li] = (uint8_t)(li * 7u + 0x22u);
    }
    for (li = 0u; li < sizeof(aad); li++) {
        aad[li] = (uint8_t)(li * 11u + 0x33u);
    }
    for (li = 0u; li < MAXB; li++) {
        pt[li] = (uint8_t)(li * 13u + 0x44u);
    }

    for (ni = 0u; ni < sizeof(nonce_lens) / sizeof(nonce_lens[0]); ni++) {
        size_t nlen = nonce_lens[ni];

        for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
            for (ai = 0u; ai < sizeof(aad_lens) / sizeof(aad_lens[0]); ai++) {
                size_t plen = lens[li];
                size_t alen = aad_lens[ai];
                aead_status st;

                st = aead_chacha20_poly1305_seal(key, nonce, nlen,
                                                alen ? aad : NULL, alen,
                                                plen ? pt : NULL, plen, one_ct,
                                                sizeof(one_ct), one_tag, 16u);
                AEAD_CHECK(st == AEAD_OK);
                if (st != AEAD_OK) {
                    continue;
                }
                for (fi = 0; fi < FRAG_COUNT; fi++) {
                    aead_ccp_stream s;
                    size_t off = 0u;
                    size_t si = 0u;
                    size_t out_len = 0u;

                    memset(frag_ct, 0, sizeof(frag_ct));
                    memset(frag_tag, 0, sizeof(frag_tag));
                    st = aead_chacha20_poly1305_stream_init(
                        &s, key, nonce, nlen, alen, 1, plen, 1);
                    AEAD_CHECK(st == AEAD_OK);
                    if (alen != 0u) {
                        st = aead_chacha20_poly1305_stream_aad(&s, aad, alen);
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
                        st = aead_chacha20_poly1305_stream_update(
                            &s, pt + off, n, frag_ct + off, MAXB - off,
                            &out_len);
                        AEAD_CHECK(st == AEAD_OK);
                        AEAD_CHECK_EQ_U64(out_len, n);
                        off += n;
                        si++;
                    }
                    st = aead_chacha20_poly1305_stream_final_encrypt(
                        &s, frag_ct + plen, 0u, &out_len, frag_tag, 16u);
                    AEAD_CHECK(st == AEAD_OK);
                    AEAD_CHECK_EQ_MEM(frag_ct, one_ct, plen);
                    AEAD_CHECK_EQ_MEM(frag_tag, one_tag, 16u);
                    aead_chacha20_poly1305_stream_clear(&s);
                    cases++;
                }

                /* Decrypt-side fragmentation. */
                for (fi = 0; fi < FRAG_COUNT; fi++) {
                    aead_ccp_stream s;
                    size_t off = 0u;
                    size_t si = 0u;
                    size_t out_len = 0u;
                    uint8_t back[MAXB];

                    memset(back, 0, sizeof(back));
                    st = aead_chacha20_poly1305_stream_init_decrypt(
                        &s, key, nonce, nlen, alen, 1, plen, 1);
                    AEAD_CHECK(st == AEAD_OK);
                    if (alen != 0u) {
                        st = aead_chacha20_poly1305_stream_aad(&s, aad, alen);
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
                        st = aead_chacha20_poly1305_stream_update(
                            &s, one_ct + off, n, back + off, MAXB - off,
                            &out_len);
                        AEAD_CHECK(st == AEAD_OK);
                        AEAD_CHECK_EQ_U64(out_len, n);
                        off += n;
                        si++;
                    }
                    st = aead_chacha20_poly1305_stream_final_decrypt(
                        &s, back + plen, 0u, &out_len, one_tag, 16u);
                    AEAD_CHECK(st == AEAD_OK);
                    AEAD_CHECK_EQ_MEM(back, pt, plen);
                    aead_chacha20_poly1305_stream_clear(&s);
                }
            }
        }
    }
    AEAD_CHECK(cases >= 3000);
}

/* ------------------------------------------------------------------ */
/* In-place bulk streaming (aliasing)                                  */
/* ------------------------------------------------------------------ */

/*
 * The streaming API promises exact in-place operation (`in == out`, I4).  The
 * vector ChaCha20 kernels reach this path for every message of 256 bytes or
 * more (four 64-byte blocks per iteration), and the one-shot test above only
 * aliases 64 bytes, which is below that threshold.  This test drives
 * aead_chacha20_poly1305_stream_update with out == in across the boundary and
 * both directions, so a kernel that stores its keystream into `out` before
 * XORing the plaintext back in -- reading the keystream instead of the
 * plaintext and emitting zeros -- cannot pass (SP4 D1).
 */
AEAD_TEST(aead_ccp_stream_inplace_bulk)
{
    static const size_t lens[] = { 255u, 256u, 257u, 300u, 511u, 512u, 513u,
                                   1024u };
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t aad[16];
    uint8_t pt[MAXB];
    uint8_t ref_ct[MAXB];
    uint8_t ref_tag[16];
    uint8_t buf[MAXB];
    uint8_t tag[16];
    size_t li;
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 5u + 1u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x60u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x70u);
    }
    for (i = 0u; i < MAXB; i++) {
        pt[i] = (uint8_t)(i * 7u + 3u);
    }

    for (li = 0u; li < sizeof(lens) / sizeof(lens[0]); li++) {
        size_t n = lens[li];
        aead_ccp_stream s;
        size_t out_len = 0u;
        aead_status st;

        /* Non-in-place reference encryption. */
        st = aead_chacha20_poly1305_stream_init(&s, key, nonce, sizeof(nonce),
                                                sizeof(aad), 1, n, 1);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_chacha20_poly1305_stream_aad(&s, aad, sizeof(aad));
        AEAD_CHECK(st == AEAD_OK);
        st = aead_chacha20_poly1305_stream_update(&s, pt, n, ref_ct, MAXB,
                                                  &out_len);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, n);
        st = aead_chacha20_poly1305_stream_final_encrypt(&s, ref_ct + n, 0u,
                                                         &out_len, ref_tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        aead_chacha20_poly1305_stream_clear(&s);

        /* In-place encryption: out == in must give the same bytes and tag. */
        memcpy(buf, pt, n);
        st = aead_chacha20_poly1305_stream_init(&s, key, nonce, sizeof(nonce),
                                                sizeof(aad), 1, n, 1);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_chacha20_poly1305_stream_aad(&s, aad, sizeof(aad));
        AEAD_CHECK(st == AEAD_OK);
        st = aead_chacha20_poly1305_stream_update(&s, buf, n, buf, MAXB,
                                                  &out_len);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, n);
        st = aead_chacha20_poly1305_stream_final_encrypt(&s, buf + n, 0u,
                                                         &out_len, tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        aead_chacha20_poly1305_stream_clear(&s);
        AEAD_CHECK_EQ_MEM(buf, ref_ct, n);
        AEAD_CHECK_EQ_MEM(tag, ref_tag, 16u);

        /* In-place decryption: out == in must recover the plaintext. */
        st = aead_chacha20_poly1305_stream_init_decrypt(
            &s, key, nonce, sizeof(nonce), sizeof(aad), 1, n, 1);
        AEAD_CHECK(st == AEAD_OK);
        st = aead_chacha20_poly1305_stream_aad(&s, aad, sizeof(aad));
        AEAD_CHECK(st == AEAD_OK);
        st = aead_chacha20_poly1305_stream_update(&s, buf, n, buf, MAXB,
                                                  &out_len);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, n);
        st = aead_chacha20_poly1305_stream_final_decrypt(&s, buf + n, 0u,
                                                         &out_len, ref_tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        aead_chacha20_poly1305_stream_clear(&s);
        AEAD_CHECK_EQ_MEM(buf, pt, n);
    }
}

/* ------------------------------------------------------------------ */
/* Negative                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(aead_ccp_negative)
{
    uint8_t key[32];
    uint8_t nonce[24];
    uint8_t aad[20];
    uint8_t pt[64];
    uint8_t ct[64];
    uint8_t tag[16];
    uint8_t bad[16];
    uint8_t back[64];
    unsigned i;
    aead_status st;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 5u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x25u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x45u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 3u + 1u);
    }

    st = aead_chacha20_poly1305_seal(key, nonce, 12u, aad, sizeof(aad), pt,
                                    sizeof(pt), ct, sizeof(ct), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);

    memcpy(bad, tag, 16u);
    bad[7] ^= 0x20u;
    memset(back, 0x99, sizeof(back));
    st = aead_chacha20_poly1305_open(key, nonce, 12u, aad, sizeof(aad), ct,
                                    sizeof(ct), back, sizeof(back), bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0u);
    }

    {
        uint8_t bad_aad[20];

        memcpy(bad_aad, aad, sizeof(aad));
        bad_aad[3] ^= 0x01u;
        st = aead_chacha20_poly1305_open(key, nonce, 12u, bad_aad,
                                        sizeof(bad_aad), ct, sizeof(ct), back,
                                        sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }
    {
        uint8_t bad_ct[64];

        memcpy(bad_ct, ct, sizeof(ct));
        bad_ct[63] ^= 0x01u;
        st = aead_chacha20_poly1305_open(key, nonce, 12u, aad, sizeof(aad),
                                        bad_ct, sizeof(bad_ct), back,
                                        sizeof(back), tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);
    }

    /* Only 12 and 24 byte nonces are defined. */
    AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_seal(key, nonce, 8u, NULL, 0u, pt,
                                                 1u, back, sizeof(back), tag,
                                                 16u),
                      AEAD_ERR_NONCE_LEN);
    AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_seal(key, nonce, 16u, NULL, 0u, pt,
                                                 1u, back, sizeof(back), tag,
                                                 16u),
                      AEAD_ERR_NONCE_LEN);
    AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_seal(key, nonce, 0u, NULL, 0u, pt,
                                                 1u, back, sizeof(back), tag,
                                                 16u),
                      AEAD_ERR_NONCE_LEN);

    /* Tag length is fixed at 16. */
    AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_seal(key, nonce, 12u, NULL, 0u, pt,
                                                 1u, back, sizeof(back), tag,
                                                 15u),
                      AEAD_ERR_TAG_LEN);

    /* out_cap, nothing written. */
    memset(back, 0x42, sizeof(back));
    st = aead_chacha20_poly1305_seal(key, nonce, 12u, aad, sizeof(aad), pt,
                                     sizeof(pt), back, sizeof(pt) - 1u, tag,
                                     16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_BUFFER_TOO_SMALL);
    for (i = 0u; i < sizeof(back); i++) {
        AEAD_CHECK(back[i] == 0x42u);
    }

    /* Overlap. */
    {
        uint8_t buf[128];

        memcpy(buf, pt, sizeof(pt));
        st = aead_chacha20_poly1305_seal(key, nonce, 12u, NULL, 0u, buf, 32u,
                                         buf + 1, 64u, tag, 16u);
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_OVERLAP);
    }

    /* In-place. */
    {
        uint8_t buf[64];
        uint8_t tag2[16];

        memcpy(buf, pt, sizeof(pt));
        st = aead_chacha20_poly1305_seal(key, nonce, 12u, aad, sizeof(aad),
                                         buf, sizeof(buf), buf, sizeof(buf),
                                         tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, ct, sizeof(ct));
        AEAD_CHECK_EQ_MEM(tag2, tag, 16u);
        st = aead_chacha20_poly1305_open(key, nonce, 12u, aad, sizeof(aad),
                                         buf, sizeof(buf), buf, sizeof(buf),
                                         tag2, 16u);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, pt, sizeof(pt));
    }

    /* Verify-only. */
    st = aead_chacha20_poly1305_open(key, nonce, 12u, aad, sizeof(aad), ct,
                                     sizeof(ct), NULL, 0u, tag, 16u);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_chacha20_poly1305_open(key, nonce, 12u, aad, sizeof(aad), ct,
                                     sizeof(ct), NULL, 0u, bad, 16u);
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_AUTH_FAILED);

    /* XChaCha20: the 24-byte nonce path must not be reachable with 12 bytes
     * and vice versa; both must round-trip. */
    st = aead_chacha20_poly1305_seal(key, nonce, 24u, aad, sizeof(aad), pt,
                                     sizeof(pt), ct, sizeof(ct), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);
    st = aead_chacha20_poly1305_open(key, nonce, 24u, aad, sizeof(aad), ct,
                                     sizeof(ct), back, sizeof(back), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));
}

/*
 * Long-message KAT for the vector kernels.
 *
 * The RFC 8439 2.8.2 vector is 114 bytes, which is below the 1024-byte
 * threshold the AVX-512 ChaCha20 kernel uses, and below the IFMA Poly1305
 * kernel's 512-byte threshold.  Without this test a mutation inside either
 * accelerated kernel is invisible: the KAT would keep passing because neither
 * kernel ever ran.  The expected value is built here from the PORTABLE
 * primitives (aead_chacha20_xor over the plaintext and aead_poly1305_soft over
 * the AEAD MAC input), i.e. from an independent implementation, so this is a
 * real oracle and not a snapshot of the code under test.
 */
AEAD_TEST(aead_ccp_long_message_kernel_kat)
{
    enum { LONG = 4096 };
    static const uint8_t key[32] = {
        0x80u, 0x81u, 0x82u, 0x83u, 0x84u, 0x85u, 0x86u, 0x87u,
        0x88u, 0x89u, 0x8au, 0x8bu, 0x8cu, 0x8du, 0x8eu, 0x8fu,
        0x90u, 0x91u, 0x92u, 0x93u, 0x94u, 0x95u, 0x96u, 0x97u,
        0x98u, 0x99u, 0x9au, 0x9bu, 0x9cu, 0x9du, 0x9eu, 0x9fu
    };
    static const uint8_t nonce[12] = {
        0x07u, 0x00u, 0x00u, 0x00u, 0x40u, 0x41u, 0x42u, 0x43u,
        0x44u, 0x45u, 0x46u, 0x47u
    };
    uint8_t aad[32];
    uint8_t pt[LONG];
    uint8_t ct[LONG];
    uint8_t back[LONG];
    uint8_t tag[16];
    uint8_t pk[64];
    uint8_t mac_in[LONG + 64];
    uint8_t want_tag[16];
    uint8_t want_ct[LONG];
    size_t i;
    size_t maclen;

    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 0x45u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 3u + 1u);
    }

    /* Independent expectation from the portable kernels. */
    aead_chacha20_xor(want_ct, pt, sizeof(pt), key, nonce, 1u);
    aead_chacha20_block_ietf(pk, key, nonce, 0u);
    memcpy(mac_in, aad, sizeof(aad));
    maclen = sizeof(aad);
    while (maclen % 16u != 0u) {
        mac_in[maclen++] = 0u;
    }
    memcpy(mac_in + maclen, want_ct, sizeof(want_ct));
    maclen += sizeof(want_ct);
    while (maclen % 16u != 0u) {
        mac_in[maclen++] = 0u;
    }
    aead_store_le64(mac_in + maclen, (uint64_t)sizeof(aad));
    maclen += 8u;
    aead_store_le64(mac_in + maclen, (uint64_t)sizeof(want_ct));
    maclen += 8u;
    aead_poly1305_soft(want_tag, pk, mac_in, maclen);

    AEAD_CHECK(aead_chacha20_poly1305_seal(key, nonce, 12u, aad, sizeof(aad),
                                           pt, sizeof(pt), ct, sizeof(ct),
                                           tag, 16u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(ct, want_ct, sizeof(want_ct));
    AEAD_CHECK_EQ_MEM(tag, want_tag, 16u);

    AEAD_CHECK(aead_chacha20_poly1305_open(key, nonce, 12u, aad, sizeof(aad),
                                           ct, sizeof(ct), back, sizeof(back),
                                           tag, 16u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));

    /* A single-byte flip in the ciphertext must fail authentication. */
    ct[LONG / 2] ^= 0x01u;
    AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_open(key, nonce, 12u, aad,
                                                  sizeof(aad), ct, sizeof(ct),
                                                  back, sizeof(back), tag, 16u),
                      AEAD_ERR_AUTH_FAILED);
}

/*
 * Declared-length ceiling for ChaCha20-Poly1305 (aead_ccp.c:439/:442).
 *
 * Same contract as the GCM case, but the limit is AEAD_CCP_MAX_BYTES (2^38-64)
 * and it is evaluated through AEAD_LEN_EXCEEDS, which compiles to a constant 0
 * when size_t is 32-bit -- hence the preprocessor guard.
 */
AEAD_TEST(aead_ccp_declared_length_limit)
{
    uint8_t key[32];
    uint8_t nonce[12];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 7u + 3u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i + 0x51u);
    }

#if SIZE_MAX > 0xFFFFFFFFu
    {
        /* Declared inside the guard: on a 32-bit size_t the whole block is
         * compiled out and an outer declaration would be unused (-Werror). */
        aead_ccp_stream s;
        const size_t lim = (size_t)AEAD_CCP_MAX_BYTES;

        AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_stream_init(&s, key, nonce,
                                                             sizeof(nonce), lim,
                                                             1, 0u, 1), AEAD_OK);
        aead_chacha20_poly1305_stream_clear(&s);
        AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_stream_init(&s, key, nonce,
                                                             sizeof(nonce), 0u,
                                                             1, lim, 1), AEAD_OK);
        aead_chacha20_poly1305_stream_clear(&s);
        AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_stream_init_decrypt(
                              &s, key, nonce, sizeof(nonce), lim, 1, 0u, 1),
                          AEAD_OK);
        aead_chacha20_poly1305_stream_clear(&s);

        AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_stream_init(
                              &s, key, nonce, sizeof(nonce), lim + 1u, 1, 0u, 1),
                          AEAD_ERR_LENGTH_LIMIT);
        AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_stream_init(
                              &s, key, nonce, sizeof(nonce), 0u, 1, lim + 1u, 1),
                          AEAD_ERR_LENGTH_LIMIT);
        AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_stream_init_decrypt(
                              &s, key, nonce, sizeof(nonce), 0u, 1, lim + 1u, 1),
                          AEAD_ERR_LENGTH_LIMIT);

        AEAD_CHECK_EQ_U64(aead_chacha20_poly1305_stream_init(
                              &s, key, nonce, sizeof(nonce), SIZE_MAX, 0,
                              SIZE_MAX, 0),
                          AEAD_OK);
        aead_chacha20_poly1305_stream_clear(&s);
    }
#endif
}
