/*
 * test_chacha_soft.c -- ChaCha20, HChaCha20 and Poly1305 known-answer tests.
 *
 * Vectors come from tests/vectors/kat_chacha.h (RFC 8439, RFC 7539 and
 * draft-irtf-cfrg-xchacha-03) and kat_poly1305.h.
 *
 * The 12-byte-nonce vectors are run through the IETF block function; the
 * 24-byte XChaCha vectors are checked by running HChaCha20 to obtain the
 * subkey and then the IETF layout with the remaining 8 nonce bytes prefixed by
 * four zero bytes, which is exactly what the header specifies.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include "vectors/kat_chacha.h"
#include "vectors/kat_poly1305.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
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

/* Parse "counter=N" out of `extra`; returns 0 when absent. */
static uint32_t parse_counter(const char *extra)
{
    const char *p;

    if (extra == NULL) {
        return 0u;
    }
    p = strstr(extra, "counter=");
    if (p == NULL) {
        return 0u;
    }
    return (uint32_t)strtoul(p + 8, NULL, 10);
}

/* ------------------------------------------------------------------ */
/* Raw block vectors                                                   */
/* ------------------------------------------------------------------ */

AEAD_TEST(chacha_soft_block_vectors)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_CHACHA_COUNT; i++) {
        const kat_chacha_t *v = &kat_chacha[i];
        uint8_t key[32];
        uint8_t nonce[12];
        uint8_t want[64];
        uint8_t got[64];
        size_t klen;
        size_t nlen;
        size_t clen;

        /* Only the "block vector" entries carry a 64-byte keystream and a
         * counter in `extra`; the AEAD entries are covered separately. */
        if (!has_prefix(v->extra, "counter=")) {
            continue;
        }
        if (v->pt == NULL || strlen(v->pt) != 128u) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        nlen = decode(v->iv, nonce, sizeof(nonce));
        clen = decode(v->ct, want, sizeof(want));
        AEAD_CHECK_MSG(klen == 32u, v->id);
        AEAD_CHECK_MSG(nlen == 12u, v->id);
        AEAD_CHECK_MSG(clen == 64u, v->id);

        aead_chacha20_block_ietf(got, key, nonce, parse_counter(v->extra));
        AEAD_CHECK_EQ_MEM(got, want, 64u);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 7);
}

/* ------------------------------------------------------------------ */
/* Encryption vectors (keystream XORed with a real message)            */
/* ------------------------------------------------------------------ */

AEAD_TEST(chacha_soft_encryption_vectors)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_CHACHA_COUNT; i++) {
        const kat_chacha_t *v = &kat_chacha[i];
        uint8_t key[32];
        uint8_t nonce[12];
        uint8_t pt[AEAD_TEST_MAX_BYTES];
        uint8_t want[AEAD_TEST_MAX_BYTES];
        uint8_t got[AEAD_TEST_MAX_BYTES];
        size_t klen;
        size_t nlen;
        size_t plen;
        size_t clen;

        if (!has_prefix(v->extra, "counter=")) {
            continue;
        }
        if (v->pt == NULL || strlen(v->pt) <= 128u) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        nlen = decode(v->iv, nonce, sizeof(nonce));
        plen = decode(v->pt, pt, sizeof(pt));
        clen = decode(v->ct, want, sizeof(want));
        AEAD_CHECK_MSG(klen == 32u, v->id);
        AEAD_CHECK_MSG(nlen == 12u, v->id);
        AEAD_CHECK_MSG(plen == clen, v->id);

        aead_chacha20_xor(got, pt, plen, key, nonce, parse_counter(v->extra));
        AEAD_CHECK_EQ_MEM(got, want, plen);

        /* and back again */
        aead_chacha20_xor(got, want, plen, key, nonce, parse_counter(v->extra));
        AEAD_CHECK_EQ_MEM(got, pt, plen);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 3);
}

/* ------------------------------------------------------------------ */
/* XChaCha20 keystream                                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(chacha_soft_xchacha_keystream)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_CHACHA_COUNT; i++) {
        const kat_chacha_t *v = &kat_chacha[i];
        uint8_t key[32];
        uint8_t nonce[24];
        uint8_t subkey[32];
        uint8_t ietf_nonce[12];
        uint8_t want[AEAD_TEST_MAX_BYTES];
        uint8_t got[AEAD_TEST_MAX_BYTES];
        uint8_t zero[AEAD_TEST_MAX_BYTES];
        size_t klen;
        size_t nlen;
        size_t clen;

        if (v->extra == NULL || strcmp(v->extra, "XChaCha20") != 0) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        nlen = decode(v->iv, nonce, sizeof(nonce));
        clen = decode(v->ct, want, sizeof(want));
        AEAD_CHECK_MSG(klen == 32u, v->id);
        AEAD_CHECK_MSG(nlen == 24u, v->id);
        AEAD_CHECK_MSG(clen != (size_t)-1, v->id);

        aead_hchacha20_core(subkey, key, nonce);
        memset(ietf_nonce, 0, 4u);
        memcpy(ietf_nonce + 4u, nonce + 16u, 8u);
        memset(zero, 0, sizeof(zero));

        aead_chacha20_xor(got, zero, clen, subkey, ietf_nonce, 0u);
        AEAD_CHECK_EQ_MEM(got, want, clen);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 1);
}

/* ------------------------------------------------------------------ */
/* Poly1305                                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(chacha_soft_poly1305_vectors)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_CHACHA_COUNT; i++) {
        const kat_chacha_t *v = &kat_chacha[i];
        uint8_t key[32];
        uint8_t msg[AEAD_TEST_MAX_BYTES];
        uint8_t want[16];
        uint8_t got[16];
        size_t klen;
        size_t mlen;

        if (!has_prefix(v->extra, "Poly1305")) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        mlen = decode(v->pt, msg, sizeof(msg));
        AEAD_CHECK_MSG(klen == 32u, v->id);
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == 16u, v->id);

        aead_poly1305_soft(got, key, msg, mlen);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 5);
}

AEAD_TEST(chacha_soft_poly1305_table)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_POLY1305_COUNT; i++) {
        const kat_poly1305_t *v = &kat_poly1305[i];
        uint8_t key[32];
        uint8_t msg[AEAD_TEST_MAX_BYTES];
        uint8_t want[16];
        uint8_t got[16];
        size_t mlen;

        AEAD_CHECK_MSG(decode(v->key, key, sizeof(key)) == 32u, v->id);
        mlen = decode(v->pt, msg, sizeof(msg));
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == 16u, v->id);

        aead_poly1305_soft(got, key, msg, mlen);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 11);
}

/* ------------------------------------------------------------------ */
/* Properties                                                          */
/* ------------------------------------------------------------------ */

AEAD_TEST(chacha_soft_properties)
{
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t djb_nonce[8];
    uint8_t a[128];
    uint8_t b[128];
    uint8_t c[128];
    unsigned i;

    for (i = 0u; i < 32u; i++) {
        key[i] = (uint8_t)i;
    }
    memset(nonce, 7, sizeof(nonce));
    memset(djb_nonce, 9, sizeof(djb_nonce));
    for (i = 0u; i < sizeof(a); i++) {
        a[i] = (uint8_t)(i * 3u);
    }

    /* in-place equals out-of-place */
    memcpy(b, a, sizeof(a));
    aead_chacha20_xor(b, b, sizeof(b), key, nonce, 0u);
    aead_chacha20_xor(c, a, sizeof(a), key, nonce, 0u);
    AEAD_CHECK_EQ_MEM(b, c, sizeof(b));

    /* len 0 writes nothing */
    memcpy(b, a, sizeof(a));
    aead_chacha20_xor(b, a, 0u, key, nonce, 0u);
    AEAD_CHECK_EQ_MEM(b, a, sizeof(a));

    /* the DJB layout with an 8-byte nonce must differ from the IETF one: the
     * counter is 64-bit and the nonce is 64-bit, so the state words differ. */
    {
        uint8_t djb_block[64];
        uint8_t ietf_block[64];

        aead_chacha20_block_djb(djb_block, key, djb_nonce, 0u);
        aead_chacha20_block_ietf(ietf_block, key, nonce, 0u);
        AEAD_CHECK(memcmp(djb_block, ietf_block, 64u) != 0);
    }

    /* HChaCha20 must not overlap its output with either input; the function
     * itself is checked against the RFC vector above, and here we only check
     * that a subkey differs from the key it came from. */
    {
        uint8_t nonce16[16];
        uint8_t sub[32];

        memset(nonce16, 0x42, sizeof(nonce16));
        aead_hchacha20_core(sub, key, nonce16);
        AEAD_CHECK(memcmp(sub, key, 32u) != 0);
    }
}
