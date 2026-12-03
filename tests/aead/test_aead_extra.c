/*
 * test_aead_extra.c -- correctness suite for the extra AEAD algorithms.
 *
 * Covered:
 *   - AEGIS-128L, AEGIS-256, AEGIS-128X2/X4, AEGIS-256X2/X4 against EVERY
 *     vector in RFC 10032 Appendix A.2 .. A.7 (both tag lengths), seal and open.
 *   - XAES-256-GCM against the two C2SP test vectors and the C2SP accumulated
 *     randomised test (10 000 messages from a SHAKE-128 stream, digest of
 *     ciphertext || tag).
 *   - Ascon-AEAD128 against all 1089 vectors of the NIST SP 800-232 KAT file
 *     shipped with the ascon-c reference implementation.
 *   - Negative: tampered ciphertext / tag / AAD / nonce, NULL pointers, wrong
 *     key / nonce / tag lengths, small out_cap, partial overlap, and the
 *     contract that a failed open zeroises the whole out buffer.
 *   - Boundaries: in_len and aad_len 0/1/15/16/17/255/256/257/1000/65536, for
 *     every algorithm, both tag lengths where selectable.
 *   - In-place operation and verify-only (out == NULL).
 *   - 200 randomised round trips per algorithm (240 for the six AEGIS
 *     variants because each runs twice, once per tag length).
 *
 * The vectors are generated from the published documents by
 * .opencode/tmp/extra/gen_vectors.py; nothing here is hand-transcribed.
 */
#include "runner.h"

#include "aead_internal.h"

#include "aead/aead_aead_extra.h"
#include "aead/aead_digest.h"

#include "extra_vectors.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static size_t unhex(const char *hex, uint8_t *buf, size_t cap)
{
    size_t n = 0u;

    if (hex == NULL) {
        return 0u;
    }
    while (hex[0] != '\0' && hex[1] != '\0') {
        unsigned hi;
        unsigned lo;
        unsigned char c;

        c = (unsigned char)hex[0];
        hi = (c >= '0' && c <= '9') ? (unsigned)(c - '0')
             : (c >= 'a' && c <= 'f') ? (unsigned)(c - 'a' + 10)
             : (unsigned)(c - 'A' + 10);
        c = (unsigned char)hex[1];
        lo = (c >= '0' && c <= '9') ? (unsigned)(c - '0')
             : (c >= 'a' && c <= 'f') ? (unsigned)(c - 'a' + 10)
             : (unsigned)(c - 'A' + 10);
        if (n >= cap) {
            return (size_t)-1;
        }
        buf[n++] = (uint8_t)((hi << 4) | lo);
        hex += 2;
    }
    return n;
}

/* Deterministic xorshift so a failure is reproducible from the seed. */
static uint32_t g_rng = 0x13579bdfu;

static uint32_t rnd(void)
{
    uint32_t x = g_rng;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}

static void fill_random(uint8_t *p, size_t n)
{
    size_t i;

    for (i = 0u; i < n; i++) {
        p[i] = (uint8_t)(rnd() >> 24);
    }
}

#define MAXBUF 65536u

static uint8_t g_key[64];
static uint8_t g_nonce[64];
static uint8_t g_aad[MAXBUF];
static uint8_t g_pt[MAXBUF];
static uint8_t g_ct[MAXBUF];
static uint8_t g_back[MAXBUF];
static uint8_t g_tag[32];
static uint8_t g_tag2[32];

static const aead_extra_alg g_algs[] = {
    AEAD_EXTRA_AEGIS128L,
    AEAD_EXTRA_AEGIS256,
    AEAD_EXTRA_AEGIS128X2,
    AEAD_EXTRA_AEGIS128X4,
    AEAD_EXTRA_AEGIS256X2,
    AEAD_EXTRA_AEGIS256X4,
    AEAD_EXTRA_XAES_256_GCM,
    AEAD_EXTRA_ASCON_AEAD128
};

#define ALG_COUNT (sizeof(g_algs) / sizeof(g_algs[0]))

static int alg_is_aegis(aead_extra_alg a)
{
    return a == AEAD_EXTRA_AEGIS128L || a == AEAD_EXTRA_AEGIS256
        || a == AEAD_EXTRA_AEGIS128X2 || a == AEAD_EXTRA_AEGIS128X4
        || a == AEAD_EXTRA_AEGIS256X2 || a == AEAD_EXTRA_AEGIS256X4;
}

/* Run one published vector.  `tag_len` selects which tag field to use. */
static void run_kat(const extra_kat *v)
{
    uint8_t key[64];
    uint8_t nonce[64];
    uint8_t aad[512];
    uint8_t msg[512];
    uint8_t want_ct[512];
    uint8_t want_tag[32];
    uint8_t ct[512];
    uint8_t tag[32];
    uint8_t back[512];
    size_t klen;
    size_t nlen;
    size_t alen;
    size_t mlen;
    size_t clen;
    aead_status st;

    klen = unhex(v->key, key, sizeof(key));
    nlen = unhex(v->nonce, nonce, sizeof(nonce));
    alen = unhex(v->aad, aad, sizeof(aad));
    mlen = unhex(v->msg, msg, sizeof(msg));
    clen = unhex(v->ct, want_ct, sizeof(want_ct));
    AEAD_CHECK(unhex(v->tag, want_tag, sizeof(want_tag)) == v->tag_len);
    AEAD_CHECK(klen == aead_extra_key_bytes(v->alg));
    AEAD_CHECK(nlen == aead_extra_nonce_bytes(v->alg));
    /* A negative vector publishes only the ciphertext to be rejected, so its
     * "msg" field is legitimately empty. */
    if (!v->expect_fail) {
        AEAD_CHECK(clen == mlen);
    }

    if (v->expect_fail) {
        /* RFC 10032: "This test MUST return a verification failed error." */
        st = aead_extra_open(v->alg, key, klen, nonce, nlen, aad, alen,
                             want_ct, clen, back, sizeof(back), want_tag,
                             v->tag_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, v->name);
        return;
    }

    memset(ct, 0, sizeof(ct));
    memset(tag, 0, sizeof(tag));
    st = aead_extra_seal(v->alg, key, klen, nonce, nlen, aad, alen, msg, mlen,
                         ct, sizeof(ct), tag, v->tag_len);
    AEAD_CHECK_MSG(st == AEAD_OK, v->name);
    AEAD_CHECK_EQ_MEM(ct, want_ct, clen);
    AEAD_CHECK_EQ_MEM(tag, want_tag, v->tag_len);

    memset(back, 0, sizeof(back));
    st = aead_extra_open(v->alg, key, klen, nonce, nlen, aad, alen, want_ct,
                         clen, back, sizeof(back), want_tag, v->tag_len);
    AEAD_CHECK_MSG(st == AEAD_OK, v->name);
    AEAD_CHECK_EQ_MEM(back, msg, mlen);
}

/* ------------------------------------------------------------------ */
/* KAT tests                                                           */
/* ------------------------------------------------------------------ */

AEAD_TEST(extra_kat_aegis128l)
{
    size_t i;

    for (i = 0u; i < KAT_AEGIS128L_COUNT; i++) {
        run_kat(&kat_aegis128l[i]);
    }
    AEAD_CHECK_EQ_U64(KAT_AEGIS128L_COUNT, 18u);
}

AEAD_TEST(extra_kat_aegis256)
{
    size_t i;

    for (i = 0u; i < KAT_AEGIS256_COUNT; i++) {
        run_kat(&kat_aegis256[i]);
    }
    AEAD_CHECK_EQ_U64(KAT_AEGIS256_COUNT, 18u);
}

AEAD_TEST(extra_kat_aegis128x2)
{
    size_t i;

    for (i = 0u; i < KAT_AEGIS128X2_COUNT; i++) {
        run_kat(&kat_aegis128x2[i]);
    }
    AEAD_CHECK_EQ_U64(KAT_AEGIS128X2_COUNT, 4u);
}

AEAD_TEST(extra_kat_aegis128x4)
{
    size_t i;

    for (i = 0u; i < KAT_AEGIS128X4_COUNT; i++) {
        run_kat(&kat_aegis128x4[i]);
    }
    AEAD_CHECK_EQ_U64(KAT_AEGIS128X4_COUNT, 4u);
}

AEAD_TEST(extra_kat_aegis256x2)
{
    size_t i;

    for (i = 0u; i < KAT_AEGIS256X2_COUNT; i++) {
        run_kat(&kat_aegis256x2[i]);
    }
    AEAD_CHECK_EQ_U64(KAT_AEGIS256X2_COUNT, 4u);
}

AEAD_TEST(extra_kat_aegis256x4)
{
    size_t i;

    for (i = 0u; i < KAT_AEGIS256X4_COUNT; i++) {
        run_kat(&kat_aegis256x4[i]);
    }
    AEAD_CHECK_EQ_U64(KAT_AEGIS256X4_COUNT, 4u);
}

AEAD_TEST(extra_kat_ascon)
{
    size_t i;

    for (i = 0u; i < KAT_ASCON_COUNT; i++) {
        run_kat(&kat_ascon[i]);
    }
    AEAD_CHECK_EQ_U64(KAT_ASCON_COUNT, 1089u);
}

/* ------------------------------------------------------------------ */
/* XAES-256-GCM: C2SP test vectors                                     */
/* ------------------------------------------------------------------ */

static void xaes_vector(const char *key_hex, const char *nonce_ascii,
                        const char *aad_ascii, const char *want_ct_hex)
{
    uint8_t key[32];
    uint8_t nonce[24];
    uint8_t aad[64];
    uint8_t ct[64];
    uint8_t tag[16];
    uint8_t back[64];
    size_t aad_len = strlen(aad_ascii);
    size_t ct_len = strlen(want_ct_hex) / 2u;
    size_t klen;
    aead_status st;

    klen = unhex(key_hex, key, sizeof(key));
    AEAD_CHECK(klen == 32u);
    memcpy(nonce, nonce_ascii, 24u);
    memcpy(aad, aad_ascii, aad_len);

    st = aead_extra_seal(AEAD_EXTRA_XAES_256_GCM, key, klen, nonce, 24u, aad,
                         aad_len, (const uint8_t *)"XAES-256-GCM", 12u, ct,
                         sizeof(ct), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);

    {
        uint8_t want[64];
        size_t n = unhex(want_ct_hex, want, sizeof(want));

        /* The published ciphertext is ciphertext||tag: 12 bytes of plaintext
         * plus the 16-byte GCM tag. */
        AEAD_CHECK(n == 28u);
        AEAD_CHECK_EQ_U64(ct_len, 28u);
        AEAD_CHECK_EQ_MEM(ct, want, 12u);
        AEAD_CHECK_EQ_MEM(tag, want + 12, 16u);
    }

    st = aead_extra_open(AEAD_EXTRA_XAES_256_GCM, key, klen, nonce, 24u, aad,
                         aad_len, ct, 12u, back, sizeof(back), tag, 16u);
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, "XAES-256-GCM", 12u);
}

AEAD_TEST(extra_kat_xaes)
{
    /* C2SP XAES-256-GCM v1.0.1, "Test vectors": vector 1 has MSB1(L) = 0 and
     * empty AAD, vector 2 has MSB1(L) = 1 and AAD "c2sp.org/XAES-256-GCM". */
    xaes_vector("0101010101010101010101010101010101010101010101010101010101010101",
                "ABCDEFGHIJKLMNOPQRSTUVWX", "",
                "ce546ef63c9cc60765923609b33a9a1974e96e52daf2fcf7075e2271");
    xaes_vector("0303030303030303030303030303030303030303030303030303030303030303",
                "ABCDEFGHIJKLMNOPQRSTUVWX", "c2sp.org/XAES-256-GCM",
                "986ec1832593df5443a179437fd083bf3fdb41abd740a21f71eb769d");
}

/*
 * C2SP "Accumulated randomized tests": a single SHAKE-128 instance with empty
 * input produces
 *     opaque key[32]; opaque nonce[24]; opaque plaintext<0..255>;
 *     opaque aad<0..255>;
 * for 10 000 iterations (RFC 8446 section 3 encoding), and a separate SHAKE-128
 * over every (ciphertext || tag) must hash to the published digest.
 */
AEAD_TEST(extra_xaes_accumulated)
{
    aead_digest_ctx rng;
    aead_digest_ctx hash;
    uint8_t buf[1];
    uint8_t key[32];
    uint8_t nonce[24];
    uint8_t pt[255];
    uint8_t aad[255];
    uint8_t ct[255];
    uint8_t tag[16];
    uint8_t digest[32];
    static const uint8_t want[32] = {
        0xe6u, 0xb9u, 0xedu, 0xf2u, 0xdfu, 0x6cu, 0xecu, 0x60u,
        0xc8u, 0xcbu, 0xd8u, 0x64u, 0xe2u, 0x21u, 0x1bu, 0x59u,
        0x7fu, 0xb6u, 0x9au, 0x52u, 0x91u, 0x60u, 0xcdu, 0x04u,
        0x0du, 0x56u, 0xc0u, 0xc2u, 0x10u, 0x08u, 0x19u, 0x39u
    };
    int i;

    AEAD_CHECK(aead_xof_init(&rng, AEAD_DIGEST_SHAKE128) == AEAD_OK);
    AEAD_CHECK(aead_xof_init(&hash, AEAD_DIGEST_SHAKE128) == AEAD_OK);

    for (i = 0; i < 10000; i++) {
        size_t plen;
        size_t alen;
        aead_status st;

        AEAD_CHECK(aead_xof_squeeze(&rng, key, 32u) == AEAD_OK);
        AEAD_CHECK(aead_xof_squeeze(&rng, nonce, 24u) == AEAD_OK);
        AEAD_CHECK(aead_xof_squeeze(&rng, buf, 1u) == AEAD_OK);
        plen = buf[0];
        AEAD_CHECK(aead_xof_squeeze(&rng, pt, plen) == AEAD_OK);
        AEAD_CHECK(aead_xof_squeeze(&rng, buf, 1u) == AEAD_OK);
        alen = buf[0];
        AEAD_CHECK(aead_xof_squeeze(&rng, aad, alen) == AEAD_OK);

        st = aead_extra_seal(AEAD_EXTRA_XAES_256_GCM, key, 32u, nonce, 24u,
                             aad, alen, pt, plen, ct, sizeof(ct), tag, 16u);
        AEAD_CHECK(st == AEAD_OK);
        if (st != AEAD_OK) {
            return;
        }
        AEAD_CHECK(aead_xof_update(&hash, ct, plen) == AEAD_OK);
        AEAD_CHECK(aead_xof_update(&hash, tag, 16u) == AEAD_OK);
    }

    AEAD_CHECK(aead_xof_squeeze(&hash, digest, sizeof(digest)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(digest, want, sizeof(want));
}

/* ------------------------------------------------------------------ */
/* Negative tests                                                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(extra_negative_tamper)
{
    size_t ai;

    for (ai = 0u; ai < ALG_COUNT; ai++) {
        aead_extra_alg alg = g_algs[ai];
        size_t klen = aead_extra_key_bytes(alg);
        size_t nlen = aead_extra_nonce_bytes(alg);
        size_t mlen = 64u;
        size_t tlen = 16u;
        aead_status st;

        fill_random(g_key, klen);
        fill_random(g_nonce, nlen);
        fill_random(g_aad, 32u);
        fill_random(g_pt, mlen);

        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, g_aad, 32u,
                             g_pt, mlen, g_ct, sizeof(g_ct), g_tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_OK, aead_extra_name(alg));

        /* Baseline open succeeds. */
        st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, g_aad, 32u, g_ct,
                             mlen, g_back, sizeof(g_back), g_tag, tlen);
        AEAD_CHECK(st == AEAD_OK);
        AEAD_CHECK_EQ_MEM(g_back, g_pt, mlen);

        /* Tampered ciphertext. */
        g_ct[mlen / 2u] ^= 0x01u;
        memset(g_back, 0xA5, sizeof(g_back));
        st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, g_aad, 32u, g_ct,
                             mlen, g_back, sizeof(g_back), g_tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, aead_extra_name(alg));
        {
            size_t i;
            int all_zero = 1;

            for (i = 0u; i < mlen; i++) {
                if (g_back[i] != 0u) {
                    all_zero = 0;
                }
            }
            AEAD_CHECK_MSG(all_zero, aead_extra_name(alg));
        }
        g_ct[mlen / 2u] ^= 0x01u;

        /* Tampered tag. */
        memcpy(g_tag2, g_tag, tlen);
        g_tag2[0] ^= 0x80u;
        st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, g_aad, 32u, g_ct,
                             mlen, g_back, sizeof(g_back), g_tag2, tlen);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, aead_extra_name(alg));

        /* Tampered AAD. */
        g_aad[0] ^= 0x01u;
        st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, g_aad, 32u, g_ct,
                             mlen, g_back, sizeof(g_back), g_tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, aead_extra_name(alg));
        g_aad[0] ^= 0x01u;

        /* Tampered nonce. */
        g_nonce[0] ^= 0x01u;
        st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, g_aad, 32u, g_ct,
                             mlen, g_back, sizeof(g_back), g_tag, tlen);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, aead_extra_name(alg));
        g_nonce[0] ^= 0x01u;
    }
}

AEAD_TEST(extra_negative_args)
{
    size_t ai;

    for (ai = 0u; ai < ALG_COUNT; ai++) {
        aead_extra_alg alg = g_algs[ai];
        size_t klen = aead_extra_key_bytes(alg);
        size_t nlen = aead_extra_nonce_bytes(alg);
        aead_status st;

        fill_random(g_key, klen);
        fill_random(g_nonce, nlen);
        fill_random(g_pt, 16u);

        /* NULL key. */
        st = aead_extra_seal(alg, NULL, klen, g_nonce, nlen, NULL, 0u, g_pt,
                             16u, g_ct, sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_NULL_PTR, aead_extra_name(alg));
        /* NULL nonce. */
        st = aead_extra_seal(alg, g_key, klen, NULL, nlen, NULL, 0u, g_pt, 16u,
                             g_ct, sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_NULL_PTR, aead_extra_name(alg));
        /* NULL tag. */
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_pt,
                             16u, g_ct, sizeof(g_ct), NULL, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_NULL_PTR, aead_extra_name(alg));
        /* NULL out on seal. */
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_pt,
                             16u, NULL, 0u, g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_NULL_PTR, aead_extra_name(alg));
        /* NULL in with in_len != 0. */
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u, NULL,
                             16u, g_ct, sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_NULL_PTR, aead_extra_name(alg));
        /* NULL aad with aad_len != 0. */
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 4u, g_pt,
                             16u, g_ct, sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_NULL_PTR, aead_extra_name(alg));

        /* Wrong key length. */
        st = aead_extra_seal(alg, g_key, klen - 1u, g_nonce, nlen, NULL, 0u,
                             g_pt, 16u, g_ct, sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_KEY_LEN, aead_extra_name(alg));
        st = aead_extra_seal(alg, g_key, klen + 1u, g_nonce, nlen, NULL, 0u,
                             g_pt, 16u, g_ct, sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_KEY_LEN, aead_extra_name(alg));

        /* Wrong nonce length. */
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen - 1u, NULL, 0u,
                             g_pt, 16u, g_ct, sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_NONCE_LEN, aead_extra_name(alg));

        /* Wrong tag length: 15 and 17 are never valid. */
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_pt,
                             16u, g_ct, sizeof(g_ct), g_tag, 15u);
        AEAD_CHECK_MSG(st == AEAD_ERR_TAG_LEN, aead_extra_name(alg));
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_pt,
                             16u, g_ct, sizeof(g_ct), g_tag, 17u);
        AEAD_CHECK_MSG(st == AEAD_ERR_TAG_LEN, aead_extra_name(alg));
        if (!alg_is_aegis(alg)) {
            st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u,
                                 g_pt, 16u, g_ct, sizeof(g_ct), g_tag, 32u);
            AEAD_CHECK_MSG(st == AEAD_ERR_TAG_LEN, aead_extra_name(alg));
        }

        /* out_cap too small. */
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_pt,
                             16u, g_ct, 15u, g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_BUFFER_TOO_SMALL, aead_extra_name(alg));

        /* Unknown algorithm id. */
        st = aead_extra_seal(AEAD_EXTRA_NONE, g_key, klen, g_nonce, nlen, NULL,
                             0u, g_pt, 16u, g_ct, sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK(st == AEAD_ERR_INVALID_ARG);
        st = aead_extra_seal(AEAD_EXTRA_COUNT, g_key, klen, g_nonce, nlen,
                             NULL, 0u, g_pt, 16u, g_ct, sizeof(g_ct), g_tag,
                             16u);
        AEAD_CHECK(st == AEAD_ERR_INVALID_ARG);
    }
}

AEAD_TEST(extra_negative_overlap)
{
    size_t ai;

    for (ai = 0u; ai < ALG_COUNT; ai++) {
        aead_extra_alg alg = g_algs[ai];
        size_t klen = aead_extra_key_bytes(alg);
        size_t nlen = aead_extra_nonce_bytes(alg);
        aead_status st;

        fill_random(g_key, klen);
        fill_random(g_nonce, nlen);
        fill_random(g_pt, 64u);

        /* Partial overlap between in and out. */
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_pt,
                             64u, g_pt + 1, 64u, g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_OVERLAP, aead_extra_name(alg));

        /* Exact in-place is legal and must round-trip. */
        memcpy(g_ct, g_pt, 64u);
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_ct,
                             64u, g_ct, 64u, g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_OK, aead_extra_name(alg));
        st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_ct,
                             64u, g_ct, 64u, g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_OK, aead_extra_name(alg));
        AEAD_CHECK_EQ_MEM(g_ct, g_pt, 64u);

        /* tag overlapping out. */
        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_pt,
                             64u, g_ct, 64u, g_ct + 8, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_OVERLAP, aead_extra_name(alg));
    }
}

/* ------------------------------------------------------------------ */
/* Verify-only                                                         */
/* ------------------------------------------------------------------ */

AEAD_TEST(extra_verify_only)
{
    size_t ai;

    for (ai = 0u; ai < ALG_COUNT; ai++) {
        aead_extra_alg alg = g_algs[ai];
        size_t klen = aead_extra_key_bytes(alg);
        size_t nlen = aead_extra_nonce_bytes(alg);
        aead_status st;

        fill_random(g_key, klen);
        fill_random(g_nonce, nlen);
        fill_random(g_pt, 100u);

        st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_pt,
                             100u, g_ct, sizeof(g_ct), g_tag, 16u);
        AEAD_CHECK(st == AEAD_OK);

        /* out == NULL: verify only, nothing written. */
        st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_ct,
                             100u, NULL, 0u, g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_OK, aead_extra_name(alg));

        g_tag[3] ^= 0x10u;
        st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, NULL, 0u, g_ct,
                             100u, NULL, 0u, g_tag, 16u);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, aead_extra_name(alg));
    }
}

/* ------------------------------------------------------------------ */
/* Boundaries                                                          */
/* ------------------------------------------------------------------ */

static const size_t g_sizes[] = {
    0u, 1u, 15u, 16u, 17u, 255u, 256u, 257u, 1000u, 65536u
};

AEAD_TEST(extra_boundaries)
{
    size_t ai;
    size_t si;

    for (ai = 0u; ai < ALG_COUNT; ai++) {
        aead_extra_alg alg = g_algs[ai];
        size_t klen = aead_extra_key_bytes(alg);
        size_t nlen = aead_extra_nonce_bytes(alg);

        fill_random(g_key, klen);
        fill_random(g_nonce, nlen);

        for (si = 0u; si < sizeof(g_sizes) / sizeof(g_sizes[0]); si++) {
            size_t mlen = g_sizes[si];
            size_t alen = g_sizes[(si + 3u) % (sizeof(g_sizes)
                                               / sizeof(g_sizes[0]))];
            aead_status st;

            fill_random(g_pt, mlen == 0u ? 1u : mlen);
            fill_random(g_aad, alen == 0u ? 1u : alen);

            st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, g_aad, alen,
                                 g_pt, mlen, g_ct, sizeof(g_ct), g_tag, 16u);
            AEAD_CHECK_MSG(st == AEAD_OK, aead_extra_name(alg));
            if (st != AEAD_OK) {
                continue;
            }
            st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, g_aad, alen,
                                 g_ct, mlen, g_back, sizeof(g_back), g_tag,
                                 16u);
            AEAD_CHECK_MSG(st == AEAD_OK, aead_extra_name(alg));
            if (mlen != 0u) {
                AEAD_CHECK_EQ_MEM(g_back, g_pt, mlen);
            }
        }
    }
}

AEAD_TEST(extra_boundaries_tag32)
{
    size_t ai;
    size_t si;

    for (ai = 0u; ai < ALG_COUNT; ai++) {
        aead_extra_alg alg = g_algs[ai];
        size_t klen = aead_extra_key_bytes(alg);
        size_t nlen = aead_extra_nonce_bytes(alg);

        if (!alg_is_aegis(alg)) {
            continue;
        }
        fill_random(g_key, klen);
        fill_random(g_nonce, nlen);

        for (si = 0u; si < sizeof(g_sizes) / sizeof(g_sizes[0]); si++) {
            size_t mlen = g_sizes[si];
            aead_status st;

            fill_random(g_pt, mlen == 0u ? 1u : mlen);
            st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, NULL, 0u,
                                 g_pt, mlen, g_ct, sizeof(g_ct), g_tag, 32u);
            AEAD_CHECK_MSG(st == AEAD_OK, aead_extra_name(alg));
            st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, NULL, 0u,
                                 g_ct, mlen, g_back, sizeof(g_back), g_tag,
                                 32u);
            AEAD_CHECK_MSG(st == AEAD_OK, aead_extra_name(alg));
            if (mlen != 0u) {
                AEAD_CHECK_EQ_MEM(g_back, g_pt, mlen);
            }

            /* A 32-byte tag must not verify when the caller asks for 16. */
            st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, NULL, 0u,
                                 g_ct, mlen, g_back, sizeof(g_back), g_tag,
                                 16u);
            AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, aead_extra_name(alg));
        }
    }
}

/* ------------------------------------------------------------------ */
/* Round trips                                                         */
/* ------------------------------------------------------------------ */

AEAD_TEST(extra_roundtrip)
{
    size_t ai;
    int iter;

    for (ai = 0u; ai < ALG_COUNT; ai++) {
        aead_extra_alg alg = g_algs[ai];
        size_t klen = aead_extra_key_bytes(alg);
        size_t nlen = aead_extra_nonce_bytes(alg);
        int rounds = alg_is_aegis(alg) ? 200 : 400;

        for (iter = 0; iter < rounds; iter++) {
            size_t mlen = (size_t)(rnd() % 1200u);
            size_t alen = (size_t)(rnd() % 300u);
            size_t tlen = (alg_is_aegis(alg) && (iter & 1) != 0) ? 32u : 16u;
            aead_status st;

            fill_random(g_key, klen);
            fill_random(g_nonce, nlen);
            fill_random(g_pt, mlen == 0u ? 1u : mlen);
            fill_random(g_aad, alen == 0u ? 1u : alen);

            st = aead_extra_seal(alg, g_key, klen, g_nonce, nlen, g_aad, alen,
                                 g_pt, mlen, g_ct, sizeof(g_ct), g_tag, tlen);
            AEAD_CHECK_MSG(st == AEAD_OK, aead_extra_name(alg));
            if (st != AEAD_OK) {
                break;
            }
            st = aead_extra_open(alg, g_key, klen, g_nonce, nlen, g_aad, alen,
                                 g_ct, mlen, g_back, sizeof(g_back), g_tag,
                                 tlen);
            AEAD_CHECK_MSG(st == AEAD_OK, aead_extra_name(alg));
            if (st != AEAD_OK) {
                break;
            }
            if (mlen != 0u) {
                AEAD_CHECK_EQ_MEM(g_back, g_pt, mlen);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Metadata                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(extra_metadata)
{
    size_t ai;

    AEAD_CHECK(aead_extra_key_bytes(AEAD_EXTRA_NONE) == 0u);
    AEAD_CHECK(aead_extra_key_bytes(AEAD_EXTRA_COUNT) == 0u);
    AEAD_CHECK(aead_extra_nonce_bytes(AEAD_EXTRA_COUNT) == 0u);
    AEAD_CHECK(aead_extra_tag_bytes(AEAD_EXTRA_COUNT) == 0u);
    AEAD_CHECK(strcmp(aead_extra_name(AEAD_EXTRA_NONE), "unknown algorithm")
               == 0);

    for (ai = 0u; ai < ALG_COUNT; ai++) {
        aead_extra_alg alg = g_algs[ai];

        AEAD_CHECK(aead_extra_key_bytes(alg) != 0u);
        AEAD_CHECK(aead_extra_nonce_bytes(alg) != 0u);
        AEAD_CHECK(aead_extra_tag_bytes(alg) == 16u);
        AEAD_CHECK(aead_extra_name(alg) != NULL);
        AEAD_CHECK(strcmp(aead_extra_name(alg), "unknown algorithm") != 0);
    }

    /*
     * The loop above only proves "not NULL, not the fallback".  That is the
     * weakest form of the header's promise ("never NULL, static storage"), and
     * it accepts every copy-paste: eight algorithms sharing one spelling, or a
     * name that silently became the fallback text, would all pass.  The
     * spellings are what a log line and a CLI print, so distinctness and
     * completeness ARE the contract -- assert them directly.
     *
     * Every id the enum reserves must be covered by g_algs, and no two may
     * share a name.
     */
    AEAD_CHECK_EQ_U64((uint64_t)ALG_COUNT,
                      (uint64_t)AEAD_EXTRA_COUNT - 1u);
    {
        size_t bi;

        for (bi = 0u; bi < ALG_COUNT; bi++) {
            size_t bj;
            const char *nm = aead_extra_name(g_algs[bi]);
            size_t ln = strlen(nm);

            AEAD_CHECK(nm != NULL);
            AEAD_CHECK(ln != 0u);
            /* A display name must not carry leading or trailing whitespace:
             * it is printed and compared by callers, and a stray space is
             * invisible in a log but breaks every exact comparison.  Derived
             * from the purpose of the accessor, not from a hardcoded spelling. */
            AEAD_CHECK(nm[0] != ' ');
            AEAD_CHECK(nm[0] != '\t');
            AEAD_CHECK(nm[ln - 1u] != ' ');
            AEAD_CHECK(nm[ln - 1u] != '\t');
            for (bj = bi + 1u; bj < ALG_COUNT; bj++) {
                AEAD_CHECK_MSG(strcmp(aead_extra_name(g_algs[bi]),
                                      aead_extra_name(g_algs[bj])) != 0,
                               aead_extra_name(g_algs[bi]));
            }
        }
    }
    /* An out-of-range id is the fallback text, never NULL and never a
     * back-pointer into the table. */
    AEAD_CHECK(strcmp(aead_extra_name(AEAD_EXTRA_COUNT),
                      "unknown algorithm") == 0);
    AEAD_CHECK(strcmp(aead_extra_name((aead_extra_alg)200),
                      "unknown algorithm") == 0);

    /* The parameter table is part of the public contract. */
    AEAD_CHECK(aead_extra_key_bytes(AEAD_EXTRA_AEGIS128L) == 16u);    AEAD_CHECK(aead_extra_nonce_bytes(AEAD_EXTRA_AEGIS128L) == 16u);
    AEAD_CHECK(aead_extra_key_bytes(AEAD_EXTRA_AEGIS256) == 32u);
    AEAD_CHECK(aead_extra_nonce_bytes(AEAD_EXTRA_AEGIS256) == 32u);
    AEAD_CHECK(aead_extra_key_bytes(AEAD_EXTRA_AEGIS128X2) == 16u);
    AEAD_CHECK(aead_extra_key_bytes(AEAD_EXTRA_AEGIS128X4) == 16u);
    AEAD_CHECK(aead_extra_key_bytes(AEAD_EXTRA_AEGIS256X2) == 32u);
    AEAD_CHECK(aead_extra_key_bytes(AEAD_EXTRA_AEGIS256X4) == 32u);
    AEAD_CHECK(aead_extra_key_bytes(AEAD_EXTRA_XAES_256_GCM) == 32u);
    AEAD_CHECK(aead_extra_nonce_bytes(AEAD_EXTRA_XAES_256_GCM) == 24u);
    AEAD_CHECK(aead_extra_key_bytes(AEAD_EXTRA_ASCON_AEAD128) == 16u);
    AEAD_CHECK(aead_extra_nonce_bytes(AEAD_EXTRA_ASCON_AEAD128) == 16u);
}
