/*
 * test_api_poly1305.c -- Poly1305 streaming, one-shot and verify.
 *
 * Vectors: RFC 8439 section 2.5.2 plus the OpenSSL cross-checked rows in
 * tests/vectors/kat_poly1305.h.  Coverage: every row of that file, segmentation
 * invariance (1/3/7/15/16/17/64-byte fragments), tamper rejection, final()
 * latching, and clear() semantics.
 */
#include "runner.h"
#include "hexio.h"

#include <aead/aead.h>

#include "vectors/kat_poly1305.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define BUF 256u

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

AEAD_TEST(api_poly1305_kats)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_POLY1305_COUNT; i++) {
        const kat_poly1305_t *v = &kat_poly1305[i];
        uint8_t key[32];
        uint8_t msg[BUF];
        uint8_t want[16];
        uint8_t tag[16];
        uint8_t ref[16];
        size_t klen;
        size_t mlen;
        size_t tlen;
        aead_poly1305_ctx ctx;

        klen = dec(v->key, key, sizeof(key));
        mlen = dec(v->pt, msg, sizeof(msg));
        tlen = dec(v->ct, want, sizeof(want));
        if (klen != 32u || mlen == (size_t)-1 || tlen != 16u) {
            AEAD_CHECK_MSG(0, v->id);
            continue;
        }

        /* One-shot. */
        memset(tag, 0, sizeof(tag));
        AEAD_CHECK_MSG(aead_poly1305(key, mlen == 0u ? NULL : msg, mlen, tag)
                       == AEAD_OK, v->id);
        AEAD_CHECK_MSG(memcmp(tag, want, 16u) == 0, v->id);

        /* Streaming in one call. */
        AEAD_CHECK(aead_poly1305_init(&ctx, key) == AEAD_OK);
        AEAD_CHECK(aead_poly1305_update(&ctx, mlen == 0u ? NULL : msg, mlen)
                   == AEAD_OK);
        memset(ref, 0, sizeof(ref));
        AEAD_CHECK(aead_poly1305_final(&ctx, ref) == AEAD_OK);
        AEAD_CHECK_MSG(memcmp(ref, want, 16u) == 0, v->id);
        aead_poly1305_clear(&ctx);

        /* verify() accepts the right tag and rejects a flipped bit. */
        AEAD_CHECK(aead_poly1305_verify(key, mlen == 0u ? NULL : msg, mlen,
                                        want) == AEAD_OK);
        memcpy(ref, want, 16u);
        ref[0] ^= 0x01u;
        AEAD_CHECK(aead_poly1305_verify(key, mlen == 0u ? NULL : msg, mlen,
                                        ref) == AEAD_ERR_AUTH_FAILED);
        memcpy(ref, want, 16u);
        ref[15] ^= 0x80u;
        AEAD_CHECK(aead_poly1305_verify(key, mlen == 0u ? NULL : msg, mlen,
                                        ref) == AEAD_ERR_AUTH_FAILED);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, KAT_POLY1305_COUNT);
}

AEAD_TEST(api_poly1305_segmentation_invariance)
{
    static const size_t frags[] = { 1u, 3u, 7u, 15u, 16u, 17u, 64u };
    int i;

    for (i = 0; i < KAT_POLY1305_COUNT; i++) {
        const kat_poly1305_t *v = &kat_poly1305[i];
        uint8_t key[32];
        uint8_t msg[BUF];
        uint8_t want[16];
        size_t klen;
        size_t mlen;
        size_t f;

        klen = dec(v->key, key, sizeof(key));
        mlen = dec(v->pt, msg, sizeof(msg));
        if (klen != 32u || mlen == (size_t)-1 ||
            dec(v->ct, want, sizeof(want)) != 16u) {
            continue;
        }
        for (f = 0u; f < sizeof(frags) / sizeof(frags[0]); f++) {
            size_t step = frags[f];
            size_t off = 0u;
            uint8_t tag[16];
            aead_poly1305_ctx ctx;

            AEAD_CHECK(aead_poly1305_init(&ctx, key) == AEAD_OK);
            while (off < mlen) {
                size_t n = mlen - off;

                if (n > step) {
                    n = step;
                }
                AEAD_CHECK(aead_poly1305_update(&ctx, msg + off, n) == AEAD_OK);
                off += n;
            }
            memset(tag, 0, sizeof(tag));
            AEAD_CHECK(aead_poly1305_final(&ctx, tag) == AEAD_OK);
            AEAD_CHECK_MSG(memcmp(tag, want, 16u) == 0, v->id);
            aead_poly1305_clear(&ctx);
        }
    }
}

/*
 * The public API takes an AVX-512 IFMA bulk path for runs of whole 8-block
 * groups once the message reaches 512 bytes (src/modes/aead_poly1305.c).  The
 * vectors above are all <= 256 bytes, so they never reach it.  This test pins
 * the bulk path against the pure scalar path by comparing a one-shot over a
 * large message (which enters the kernel) with the same message fed one byte
 * at a time (no update ever has a whole group to hand over), across the
 * threshold and the group / four-group boundaries.
 */
AEAD_TEST(api_poly1305_bulk_path_consistency)
{
    static const size_t lens[] = {
        511u, 512u, 513u, 1023u, 1024u, 1025u, 2048u, 4096u, 8191u, 8192u,
        8193u, 65535u, 65536u, 65537u
    };
    static uint8_t msg[65537u];
    uint8_t key[32];
    size_t i;

    for (i = 0u; i < sizeof(msg); i++) {
        msg[i] = (uint8_t)(i * 131u + 17u);
    }
    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 7u + 3u);
    }

    for (i = 0u; i < sizeof(lens) / sizeof(lens[0]); i++) {
        size_t len = lens[i];
        uint8_t one[16];
        uint8_t scalar[16];
        uint8_t frag[16];
        aead_poly1305_ctx ctx;
        size_t off;

        AEAD_CHECK(aead_poly1305(key, msg, len, one) == AEAD_OK);

        /* One byte per update: no update ever sees a full group. */
        AEAD_CHECK(aead_poly1305_init(&ctx, key) == AEAD_OK);
        off = 0u;
        while (off < len) {
            AEAD_CHECK(aead_poly1305_update(&ctx, msg + off, 1u) == AEAD_OK);
            off++;
        }
        memset(scalar, 0, sizeof(scalar));
        AEAD_CHECK(aead_poly1305_final(&ctx, scalar) == AEAD_OK);
        aead_poly1305_clear(&ctx);
        AEAD_CHECK_MSG(memcmp(one, scalar, 16u) == 0,
                       "bulk path must match the scalar path");

        /* 48-byte fragments: crosses block and group boundaries unevenly. */
        AEAD_CHECK(aead_poly1305_init(&ctx, key) == AEAD_OK);
        off = 0u;
        while (off < len) {
            size_t n = len - off;

            if (n > 48u) {
                n = 48u;
            }
            AEAD_CHECK(aead_poly1305_update(&ctx, msg + off, n) == AEAD_OK);
            off += n;
        }
        memset(frag, 0, sizeof(frag));
        AEAD_CHECK(aead_poly1305_final(&ctx, frag) == AEAD_OK);
        aead_poly1305_clear(&ctx);
        AEAD_CHECK_MSG(memcmp(one, frag, 16u) == 0,
                       "fragmented bulk path must match one-shot");
    }
}

AEAD_TEST(api_poly1305_state_rules)
{
    uint8_t key[32];
    uint8_t msg[32];
    uint8_t tag[16];
    uint8_t tag2[16];
    aead_poly1305_ctx ctx;

    memset(key, 0x11, sizeof(key));
    memset(msg, 0x22, sizeof(msg));

    AEAD_CHECK(aead_poly1305_init(&ctx, key) == AEAD_OK);
    AEAD_CHECK(aead_poly1305_update(&ctx, msg, 16u) == AEAD_OK);
    AEAD_CHECK(aead_poly1305_update(&ctx, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_poly1305_final(&ctx, tag) == AEAD_OK);

    /* After final: update and a second final are AEAD_ERR_STATE. */
    AEAD_CHECK(aead_poly1305_update(&ctx, msg, 1u) == AEAD_ERR_STATE);
    AEAD_CHECK(aead_poly1305_update(&ctx, NULL, 0u) == AEAD_ERR_STATE);
    AEAD_CHECK(aead_poly1305_final(&ctx, tag2) == AEAD_ERR_STATE);

    /* final() does not wipe the context, so clear() is what erases it; after
     * clear a zeroed context reports CTX_CORRUPT. */
    aead_poly1305_clear(&ctx);
    AEAD_CHECK(aead_poly1305_update(&ctx, msg, 1u) == AEAD_ERR_CTX_CORRUPT);
    AEAD_CHECK(aead_poly1305_final(&ctx, tag2) == AEAD_ERR_CTX_CORRUPT);
    aead_poly1305_clear(&ctx);
    aead_poly1305_clear(NULL);

    /* Re-init after clear starts a fresh message. */
    AEAD_CHECK(aead_poly1305_init(&ctx, key) == AEAD_OK);
    AEAD_CHECK(aead_poly1305_update(&ctx, msg, 16u) == AEAD_OK);
    memset(tag2, 0, sizeof(tag2));
    AEAD_CHECK(aead_poly1305_final(&ctx, tag2) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(tag, tag2, 16u);
    aead_poly1305_clear(&ctx);
}

AEAD_TEST(api_poly1305_errors)
{
    uint8_t key[32];
    uint8_t msg[16];
    uint8_t tag[16];
    aead_poly1305_ctx ctx;

    memset(key, 0x33, sizeof(key));
    memset(msg, 0x44, sizeof(msg));
    memset(tag, 0, sizeof(tag));

    AEAD_CHECK(aead_poly1305_init(NULL, key) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_poly1305_init(&ctx, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_poly1305(NULL, msg, 16u, tag) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_poly1305(key, msg, 16u, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_poly1305(key, NULL, 1u, tag) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_poly1305_verify(key, msg, 16u, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_poly1305_verify(NULL, msg, 16u, tag) == AEAD_ERR_NULL_PTR);

    AEAD_CHECK(aead_poly1305_init(&ctx, key) == AEAD_OK);
    AEAD_CHECK(aead_poly1305_update(&ctx, NULL, 1u) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_poly1305_final(&ctx, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_poly1305_final(NULL, tag) == AEAD_ERR_NULL_PTR);

    /* A corrupt context is rejected by every entry point. */
    memset(&ctx, 0, sizeof(ctx));
    AEAD_CHECK(aead_poly1305_update(&ctx, msg, 1u) == AEAD_ERR_CTX_CORRUPT);
    AEAD_CHECK(aead_poly1305_final(&ctx, tag) == AEAD_ERR_CTX_CORRUPT);
}

AEAD_TEST(api_poly1305_length_encoding)
{
    /* The 16-byte block with the high bit is what makes "a" and "a\x00"
     * different messages.  If the padding bit or the block boundary were
     * wrong, these two would collide. */
    uint8_t key[32];
    uint8_t a[1];
    uint8_t b[2];
    uint8_t ta[16];
    uint8_t tb[16];

    memset(key, 0x55, sizeof(key));
    a[0] = 0x61u;
    b[0] = 0x61u;
    b[1] = 0x00u;

    AEAD_CHECK(aead_poly1305(key, a, 1u, ta) == AEAD_OK);
    AEAD_CHECK(aead_poly1305(key, b, 2u, tb) == AEAD_OK);
    AEAD_CHECK(memcmp(ta, tb, 16u) != 0);

    /* The all-zero key makes the tag equal to s for every message, which is a
     * cheap check that the r limb setup cannot leak into the pad. */
    memset(key, 0, sizeof(key));
    memset(a, 0, sizeof(a));
    AEAD_CHECK(aead_poly1305(key, a, 1u, ta) == AEAD_OK);
    {
        size_t i;

        for (i = 0u; i < 16u; i++) {
            AEAD_CHECK(ta[i] == 0u);
        }
    }
}
