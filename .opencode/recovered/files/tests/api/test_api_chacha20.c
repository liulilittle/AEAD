/*
 * test_api_chacha20.c -- ChaCha20 / XChaCha20 stream and HChaCha20.
 *
 * Vectors:
 *   - RFC 8439 section 2.4.2 encryption (from tests/vectors/kat_chacha.h),
 *   - RFC 8439 section 2.3.2 block function, which is the only vector here
 *     whose nonce has a non-zero FIRST word (see the comment on it),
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

/*
 * RFC 8439 s.2.3.2 block-function vector: key 00..1f, nonce
 * 000000090000004a00000000, counter 1.  The published array is the BLOCK
 * FUNCTION OUTPUT, i.e. the keystream, so it is compared against a zero
 * plaintext.
 *
 * This vector is here specifically because of the 0x09.  Every other ChaCha20
 * vector in this file -- and RFC 8439 s.2.4.2, the one everybody copies --































































































































































































































































































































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

