/*
 * test_api_chacha20.c -- ChaCha20 / XChaCha20 stream and HChaCha20.
 *
 * Vectors:
 *   - RFC 8439 section 2.4.2 encryption (from tests/vectors/kat_chacha.h),
 *   - draft-irtf-cfrg-xchacha-03 section 2.2.1 (HChaCha20 subkey) and
 *     A.3.2 (XChaCha20 keystream, counter 0 and 1),
 *   - segmentation invariance for fragment lengths 1/3/7/15/16/17/64.
 */
#include "runner.h"
#include "hexio.h"

#include <aead/aead.h>

#include "vectors/kat_chacha.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define BUF 512u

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

/* RFC 8439 2.4.2: key 00..1f, nonce 000000000000004a00000000, counter 1. */
static const char *RFC_KEY =
    "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f";
static const char *RFC_NONCE = "000000000000004a00000000";
static const char *RFC_PT =
    "4c616469657320616e642047656e746c656d656e206f662074686520636c61737320"
    "6f66202739393a204966204920636f756c64206f6666657220796f75206f6e6c7920"
    "6f6e652074697020666f7220746865206675747572652c2073756e73637265656e20"
    "776f756c642062652069742e";
static const char *RFC_CT =
    "6e2e359a2568f98041ba0728dd0d6981e97e7aec1d4360c20a27afccfd9fae0bf9"
    "1b65c5524733ab8f593dabcd62b3571639d624e65152ab8f530c359f0861d807ca"
    "0dbf500d6a6156a38e088a22b65e52bc514d16ccf806818ce91ab77937365af90b"
    "bf74a35be6b40b8eedf2785e42874d";

/* draft-irtf-cfrg-xchacha-03 2.2.1. */
static const char *HCH_KEY =
    "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f";
static const char *HCH_NONCE = "000000090000004a0000000031415927";
static const char *HCH_SUB =
    "82413b4227b27bfed30e42508a877d73a0f9e4d58a74a853c12ec41326d3ecdc";

/* draft-irtf-cfrg-xchacha-03 A.3.2: key 80..9f, IV 40..56,58. */
static const char *XA_KEY =
    "808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9f";
static const char *XA_NONCE =
    "404142434445464748494a4b4c4d4e4f5051525354555658";
static const char *XA_KS0 =
    "1131ce9a2a20ae0d67c8935c7789fa1025c9e5bb720fb96f11354fb97af0bd9a"
    "adec0863ba60cac8582c48f86cdfc48edd46a48642c5de62ccf11c7b21bf337d";
static const char *XA_KS1 =
    "29624b4b1b140ace53740e405b2168540fd7d630c1f536fecd722fc3cddba7f4"
    "cca98cf9e47e5e64d115450f9b125b54449ff76141ca620a1f9cfcab2a1a8a25";

AEAD_TEST(api_chacha20_rfc8439)
{
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t pt[BUF];
    uint8_t want[BUF];
    uint8_t out[BUF];
    size_t plen;
    size_t clen;
    aead_chacha20_ctx ctx;

    AEAD_CHECK(dec(RFC_KEY, key, sizeof(key)) == 32u);
    AEAD_CHECK(dec(RFC_NONCE, nonce, sizeof(nonce)) == 12u);
    plen = dec(RFC_PT, pt, sizeof(pt));
    clen = dec(RFC_CT, want, sizeof(want));
    AEAD_CHECK(plen != (size_t)-1);
    AEAD_CHECK_EQ_U64(plen, clen);

    /* One-shot update. */
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 1u) == AEAD_OK);
    memset(out, 0, sizeof(out));
    AEAD_CHECK(aead_chacha20_update(&ctx, pt, plen, out, sizeof(out))
               == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, want, clen);
    AEAD_CHECK_EQ_U64(aead_chacha20_consumed(&ctx), plen);

    /* Decrypt back. */
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 1u) == AEAD_OK);
    memset(out, 0, sizeof(out));
    AEAD_CHECK(aead_chacha20_update(&ctx, want, clen, out, sizeof(out))
               == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, pt, plen);

    /* keystream() must produce the RFC's keystream, which is the ciphertext
     * XOR the plaintext, and must advance the same state update() uses. */
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 1u) == AEAD_OK);
    memset(out, 0, sizeof(out));
    AEAD_CHECK(aead_chacha20_keystream(&ctx, out, plen, sizeof(out))
               == AEAD_OK);
    {
        size_t i;

        for (i = 0u; i < clen; i++) {
            AEAD_CHECK_MSG(out[i] == (uint8_t)(want[i] ^ pt[i]), "keystream");
        }
    }

    /* The two are interleavable: 10 keystream bytes, then XOR the rest, with
     * the keystream checked against ciphertext XOR plaintext. */
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 1u) == AEAD_OK);
    memset(out, 0, sizeof(out));
    AEAD_CHECK(aead_chacha20_keystream(&ctx, out, 10u, sizeof(out))
               == AEAD_OK);
    AEAD_CHECK(aead_chacha20_update(&ctx, pt + 10u, plen - 10u, out + 10u,
                                    sizeof(out) - 10u) == AEAD_OK);
    {
        size_t i;

        for (i = 0u; i < 10u; i++) {
            AEAD_CHECK_MSG(out[i] == (uint8_t)(want[i] ^ pt[i]), "interleave");
        }
    }
    AEAD_CHECK_EQ_MEM(out + 10u, want + 10u, clen - 10u);

    /* in-place. */
    memcpy(out, pt, plen);
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 1u) == AEAD_OK);
    AEAD_CHECK(aead_chacha20_update(&ctx, out, plen, out, sizeof(out))
               == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, want, clen);
    aead_chacha20_clear(&ctx);
}

AEAD_TEST(api_chacha20_segmentation_invariance)
{
    static const size_t frags[] = { 1u, 3u, 7u, 15u, 16u, 17u, 64u };
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t pt[BUF];
    uint8_t ref[BUF];
    uint8_t out[BUF];
    size_t plen;
    size_t f;
    aead_chacha20_ctx ctx;

    AEAD_CHECK(dec(RFC_KEY, key, sizeof(key)) == 32u);
    AEAD_CHECK(dec(RFC_NONCE, nonce, sizeof(nonce)) == 12u);
    plen = dec(RFC_PT, pt, sizeof(pt));
    AEAD_CHECK(plen != (size_t)-1);

    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 1u) == AEAD_OK);
    AEAD_CHECK(aead_chacha20_update(&ctx, pt, plen, ref, sizeof(ref))
               == AEAD_OK);

    for (f = 0u; f < sizeof(frags) / sizeof(frags[0]); f++) {
        size_t step = frags[f];
        size_t off = 0u;

        AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 1u) == AEAD_OK);
        memset(out, 0, sizeof(out));
        while (off < plen) {
            size_t n = plen - off;

            if (n > step) {
                n = step;
            }
            AEAD_CHECK(aead_chacha20_update(&ctx, pt + off, n, out + off,
                                            sizeof(out) - off) == AEAD_OK);
            AEAD_CHECK_EQ_U64(aead_chacha20_consumed(&ctx), off + n);
            off += n;
        }
        AEAD_CHECK_EQ_MEM(out, ref, plen);
    }
}

AEAD_TEST(api_chacha20_domain)
{
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t buf[128];
    aead_chacha20_ctx ctx;
    uint64_t total;
    uint64_t rem;

    memset(key, 0x01, sizeof(key));
    memset(nonce, 0x02, sizeof(nonce));

    /* IETF form, counter 1: (2^32 - 1) blocks. */
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 1u) == AEAD_OK);
    total = (uint64_t)(0x100000000ull - 1ull) * 64ull;
    AEAD_CHECK_EQ_U64(aead_chacha20_remaining(&ctx), total);
    AEAD_CHECK_EQ_U64(aead_chacha20_consumed(&ctx), 0u);

    /* Consume 100 bytes and check the two counters agree with the domain. */
    AEAD_CHECK(aead_chacha20_update(&ctx, buf, 100u, buf, sizeof(buf))
               == AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_chacha20_consumed(&ctx), 100u);
    rem = aead_chacha20_remaining(&ctx);
    AEAD_CHECK_EQ_U64(rem + aead_chacha20_consumed(&ctx), total);

    /* 64-byte block boundary. */
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 1u) == AEAD_OK);
    AEAD_CHECK(aead_chacha20_update(&ctx, buf, 64u, buf, sizeof(buf))
               == AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_chacha20_consumed(&ctx), 64u);
    AEAD_CHECK_EQ_U64(aead_chacha20_remaining(&ctx), total - 64u);

    /* Counter domain exhausted: one byte short of the end. */
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 0xffffffffu)
               == AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_chacha20_remaining(&ctx), 64u);
    AEAD_CHECK(aead_chacha20_update(&ctx, buf, 65u, buf, sizeof(buf))
               == AEAD_ERR_COUNTER_EXHAUSTED);
    AEAD_CHECK(aead_chacha20_update(&ctx, buf, 64u, buf, sizeof(buf))
               == AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_chacha20_remaining(&ctx), 0u);
    AEAD_CHECK(aead_chacha20_update(&ctx, buf, 1u, buf, sizeof(buf))
               == AEAD_ERR_COUNTER_EXHAUSTED);

    /* The 8-byte form has a 64-bit counter and takes a >32-bit start. */
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 8u, 0x100000000ull)
               == AEAD_OK);
    AEAD_CHECK(aead_chacha20_remaining(&ctx) > 0u);

    /* The 12/24-byte forms reject a counter that does not fit in 32 bits. */
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 0x100000000ull)
               == AEAD_ERR_COUNTER_EXHAUSTED);
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 24u, 0x100000000ull)
               == AEAD_ERR_COUNTER_EXHAUSTED);
    /* A zeroed context is not a valid one. */
    AEAD_CHECK_EQ_U64(aead_chacha20_remaining(&ctx), 0u);
    AEAD_CHECK_EQ_U64(aead_chacha20_consumed(&ctx), 0u);
}

AEAD_TEST(api_chacha20_errors)
{
    uint8_t key[32];
    uint8_t nonce[24];
    uint8_t buf[64];
    aead_chacha20_ctx ctx;

    memset(key, 0x03, sizeof(key));
    memset(nonce, 0x04, sizeof(nonce));
    memset(buf, 0x05, sizeof(buf));

    AEAD_CHECK(aead_chacha20_init(NULL, key, nonce, 12u, 0u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_chacha20_init(&ctx, NULL, nonce, 12u, 0u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_chacha20_init(&ctx, key, NULL, 12u, 0u)
               == AEAD_ERR_NONCE_LEN);
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 0u, 0u)
               == AEAD_ERR_NONCE_LEN);
    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 16u, 0u)
               == AEAD_ERR_NONCE_LEN);

    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 12u, 0u) == AEAD_OK);
    AEAD_CHECK(aead_chacha20_update(&ctx, NULL, 1u, buf, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_chacha20_update(&ctx, buf, 1u, NULL, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_chacha20_update(&ctx, buf, 32u, buf, 16u)
               == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_chacha20_update(&ctx, buf, 32u, buf + 1, sizeof(buf) - 1u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_chacha20_keystream(&ctx, buf, 32u, 16u)
               == AEAD_ERR_BUFFER_TOO_SMALL);
    /* len == 0 is a no-op that accepts NULL. */
    AEAD_CHECK(aead_chacha20_update(&ctx, NULL, 0u, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_chacha20_keystream(&ctx, NULL, 0u, 0u) == AEAD_OK);
    /* A corrupt context is rejected. */
    {
        aead_chacha20_ctx bad;

        memset(&bad, 0, sizeof(bad));
        AEAD_CHECK(aead_chacha20_update(&bad, buf, 1u, buf, sizeof(buf))
                   == AEAD_ERR_CTX_CORRUPT);
        AEAD_CHECK(aead_chacha20_keystream(&bad, buf, 1u, sizeof(buf))
                   == AEAD_ERR_CTX_CORRUPT);
    }
    aead_chacha20_clear(&ctx);
    /* clear is idempotent and NULL-safe. */
    aead_chacha20_clear(&ctx);
    aead_chacha20_clear(NULL);
}

AEAD_TEST(api_hchacha20)
{
    uint8_t key[32];
    uint8_t nonce[16];
    uint8_t want[32];
    uint8_t sub[32];
    uint8_t sub2[32];
    uint8_t both[64];

    AEAD_CHECK(dec(HCH_KEY, key, sizeof(key)) == 32u);
    AEAD_CHECK(dec(HCH_NONCE, nonce, sizeof(nonce)) == 16u);
    AEAD_CHECK(dec(HCH_SUB, want, sizeof(want)) == 32u);

    memset(sub, 0, sizeof(sub));
    AEAD_CHECK(aead_hchacha20(key, nonce, sub) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(sub, want, 32u);

    AEAD_CHECK(aead_hchacha20(NULL, nonce, sub) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_hchacha20(key, NULL, sub) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_hchacha20(key, nonce, NULL) == AEAD_ERR_NULL_PTR);

    /* Overlap with key or nonce is refused. */
    AEAD_CHECK(aead_hchacha20(key, nonce, key) == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_hchacha20(key, nonce, nonce) == AEAD_ERR_OVERLAP);

    /* Both halves of a single buffer, computed sequentially, stay correct. */
    memcpy(both, key, 32u);
    memcpy(both + 32u, nonce, 16u);
    AEAD_CHECK(aead_hchacha20(both, both + 32u, sub2) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(sub2, want, 32u);
}

AEAD_TEST(api_xchacha20_vectors)
{
    uint8_t key[32];
    uint8_t nonce[24];
    uint8_t want0[64];
    uint8_t want1[64];
    uint8_t out[64];
    aead_chacha20_ctx ctx;

    AEAD_CHECK(dec(XA_KEY, key, sizeof(key)) == 32u);
    AEAD_CHECK(dec(XA_NONCE, nonce, sizeof(nonce)) == 24u);
    AEAD_CHECK(dec(XA_KS0, want0, sizeof(want0)) == 64u);
    AEAD_CHECK(dec(XA_KS1, want1, sizeof(want1)) == 64u);

    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 24u, 0u) == AEAD_OK);
    memset(out, 0, sizeof(out));
    AEAD_CHECK(aead_chacha20_keystream(&ctx, out, 64u, sizeof(out))
               == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, want0, 64u);

    AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, 24u, 1u) == AEAD_OK);
    memset(out, 0, sizeof(out));
    AEAD_CHECK(aead_chacha20_keystream(&ctx, out, 64u, sizeof(out))
               == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, want1, 64u);

    /* A 24-byte-nonce stream must differ from the 12-byte form with the same
     * last 8 nonce bytes: the subkey changes the keystream. */
    {
        uint8_t n12[12];
        uint8_t other[64];

        memset(n12, 0, sizeof(n12));
        memcpy(n12 + 4, nonce + 16, 8u);
        AEAD_CHECK(aead_chacha20_init(&ctx, key, n12, 12u, 0u) == AEAD_OK);
        memset(other, 0, sizeof(other));
        AEAD_CHECK(aead_chacha20_keystream(&ctx, other, 64u, sizeof(other))
                   == AEAD_OK);
        AEAD_CHECK(memcmp(other, want0, 64u) != 0);
    }
    aead_chacha20_clear(&ctx);
}

AEAD_TEST(api_chacha20_kat_file)
{
    /* RFC 8439 2.4.2 as recorded in the shared vector file: this keeps the
     * public API and the generated KAT file from drifting apart. */
    int i;
    int found = 0;

    for (i = 0; i < KAT_CHACHA_COUNT; i++) {
        const kat_chacha_t *v = &kat_chacha[i];
        uint8_t key[32];
        uint8_t nonce[24];
        uint8_t pt[BUF];
        uint8_t want[BUF];
        uint8_t out[BUF];
        size_t klen;
        size_t nlen;
        size_t plen;
        size_t clen;
        unsigned long ctr = 0ul;
        const char *p;
        aead_chacha20_ctx ctx;

        if (v->extra == NULL || v->tag[0] != '\0') {
            continue;              /* AEAD vectors are covered elsewhere */
        }
        p = strstr(v->id, "2.4.2");
        if (p == NULL) {
            continue;
        }
        klen = dec(v->key, key, sizeof(key));
        nlen = dec(v->iv, nonce, sizeof(nonce));
        plen = dec(v->pt, pt, sizeof(pt));
        clen = dec(v->ct, want, sizeof(want));
        if (klen != 32u || nlen != 12u || plen == (size_t)-1 ||
            clen != plen) {
            continue;
        }
        AEAD_CHECK(strstr(v->extra, "counter=1") != NULL);
        ctr = 1ul;
        AEAD_CHECK(aead_chacha20_init(&ctx, key, nonce, nlen, (uint64_t)ctr)
                   == AEAD_OK);
        memset(out, 0, sizeof(out));
        AEAD_CHECK(aead_chacha20_update(&ctx, pt, plen, out, sizeof(out))
                   == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out, want, clen);
        found++;
    }
    AEAD_CHECK_EQ_U64(found, 1);
}
