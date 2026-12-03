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
    /*
     * XChaCha20-Poly1305 shares the "exactly 16" arm with ChaCha20-Poly1305,
     * and the old test only ever exercised the ChaCha20 spelling, so the two
     * case labels could be split with different answers and nothing noticed
     * (process W721 M4).  Both sides are pinned here.
     */
    AEAD_CHECK(aead_tag_len_valid(AEAD_MODE_XCHACHA20_POLY1305, 16u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_XCHACHA20_POLY1305, 15u));
    AEAD_CHECK(!aead_tag_len_valid(AEAD_MODE_XCHACHA20_POLY1305, 17u));

    /* Safety recommendation: >= 12, or the fixed length. */
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_GCM, 16u));
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_GCM, 12u));
    AEAD_CHECK(!aead_tag_len_safe(AEAD_MODE_GCM, 4u));
    AEAD_CHECK(!aead_tag_len_safe(AEAD_MODE_GCM, 8u));
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_SIV, 16u));

    /*
     * The recommended floor for the variable-length modes is 12, and that was
     * only ever asserted from above (16 and 12 accepted, 8 rejected).  Lowering
     * the floor to 11 therefore changed no assertion (process W721 M6).  Pin
     * both sides of the boundary, and pin it for a mode whose validity domain
     * actually starts below 12 -- GCM rejects 11 outright, so the floor is
     * only observable on CCM (11 is not even in its admitted set) via EAX/OCB.
     */
    AEAD_CHECK(!aead_tag_len_safe(AEAD_MODE_EAX, 11u));
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_EAX, 12u));
    AEAD_CHECK(!aead_tag_len_safe(AEAD_MODE_OCB, 11u));
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_OCB, 12u));
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_CCM, 12u));
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_CCM, 14u));

    /*
     * The four fixed-length modes are "safe" only at exactly 16 -- for them
     * the >= 12 rule does not apply, because a shorter tag is not merely
     * discouraged but invalid.  Only SIV was checked; the other three labels
     * shared the same arm unchecked (process W721 M7 probe).
     */
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_GCM_SIV, 16u));
    AEAD_CHECK(!aead_tag_len_safe(AEAD_MODE_GCM_SIV, 15u));
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_CHACHA20_POLY1305, 16u));
    AEAD_CHECK(!aead_tag_len_safe(AEAD_MODE_CHACHA20_POLY1305, 15u));
    AEAD_CHECK(aead_tag_len_safe(AEAD_MODE_XCHACHA20_POLY1305, 16u));
    AEAD_CHECK(!aead_tag_len_safe(AEAD_MODE_XCHACHA20_POLY1305, 15u));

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

    /*
     * EAX and GCM both admit 1 .. 2^32-1, which no other case in the switch
     * does.  Before this the only EAX nonce assertions were none at all and
     * the GCM ones stopped at 12, so "EAX == exactly 12" and "GCM <= 0xffff"
     * both survived the whole suite (process W721 M1/M2).  The upper bound is
     * the interesting half: 0x100000000 is one past the documented limit and
     * must be rejected, while 0xffffffff must be accepted.
     */
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_EAX, 1u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_EAX, 12u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_EAX, 0xffffu));
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_EAX, 0u));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_GCM, 0xffffffffu));
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_EAX, 0xffffffffu));
#if SIZE_MAX > 0xFFFFFFFFu
    /* 2^32 does not fit a 32-bit size_t, so the conversion alone would be the
     * failure rather than the API's rejection of an over-long nonce. */
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_GCM, 0x100000000ull));
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_EAX, 0x100000000ull));
#endif
    /* OCB's ceiling is 15, not 16 and not unbounded. */
    AEAD_CHECK(aead_nonce_len_valid(AEAD_MODE_OCB, 1u));
    AEAD_CHECK(!aead_nonce_len_valid(AEAD_MODE_OCB, 0u));

    /*
     * The default arm must answer 0 for every mode that is not an AEAD.  A
     * sweep rather than a sample: the function is the gate every constructor
     * calls, so a non-AEAD mode answering 1 would let a caller build a context
     * for a mode that has no AEAD implementation.
     */
    {
        int mode;

        for (mode = 0; mode < (int)AEAD_MODE_COUNT; mode++) {
            if (aead_mode_is_aead((aead_mode)mode)) {
                AEAD_CHECK(aead_nonce_len_valid((aead_mode)mode, 12u) != 0
                           || aead_nonce_len_valid((aead_mode)mode, 24u) != 0
                           || aead_nonce_len_valid((aead_mode)mode, 0u) != 0);
            } else {
                AEAD_CHECK_EQ_U64(aead_nonce_len_valid((aead_mode)mode, 12u), 0u);
                AEAD_CHECK_EQ_U64(aead_nonce_len_valid((aead_mode)mode, 0u), 0u);
                AEAD_CHECK_EQ_U64(aead_nonce_len_valid((aead_mode)mode, 0xffffffffu),
                                  0u);
            }
        }
    }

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

    /*
     * Every legal tag length below 16 must come back unchanged.
     *
     * Until this the only *valid* tag length ever passed in was 16, so the
     * function could be rewritten as `return 16u` and the whole suite stayed
     * green (process W722 M1) -- the reject path was covered (5 is invalid for
     * GCM) but the pass-through path was only ever sampled at the one value
     * that coincides with the hardcoded answer.  The per-mode minimums below
     * are the tags whose overhead is not 16.
     */
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_GCM, 4u), 4u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_GCM, 8u), 8u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_GCM, 12u), 12u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_GCM, 13u), 13u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_GCM, 15u), 15u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_CCM, 4u), 4u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_CCM, 6u), 6u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_CCM, 10u), 10u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_CCM, 14u), 14u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_EAX, 1u), 1u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_EAX, 7u), 7u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_OCB, 8u), 8u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_OCB, 11u), 11u);
    /* Exactly at the ceiling, and one past it, for a mode whose ceiling is 16. */
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_EAX, 16u), 16u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_EAX, 17u), 0u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_OCB, 17u), 0u);

    /*
     * The four fixed-length modes accept exactly one value, so the overhead is
     * 16 or 0 and never anything in between.
     */
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_SIV, 16u), 16u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_SIV, 15u), 0u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_GCM_SIV, 16u), 16u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_GCM_SIV, 12u), 0u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_CHACHA20_POLY1305, 16u),
                      16u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_CHACHA20_POLY1305, 8u),
                      0u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_XCHACHA20_POLY1305, 16u),
                      16u);
    AEAD_CHECK_EQ_U64(aead_ciphertext_overhead(AEAD_MODE_XCHACHA20_POLY1305, 15u),
                      0u);

    /*
     * The overhead must equal tag_len for EVERY (mode, legal tag) pair, which
     * is the actual contract ("returns the tag length").  Driving it off
     * aead_tag_len_valid means an added or narrowed mode is covered without
     * touching this loop, and it is what makes a hardcoded 16 fail.
     */
    {
        int mode;
        size_t tl;

        for (mode = 0; mode < (int)AEAD_MODE_COUNT; mode++) {
            for (tl = 0; tl <= 20u; tl++) {
                uint64_t got = aead_ciphertext_overhead((aead_mode)mode, tl);

                if (aead_mode_is_aead((aead_mode)mode)
                    && aead_tag_len_valid((aead_mode)mode, tl)) {
                    AEAD_CHECK_EQ_U64(got, (uint64_t)tl);
                } else {
                    AEAD_CHECK_EQ_U64(got, 0u);
                }
            }
        }
    }
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_GCM), AEAD_GCM_MAX_BYTES);
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_SIV), AEAD_SIV_MAX_BYTES);
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_GCM_SIV),
                      AEAD_GCM_SIV_MAX_BYTES);

    /*
     * Every remaining case of aead_max_message_bytes' switch.  Before this the
     * test only reached GCM, SIV, GCM-SIV and the default arm, so the CCM, EAX,
     * OCB and ChaCha20-Poly1305 arms could each be replaced by any value and
     * the suite stayed green (process W720).  OCB deliberately reports ~0: its
     * ceiling is 2^64 *blocks*, which is not representable as a byte count, so
     * the API documents it as "no practical limit" (aead_policy.c:126-129).
     */
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_CCM), AEAD_CCM_MAX_BYTES);
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_EAX), AEAD_CCM_MAX_BYTES);
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_OCB), ~(uint64_t)0);
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_CHACHA20_POLY1305),
                      AEAD_CCP_MAX_BYTES);
    AEAD_CHECK_EQ_U64(aead_max_message_bytes(AEAD_MODE_XCHACHA20_POLY1305),
                      AEAD_CCP_MAX_BYTES);

    /*
     * The default arm must report 0 for every mode that is not an AEAD.  The
     * assertion is an exhaustive sweep rather than a single sample: the point
     * of the function is that a caller can size a buffer from it, so a
     * non-encryption mode answering anything but 0 would be a silent
     * over-allocation contract breach, and enumerating all of them catches a
     * future mode added without a case.
     */
    {
        int mode;

        for (mode = 0; mode < (int)AEAD_MODE_COUNT; mode++) {
            if (aead_mode_is_aead((aead_mode)mode)) {
                AEAD_CHECK(aead_max_message_bytes((aead_mode)mode) != 0u);
            } else {
                AEAD_CHECK_EQ_U64(aead_max_message_bytes((aead_mode)mode), 0u);
                AEAD_CHECK_EQ_U64(aead_ciphertext_overhead((aead_mode)mode, 16u),
                                  0u);
            }
        }
    }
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

/*
 * Invariant I7 (docs/api/aead_common.en.md:28): a zero-length update is a pure
 * no-op and must not advance the phase.
 *
 * Nothing exercised this on the AAD entry point.  Every AAD handler gates the
 * work behind `if (len == 0u) return AEAD_OK;`, and deleting that branch from
 * both aead_gcm.c and aead_ccm.c left all six AEAD suites green (measured,
 * round 716).  For GCM the consequence is not merely a wasted call: without
 * the early return the function would set hdr.state to AEAD_STATE_AAD and
 * rewrite the GCM length-block fields from a zero aad_len, so a subsequent
 * real AAD call would hash a different length block.
 *
 * The check is behavioural, not structural: the same AAD message is sealed
 * twice, once with a stray zero-length AAD call mixed in, and the two must
 * agree byte for byte.  A no-op that silently changed the phase or the length
 * accounting would diverge here.
 */
AEAD_TEST(aead_any_zero_length_calls_are_noops)
{
    static const aead_mode modes[] = {
        AEAD_MODE_GCM, AEAD_MODE_CCM, AEAD_MODE_EAX, AEAD_MODE_OCB
    };
    /* Split points chosen so the zero-length call lands before any AAD, in
     * the middle of a partial block, and exactly on a block boundary. */
    static const size_t splits[] = { 0u, 1u, 7u, 15u, 16u, 17u };
    uint8_t key[16];
    uint8_t nonce[16];
    static uint8_t aad[40];
    static uint8_t pt[48];
    uint8_t ref_ct[MAXB];
    uint8_t ref_tag[16];
    uint8_t got_ct[MAXB];
    uint8_t got_tag[16];
    aead_key k;
    size_t mi;
    size_t si;
    unsigned i;
    int cases = 0;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 9u + 4u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 7u + 0x60u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i * 13u + 0x15u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 3u + 0x29u);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (mi = 0u; mi < sizeof(modes) / sizeof(modes[0]); mi++) {
        aead_mode mode = modes[mi];
        size_t nlen = (mode == AEAD_MODE_CCM) ? 11u : 12u;
        aead_any_stream s1;
        aead_any_stream s2;
        size_t out_len = 0u;
        aead_status st;

        /* Reference: no zero-length call anywhere. */
        memset(ref_ct, 0, sizeof(ref_ct));
        memset(ref_tag, 0, sizeof(ref_tag));
        st = aead_any_stream_init(&s1, mode, &k, nonce, nlen, sizeof(aad), 1,
                                  sizeof(pt), 1, 16u);
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            continue;
        }
        AEAD_CHECK(aead_any_stream_aad(&s1, aad, sizeof(aad)) == AEAD_OK);
        AEAD_CHECK(aead_any_stream_update(&s1, pt, sizeof(pt), ref_ct,
                                          sizeof(ref_ct), &out_len) == AEAD_OK);
        AEAD_CHECK_EQ_U64(out_len, sizeof(pt));
        AEAD_CHECK(aead_any_stream_final_encrypt(&s1, ref_ct + out_len, 0u,
                                                 &out_len, ref_tag,
                                                 16u) == AEAD_OK);
        aead_any_stream_clear(&s1);

        for (si = 0u; si < sizeof(splits) / sizeof(splits[0]); si++) {
            size_t at = splits[si];

            memset(got_ct, 0, sizeof(got_ct));
            memset(got_tag, 0, sizeof(got_tag));
            st = aead_any_stream_init(&s2, mode, &k, nonce, nlen, sizeof(aad),
                                      1, sizeof(pt), 1, 16u);
            AEAD_CHECK(st == AEAD_OK);
            if (st != AEAD_OK) {
                break;
            }
            /* The message entry point must be inert while the AAD phase is
             * open.  CCP's ccp_close_aad() zero-pads and flushes the pending
             * AAD tail, so a handler that ran it on a zero-length update would
             * both change the tag and reject the AAD fed below; a handler that
             * only flipped the state byte would reject it too.  Probing here,
             * before any AAD arrives, keeps the message the reference was
             * computed over unchanged. */
            AEAD_CHECK_MSG(aead_any_stream_update(&s2, NULL, 0u, NULL, 0u,
                                                  &out_len) == AEAD_OK,
                           "I7: update(NULL, 0) must be accepted");
            AEAD_CHECK_EQ_U64(out_len, 0u);
            if (at != 0u) {
                AEAD_CHECK_MSG(aead_any_stream_aad(&s2, aad, at) == AEAD_OK,
                               "I7: update(0) must not close the AAD phase");
            }
            /* The zero-length call, with a NULL pointer: I7 says it is a
             * no-op, so no NULL-pointer check may reject it and no phase may
             * move. */
            AEAD_CHECK_MSG(aead_any_stream_aad(&s2, NULL, 0u) == AEAD_OK,
                           "I7: aad(NULL, 0) must be accepted");
            /* Probe the phase HERE, before any more AAD arrives: a handler
             * that promoted the context to the DATA phase on the zero-length
             * call must reject this AAD, and one that only rewrote the phase
             * field would go unnoticed by the final tag. */
            AEAD_CHECK_MSG(aead_any_stream_aad(&s2, aad + at, 1u) == AEAD_OK,
                           "I7: the zero-length call must not leave the AAD phase");
            if (sizeof(aad) - at > 1u) {
                AEAD_CHECK(aead_any_stream_aad(&s2, aad + at + 1u,
                                               sizeof(aad) - at - 1u)
                           == AEAD_OK);
            }
            /* And the same again once the AAD is fully buffered, but before
             * any message byte: the phase must still be the AAD phase. */
            AEAD_CHECK(aead_any_stream_aad(&s2, NULL, 0u) == AEAD_OK);

            /* The message is delivered in two halves, with update(NULL, 0)
             * interleaved three times: before the first byte, between the
             * halves, and after the last byte.  A no-op that advanced the
             * message counter or the block index would move the GCM length
             * block / OCB block numbering and change the tag, so this is what
             * makes the message-side I7 observable rather than merely
             * "accepted". */
            {
                size_t half = sizeof(pt) / 2u;
                size_t got_half = 0u;

                AEAD_CHECK(aead_any_stream_update(&s2, NULL, 0u, NULL, 0u,
                                                  &out_len) == AEAD_OK);
                AEAD_CHECK_EQ_U64(out_len, 0u);
                /* OCB holds back up to 15 bytes (it cannot emit the last
                 * block until it knows whether more arrives), so out_len may
                 * be <= n; the contract is that the concatenation of every
                 * update() output plus final() equals the one-shot
                 * ciphertext, which is checked below. */
                AEAD_CHECK(aead_any_stream_update(&s2, pt, half, got_ct,
                                                  sizeof(got_ct), &out_len)
                           == AEAD_OK);
                AEAD_CHECK(out_len <= half);
                got_half = out_len;
                AEAD_CHECK(aead_any_stream_update(&s2, NULL, 0u, NULL, 0u,
                                                  &out_len) == AEAD_OK);
                AEAD_CHECK_EQ_U64(out_len, 0u);
                AEAD_CHECK(aead_any_stream_update(&s2, pt + half,
                                                  sizeof(pt) - half,
                                                  got_ct + got_half,
                                                  sizeof(got_ct) - got_half,
                                                  &out_len) == AEAD_OK);
                got_half += out_len;
                AEAD_CHECK(got_half <= sizeof(pt));
                AEAD_CHECK(aead_any_stream_update(&s2, NULL, 0u, NULL, 0u,
                                                  &out_len) == AEAD_OK);
                AEAD_CHECK_EQ_U64(out_len, 0u);
                /* final() may emit the bytes update() held back, so it needs
                 * room in the output buffer. */
                AEAD_CHECK(aead_any_stream_final_encrypt(&s2, got_ct + got_half,
                                                         sizeof(got_ct) - got_half,
                                                         &out_len,
                                                         got_tag, 16u)
                           == AEAD_OK);
                got_half += out_len;
                AEAD_CHECK_EQ_U64(got_half, sizeof(pt));
            }
            aead_any_stream_clear(&s2);

            AEAD_CHECK_EQ_MEM(got_ct, ref_ct, sizeof(pt));
            AEAD_CHECK_EQ_MEM(got_tag, ref_tag, 16u);
            cases++;
        }
    }
    AEAD_CHECK(cases >= 20);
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

/*
 * Invariant I2 (aead_common.h:13-14, docs/api/aead_common.en.md:23): "No
 * pointer inside a public context; a context may be memcpy'd and used at the
 * new address."
 *
 * Before this test the invariant was exercised only for aead_aria_key
 * (tests/soft/test_aria.c:642) and for the digest contexts.  Every STREAMING
 * context -- the ones that carry the most mutable state (buffered AAD, pending
 * keystream, counters, flags) -- was never relocated.  A context that kept a
 * pointer, or that cached its own address, would keep working in every
 * existing test because those tests never move it.
 *
 * The check is a differential against the unrelocated stream, not against a
 * second hand-written vector: the same message goes through a context that
 * stays put and through one that is memcpy'd into a different object midway.
 * The move happens at three points (before any message byte, between AAD and
 * message, and mid-message) so a pointer captured at init cannot survive.
 *
 * update() need not emit all it consumes -- GCM/CCM buffer a partial block --
 * so the two runs are compared by their FINAL ciphertext and tag, never by a
 * per-call output length.
 */
AEAD_TEST(aead_any_stream_survives_relocation)
{
    static const aead_mode modes[] = {
        AEAD_MODE_GCM, AEAD_MODE_CCM, AEAD_MODE_EAX, AEAD_MODE_OCB
    };
    static const size_t split_lens[] = { 0u, 16u, 40u };
    uint8_t key[16];
    uint8_t nonce[16];
    uint8_t aad[24];
    uint8_t pt[MAXB];
    uint8_t ref_ct[MAXB];
    uint8_t ref_tag[16];
    uint8_t mov_ct[MAXB];
    uint8_t mov_tag[16];
    aead_key k;
    size_t mi;
    size_t li;
    unsigned i;
    int cases = 0;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 13u + 9u);
    }
    for (i = 0u; i < sizeof(nonce); i++) {
        nonce[i] = (uint8_t)(i * 17u + 0x5au);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i * 3u + 0x81u);
    }
    for (i = 0u; i < MAXB; i++) {
        pt[i] = (uint8_t)(i * 11u + 0x2fu);
    }
    AEAD_CHECK(aead_test_key_set(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK);

    for (mi = 0u; mi < sizeof(modes) / sizeof(modes[0]); mi++) {
        aead_mode mode = modes[mi];
        size_t nlen = (mode == AEAD_MODE_CCM) ? 11u : 12u;

        for (li = 0u; li < sizeof(split_lens) / sizeof(split_lens[0]); li++) {
            size_t plen = 100u;
            size_t split = split_lens[li];
            aead_status st;

            /* Reference: one uninterrupted stream. */
            memset(ref_ct, 0, sizeof(ref_ct));
            memset(ref_tag, 0, sizeof(ref_tag));
            {
                aead_any_stream s;
                size_t written = 0u;
                size_t out_len = 0u;

                st = aead_any_stream_init(&s, mode, &k, nonce, nlen,
                                          sizeof(aad), 1, plen, 1, 16u);
                AEAD_CHECK(st == AEAD_OK);
                st = aead_any_stream_aad(&s, aad, sizeof(aad));
                AEAD_CHECK(st == AEAD_OK);
                st = aead_any_stream_update(&s, pt, plen, ref_ct,
                                            sizeof(ref_ct), &out_len);
                AEAD_CHECK(st == AEAD_OK);
                written += out_len;
                st = aead_any_stream_final_encrypt(&s, ref_ct + written,
                                                   sizeof(ref_ct) - written,
                                                   &out_len, ref_tag, 16u);
                AEAD_CHECK(st == AEAD_OK);
                written += out_len;
                AEAD_CHECK_EQ_U64(written, plen);
                aead_any_stream_clear(&s);
            }

            /* Same message, but the context is relocated at `split`. */
            memset(mov_ct, 0, sizeof(mov_ct));
            memset(mov_tag, 0, sizeof(mov_tag));
            {
                aead_any_stream a;
                aead_any_stream b;
                aead_any_stream *cur = &a;
                size_t written = 0u;
                size_t out_len = 0u;

                memset(&a, 0xa5, sizeof(a));
                memset(&b, 0x5a, sizeof(b));
                st = aead_any_stream_init(&a, mode, &k, nonce, nlen,
                                          sizeof(aad), 1, plen, 1, 16u);
                AEAD_CHECK(st == AEAD_OK);
                st = aead_any_stream_aad(&a, aad, sizeof(aad));
                AEAD_CHECK(st == AEAD_OK);

                if (split > 0u) {
                    /* Feed the first `split` bytes, then move. */
                    st = aead_any_stream_update(cur, pt, split, mov_ct,
                                                sizeof(mov_ct), &out_len);
                    AEAD_CHECK(st == AEAD_OK);
                    written += out_len;
                }

                /* Relocate: byte image into the other object, then poison the
                 * source so a surviving pointer into it would be caught. */
                memcpy(&b, cur, sizeof(b));
                memset(&a, 0, sizeof(a));
                cur = &b;

                st = aead_any_stream_update(cur, pt + split, plen - split,
                                            mov_ct + written,
                                            sizeof(mov_ct) - written, &out_len);
                AEAD_CHECK(st == AEAD_OK);
                written += out_len;

                st = aead_any_stream_final_encrypt(cur, mov_ct + written,
                                                   sizeof(mov_ct) - written,
                                                   &out_len, mov_tag, 16u);
                AEAD_CHECK(st == AEAD_OK);
                written += out_len;
                AEAD_CHECK_EQ_U64(written, plen);
                aead_any_stream_clear(cur);
            }

            AEAD_CHECK_EQ_MEM(mov_ct, ref_ct, plen);
            AEAD_CHECK_EQ_MEM(mov_tag, ref_tag, 16u);
            cases++;
        }
    }
    AEAD_CHECK_EQ_U64(cases, 12u);
}
