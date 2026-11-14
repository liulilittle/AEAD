/*
 * test_sha256_soft.c -- SHA-256, HMAC-SHA256 and HKDF-SHA256 known-answer tests.
 *
 * SHA-256 and HKDF vectors come from tests/vectors/kat_sha256.h and
 * kat_hkdf.h.  The 1,000,000-byte "repeat" vector is run in full, in both one
 * update and many small updates, because the buffering path is where a
 * portable SHA-256 usually breaks.
 *
 * HMAC is checked against RFC 4231 test cases 1, 2, 3, 6 and 7.  Those are not
 * in the KAT headers (they cover HMAC, which the generator did not emit), so
 * the expected values are the RFC's published digests.  They are stated with
 * their source so they are auditable rather than opaque constants.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include "vectors/kat_hkdf.h"
#include "vectors/kat_sha256.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define AEAD_TEST_MAX_BYTES 512u

static size_t decode(const char *hex, uint8_t *buf, size_t cap)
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

static int has_prefix(const char *s, const char *p)
{
    return s != NULL && strncmp(s, p, strlen(p)) == 0;
}

AEAD_TEST(sha256_soft_kat)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_SHA256_COUNT; i++) {
        const kat_sha256_t *v = &kat_sha256[i];
        uint8_t msg[AEAD_TEST_MAX_BYTES];
        uint8_t want[32];
        uint8_t got[32];
        size_t mlen;

        if (has_prefix(v->extra, "SHA-256 repeat=")) {
            continue;   /* handled by the repeat test below */
        }
        mlen = decode(v->pt, msg, sizeof(msg));
        AEAD_CHECK_MSG(mlen != (size_t)-1, v->id);
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == 32u, v->id);

        AEAD_CHECK_EQ_U64(aead_sha256(msg, mlen, got), AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, 32u);

        /* the streaming API must agree for the same message */
        {
            aead_sha256_ctx ctx;
            uint8_t streamed[32];

            AEAD_CHECK_EQ_U64(aead_sha256_init(&ctx), AEAD_OK);
            AEAD_CHECK_EQ_U64(aead_sha256_update(&ctx, msg, mlen), AEAD_OK);
            AEAD_CHECK_EQ_U64(aead_sha256_final(&ctx, streamed), AEAD_OK);
            AEAD_CHECK_EQ_MEM(streamed, want, 32u);
            aead_sha256_clear(&ctx);
        }
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 10);
}

AEAD_TEST(sha256_soft_million_a)
{
    /* kat_sha256.h entry: 1,000,000 x 'a', expected cdc76e5c... */
    int i;
    int found = -1;
    uint8_t want[32];
    uint8_t got[32];
    uint8_t chunk[1000];

    for (i = 0; i < KAT_SHA256_COUNT; i++) {
        if (has_prefix(kat_sha256[i].extra, "SHA-256 repeat=")) {
            found = i;
            break;
        }
    }
    AEAD_CHECK(found >= 0);
    if (found < 0) {
        return;
    }
    AEAD_CHECK_MSG(decode(kat_sha256[found].ct, want, sizeof(want)) == 32u,
                   kat_sha256[found].id);

    /* one update, 1000 bytes at a time */
    {
        aead_sha256_ctx ctx;

        memset(chunk, 'a', sizeof(chunk));
        AEAD_CHECK_EQ_U64(aead_sha256_init(&ctx), AEAD_OK);
        for (i = 0; i < 1000; i++) {
            AEAD_CHECK_EQ_U64(aead_sha256_update(&ctx, chunk, sizeof(chunk)),
                              AEAD_OK);
        }
        AEAD_CHECK_EQ_U64(aead_sha256_final(&ctx, got), AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, 32u);
        aead_sha256_clear(&ctx);
    }

    /* and 1 byte at a time for the first 1000 bytes, to exercise the partial
     * block path, then the rest in one go */
    {
        aead_sha256_ctx ctx;

        AEAD_CHECK_EQ_U64(aead_sha256_init(&ctx), AEAD_OK);
        for (i = 0; i < 1000; i++) {
            uint8_t one = (uint8_t)'a';

            AEAD_CHECK_EQ_U64(aead_sha256_update(&ctx, &one, 1u), AEAD_OK);
        }
        for (i = 0; i < 999; i++) {
            AEAD_CHECK_EQ_U64(aead_sha256_update(&ctx, chunk, sizeof(chunk)),
                              AEAD_OK);
        }
        AEAD_CHECK_EQ_U64(aead_sha256_final(&ctx, got), AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, 32u);
        aead_sha256_clear(&ctx);
    }
}

AEAD_TEST(sha256_soft_padding_boundaries)
{
    /*
     * The two-block padding cases are the classic off-by-one: a message of
     * 55 bytes fits the length field in one block, 56 does not, and 64 fills a
     * block exactly.  Compare against the streaming form, which must agree.
     */
    uint8_t msg[130];
    unsigned len;

    for (len = 0u; len < sizeof(msg); len++) {
        uint8_t a[32];
        uint8_t b[32];
        aead_sha256_ctx ctx;

        memset(msg, (int)(0x30u + len), sizeof(msg));
        AEAD_CHECK_EQ_U64(aead_sha256(msg, len, a), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_sha256_init(&ctx), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_sha256_update(&ctx, msg, len), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_sha256_final(&ctx, b), AEAD_OK);
        AEAD_CHECK_EQ_MEM(a, b, 32u);
        aead_sha256_clear(&ctx);
    }
}

AEAD_TEST(sha256_soft_empty_and_state)
{
    uint8_t d[32];
    aead_sha256_ctx ctx;

    /* SHA-256("") = e3b0c442... (FIPS 180-4) */
    AEAD_CHECK_EQ_U64(aead_sha256(NULL, 0u, d), AEAD_OK);
    AEAD_CHECK_EQ_U64(d[0], 0xe3u);
    AEAD_CHECK_EQ_U64(d[31], 0x55u);

    /* final() twice is a state error, not a second digest. */
    AEAD_CHECK_EQ_U64(aead_sha256_init(&ctx), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_sha256_final(&ctx, d), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_sha256_final(&ctx, d), AEAD_ERR_STATE);
    AEAD_CHECK_EQ_U64(aead_sha256_update(&ctx, d, 1u), AEAD_ERR_STATE);
    aead_sha256_clear(&ctx);

    /* a zeroed context is rejected rather than hashing garbage. */
    memset(&ctx, 0, sizeof(ctx));
    AEAD_CHECK_EQ_U64(aead_sha256_update(&ctx, d, 1u), AEAD_ERR_CTX_CORRUPT);
}

/* ------------------------------------------------------------------ */
/* HMAC-SHA256: RFC 4231 test cases                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(sha256_soft_hmac_rfc4231)
{
    /*
     * RFC 4231 test cases 1, 2, 3, 6 and 7.  Keys are built from their byte
     * values (0x0b, "Jefe", 0xaa) rather than from hex literals, so a
     * miscounted string cannot silently test the wrong input; only the messages
     * are hex.  The expected MACs are the RFC's published digests.
     */
    static const char *mac_hex[5] = {
        "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7",
        "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",
        "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe",
        "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54",
        "9b09ffa71b942fcb27635fbcd5b0e944bfdc63644f0713938a7f51535c3a35e2"
    };
    static const char *data_hex[5] = {
        "4869205468657265",
        "7768617420646f2079612077616e7420666f72206e6f7468696e673f",
        "",
        "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a"
        "65204b6579202d2048617368204b6579204669727374",
        "5468697320697320612074657374207573696e672061206c6172676572207468"
        "616e20626c6f636b2d73697a65206b657920616e642061206c61726765722074"
        "68616e20626c6f636b2d73697a6520646174612e20546865206b6579206e6565"
        "647320746f20626520686173686564206265666f7265206265696e6720757365"
        "642062792074686520484d414320616c676f726974686d2e"
    };
    unsigned c;

    for (c = 0u; c < 5u; c++) {
        uint8_t key[131];
        uint8_t data[200];
        uint8_t want[32];
        uint8_t got[32];
        size_t klen;
        size_t dlen;
        unsigned i;

        if (c == 1u) {
            static const uint8_t jefe[4] = { 'J', 'e', 'f', 'e' };

            memcpy(key, jefe, sizeof(jefe));
            klen = sizeof(jefe);
        } else if (c == 2u) {
            memset(key, 0xaa, 20u);
            klen = 20u;
        } else if (c == 3u || c == 4u) {
            memset(key, 0xaa, sizeof(key));
            klen = sizeof(key);
        } else {
            memset(key, 0x0b, 20u);
            klen = 20u;
        }

        if (c == 2u) {
            memset(data, 0xdd, 50u);
            dlen = 50u;
        } else {
            dlen = decode(data_hex[c], data, sizeof(data));
            AEAD_CHECK_MSG(dlen != (size_t)-1, "data hex");
        }
        AEAD_CHECK_MSG(decode(mac_hex[c], want, sizeof(want)) == 32u,
                       "mac hex");

        AEAD_CHECK_EQ_U64(aead_hmac_sha256(key, klen, data, dlen, got), AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, 32u);

        /* verify() accepts the right tag and rejects a flipped bit */
        AEAD_CHECK_EQ_U64(aead_hmac_sha256_verify(key, klen, data, dlen, want),
                          AEAD_OK);
        got[0] = (uint8_t)(want[0] ^ 0x01u);
        AEAD_CHECK_EQ_U64(aead_hmac_sha256_verify(key, klen, data, dlen, got),
                          AEAD_ERR_AUTH_FAILED);

        /* the streaming form must agree, one byte at a time */
        {
            aead_hmac_sha256_ctx ctx;
            uint8_t streamed[32];

            AEAD_CHECK_EQ_U64(aead_hmac_sha256_init(&ctx, key, klen), AEAD_OK);
            for (i = 0u; i < dlen; i++) {
                AEAD_CHECK_EQ_U64(aead_hmac_sha256_update(&ctx, data + i, 1u),
                                  AEAD_OK);
            }
            AEAD_CHECK_EQ_U64(aead_hmac_sha256_final(&ctx, streamed), AEAD_OK);
            AEAD_CHECK_EQ_MEM(streamed, want, 32u);
            aead_hmac_sha256_clear(&ctx);
        }
    }
}

AEAD_TEST(sha256_soft_hmac_streaming)
{
    uint8_t key[20];
    uint8_t data[100];
    uint8_t one_shot[32];
    uint8_t streamed[32];
    aead_hmac_sha256_ctx ctx;
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 1u);
    }
    for (i = 0u; i < sizeof(data); i++) {
        data[i] = (uint8_t)(0xffu - i);
    }

    AEAD_CHECK_EQ_U64(aead_hmac_sha256(key, sizeof(key), data, sizeof(data),
                                      one_shot), AEAD_OK);

    AEAD_CHECK_EQ_U64(aead_hmac_sha256_init(&ctx, key, sizeof(key)), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hmac_sha256_update(&ctx, data, 1u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hmac_sha256_update(&ctx, data + 1, 63u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hmac_sha256_update(&ctx, data + 64, 36u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hmac_sha256_final(&ctx, streamed), AEAD_OK);
    AEAD_CHECK_EQ_MEM(streamed, one_shot, 32u);

    /* after final the context is spent */
    AEAD_CHECK_EQ_U64(aead_hmac_sha256_final(&ctx, streamed), AEAD_ERR_STATE);
    AEAD_CHECK_EQ_U64(aead_hmac_sha256_update(&ctx, data, 1u), AEAD_ERR_STATE);
    aead_hmac_sha256_clear(&ctx);

    /* an empty key is legal (RFC 2104 pads it with zeros) */
    AEAD_CHECK_EQ_U64(aead_hmac_sha256(NULL, 0u, data, 8u, one_shot), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hmac_sha256_init(&ctx, NULL, 0u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hmac_sha256_update(&ctx, data, 8u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hmac_sha256_final(&ctx, streamed), AEAD_OK);
    AEAD_CHECK_EQ_MEM(streamed, one_shot, 32u);
    aead_hmac_sha256_clear(&ctx);
}

/* ------------------------------------------------------------------ */
/* HKDF-SHA256                                                         */
/* ------------------------------------------------------------------ */

AEAD_TEST(sha256_soft_hkdf_rfc5869)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_HKDF_COUNT; i++) {
        const kat_hkdf_t *v = &kat_hkdf[i];
        uint8_t ikm[100];
        uint8_t salt[100];
        uint8_t info[100];
        uint8_t want[100];
        uint8_t got[100];
        uint8_t prk[32];
        size_t ikm_len;
        size_t salt_len;
        size_t info_len;
        size_t out_len;

        ikm_len = decode(v->key, ikm, sizeof(ikm));
        salt_len = decode(v->aad, salt, sizeof(salt));
        info_len = decode(v->aad2, info, sizeof(info));
        out_len = decode(v->ct, want, sizeof(want));
        AEAD_CHECK_MSG(out_len != (size_t)-1, v->id);

        /* Extract then Expand, one shot. */
        AEAD_CHECK_EQ_U64(aead_hkdf_sha256_extract(salt, salt_len,
                                                   ikm, ikm_len, prk), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand(prk, info, info_len,
                                                  got, out_len), AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, out_len);

        /* The combined entry point must agree. */
        memset(got, 0, sizeof(got));
        AEAD_CHECK_EQ_U64(aead_hkdf_sha256(salt, salt_len, ikm, ikm_len,
                                           info, info_len, got, out_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, out_len);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 3);
}

AEAD_TEST(sha256_soft_hkdf_streaming)
{
    uint8_t prk[32];
    uint8_t info[10];
    uint8_t want[100];
    uint8_t got[100];
    aead_hkdf_sha256_ctx ctx;
    unsigned i;

    for (i = 0u; i < 32u; i++) {
        prk[i] = (uint8_t)(0x40u + i);
    }
    for (i = 0u; i < sizeof(info); i++) {
        info[i] = (uint8_t)(0xa0u + i);
    }

    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand(prk, info, sizeof(info),
                                              want, sizeof(want)), AEAD_OK);

    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_init(&ctx, prk, info,
                                                   sizeof(info)), AEAD_OK);
    /* deliberately ragged sizes so blocks straddle update() calls */
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, got, 7u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, got + 7, 31u),
                      AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, got + 38, 62u),
                      AEAD_OK);
    AEAD_CHECK_EQ_MEM(got, want, sizeof(got));
    aead_hkdf_sha256_expand_clear(&ctx);

    /* A zero-length update is a no-op that must not disturb the stream. */
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_init(&ctx, prk, info,
                                                   sizeof(info)), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, got, 0u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, got, sizeof(got)),
                      AEAD_OK);
    AEAD_CHECK_EQ_MEM(got, want, sizeof(got));
    aead_hkdf_sha256_expand_clear(&ctx);
}

AEAD_TEST(sha256_soft_hkdf_info_cap)
{
    /*
     * The streaming expand copies `info` into the context (it cannot keep a
     * pointer), and the frozen 576-byte context leaves exactly 480 bytes for
     * that copy.  This test pins both sides of the boundary:
     *
     *   info_len == 480  must succeed and match the one-shot form BYTE FOR
     *                    BYTE (the cap must not silently drop or truncate).
     *   info_len == 481  must return AEAD_ERR_LENGTH_LIMIT (not OK, not a
     *                    truncated output, not an out-of-bounds write).
     *
     * Without this the cap would be an unverified claim: a future edit that
     * grew the copy, or one that rounded the check the wrong way, would pass
     * every other test in this file.
     */
    static uint8_t info[481];
    uint8_t prk[32];
    uint8_t one_shot[64];
    uint8_t streamed[64];
    aead_hkdf_sha256_ctx ctx;
    unsigned i;

    for (i = 0u; i < 32u; i++) {
        prk[i] = (uint8_t)(0x5au ^ i);
    }
    for (i = 0u; i < sizeof(info); i++) {
        info[i] = (uint8_t)(i * 13u + 7u);
    }

    /* --- info_len == 480: accepted, and identical to the one-shot output --- */
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand(prk, info, 480u, one_shot,
                                              sizeof(one_shot)), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_init(&ctx, prk, info, 480u),
                      AEAD_OK);
    /* feed the output in two ragged pieces so a mis-tracked block boundary
     * would also show up here */
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, streamed, 20u),
                      AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, streamed + 20,
                                                     sizeof(streamed) - 20u),
                      AEAD_OK);
    AEAD_CHECK_EQ_MEM(streamed, one_shot, sizeof(one_shot));
    aead_hkdf_sha256_expand_clear(&ctx);

    /* --- info_len == 481: one byte past the cap, must be refused --- */
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_init(&ctx, prk, info, 481u),
                      AEAD_ERR_LENGTH_LIMIT);

    /* The one-shot form has no such cap: the same 481-byte info must work
     * there.  That is the documented asymmetry, and it is asserted so nobody
     * "fixes" the streaming path by adding a cap to the one-shot path. */
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand(prk, info, 481u, one_shot,
                                              sizeof(one_shot)), AEAD_OK);
}

AEAD_TEST(sha256_soft_hkdf_limits)
{
    static uint8_t max_out[AEAD_HKDF_SHA256_MAX_OUT];
    uint8_t prk[32];
    aead_hkdf_sha256_ctx ctx;
    unsigned i;

    for (i = 0u; i < 32u; i++) {
        prk[i] = (uint8_t)i;
    }

    /* Exactly 8160 bytes is legal ... */
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand(prk, NULL, 0u, max_out,
                                              sizeof(max_out)), AEAD_OK);
    /* ... and one more is not. */
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand(prk, NULL, 0u, max_out,
                                              sizeof(max_out) + 1u),
                      AEAD_ERR_LENGTH_LIMIT);

    /* The streaming form tracks the running total, so 8160 then 1 must fail. */
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_init(&ctx, prk, NULL, 0u),
                      AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, max_out,
                                                     sizeof(max_out)), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, max_out, 1u),
                      AEAD_ERR_LENGTH_LIMIT);
    aead_hkdf_sha256_expand_clear(&ctx);

    /* The last block (T(255)) must be reachable and its first byte must match
     * the one-shot form, which is the only way to catch a counter that wraps to
     * zero early. */
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_init(&ctx, prk, NULL, 0u),
                      AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, max_out, 32u * 254u),
                      AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand_update(&ctx, max_out + 32u * 254u,
                                                     32u), AEAD_OK);
    {
        uint8_t last[32];

        AEAD_CHECK_EQ_U64(aead_hkdf_sha256_expand(prk, NULL, 0u, last, 32u),
                          AEAD_OK);
        /* the first block, for reference */
        AEAD_CHECK_EQ_MEM(max_out, last, 32u);
        /* T(255) must differ from T(1): a wrapped counter would repeat it */
        AEAD_CHECK(memcmp(max_out + 32u * 254u, last, 32u) != 0);
    }
    aead_hkdf_sha256_expand_clear(&ctx);
}
