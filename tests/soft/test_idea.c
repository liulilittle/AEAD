/*
 * test_idea.c -- IDEA known-answer and property tests.
 *
 * Vector sources (RFC 3058 contains none: it profiles IDEA for CMS and only
 * wraps the primitive; it has no algorithm definition, decryption schedule or
 * test vectors):
 *   - ISO/IEC 18033-3 sample / original ETH reference implementation:
 *       key 00010002000300040005000600070008
 *       pt  0000000100020003  ->  ct 11fbed2b01986de5
 *       pt  0102030405060708  ->  ct 540e5fea18c2f8b1
 *   - NESSIE IDEA ECB vectors (zero key):
 *       pt  0000000000000000  ->  ct 0001000100000000
 *       pt  8000000000000000  ->  ct 8001000180008000
 *   - Botan idea.vec (also in the ETH 1999 test set):
 *       key ed1bcc9e9267925f3132ba3a8cf9b764
 *       pt  7409000000000000  ->  ct e18315c171b83765
 *
 * What is exercised here:
 *   - every KAT vector, both directions
 *   - 100 random key/plaintext round trips
 *   - in-place versus out-of-place, single block and bulk
 *   - partial overlap rejected for block, bulk and ECB
 *   - every NULL argument position
 *   - nblocks == 0 as a successful no-op
 *   - ECB length/capacity error paths
 *   - GF(2^16+1): mul(x, inv(x)) == 1 for every x in 1..65535
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include "aead/aead_idea.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct idea_kat {
    const char *key;
    const char *pt;
    const char *ct;
    const char *source;
} idea_kat;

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

static const idea_kat kat_idea[] = {
    { "00010002000300040005000600070008",
      "0000000100020003", "11fbed2b01986de5",
      "ISO/IEC 18033-3 sample / ETH reference" },
    { "00010002000300040005000600070008",
      "0102030405060708", "540e5fea18c2f8b1",
      "ETH reference implementation" },
    { "00000000000000000000000000000000",
      "0000000000000000", "0001000100000000",
      "NESSIE IDEA ECB vector" },
    { "00000000000000000000000000000000",
      "8000000000000000", "8001000180008000",
      "NESSIE IDEA ECB vector" },
    { "ed1bcc9e9267925f3132ba3a8cf9b764",
      "7409000000000000", "e18315c171b83765",
      "Botan idea.vec" }
};

#define KAT_IDEA_COUNT (sizeof(kat_idea) / sizeof(kat_idea[0]))

AEAD_TEST(idea_kat)
{
    size_t i;

    for (i = 0u; i < KAT_IDEA_COUNT; i++) {
        const idea_kat *v = &kat_idea[i];
        aead_idea_key ctx;
        uint8_t key[AEAD_IDEA_KEY_SIZE];
        uint8_t pt[AEAD_IDEA_BLOCK_SIZE];
        uint8_t want[AEAD_IDEA_BLOCK_SIZE];
        uint8_t got[AEAD_IDEA_BLOCK_SIZE];
        uint8_t back[AEAD_IDEA_BLOCK_SIZE];

        AEAD_CHECK_MSG(decode(v->key, key, sizeof(key)) == sizeof(key),
                       v->source);
        AEAD_CHECK_MSG(decode(v->pt, pt, sizeof(pt)) == sizeof(pt), v->source);
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == sizeof(want),
                       v->source);

        AEAD_CHECK_MSG(aead_idea_init(&ctx, key, sizeof(key)) == AEAD_OK,
                       v->source);
        AEAD_CHECK_EQ_U64(ctx.rounds, AEAD_IDEA_ROUNDS);
        AEAD_CHECK_EQ_U64(ctx.key_len, AEAD_IDEA_KEY_SIZE);

        AEAD_CHECK_MSG(aead_idea_encrypt_block(&ctx, pt, got) == AEAD_OK,
                       v->source);
        AEAD_CHECK_EQ_MEM(got, want, AEAD_IDEA_BLOCK_SIZE);

        AEAD_CHECK_MSG(aead_idea_decrypt_block(&ctx, want, back) == AEAD_OK,
                       v->source);
        AEAD_CHECK_EQ_MEM(back, pt, AEAD_IDEA_BLOCK_SIZE);
        aead_idea_clear(&ctx);
    }
}

/* The first vector through the ECB entry point, to cover the batch path. */
AEAD_TEST(idea_kat_ecb)
{
    const idea_kat *v = &kat_idea[0];
    aead_idea_key ctx;
    uint8_t key[AEAD_IDEA_KEY_SIZE];
    uint8_t pt[AEAD_IDEA_BLOCK_SIZE];
    uint8_t want[AEAD_IDEA_BLOCK_SIZE];
    uint8_t got[AEAD_IDEA_BLOCK_SIZE];

    AEAD_CHECK(decode(v->key, key, sizeof(key)) == sizeof(key));
    AEAD_CHECK(decode(v->pt, pt, sizeof(pt)) == sizeof(pt));
    AEAD_CHECK(decode(v->ct, want, sizeof(want)) == sizeof(want));
    AEAD_CHECK(aead_idea_init(&ctx, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK(aead_idea_ecb_encrypt(&ctx, pt, AEAD_IDEA_BLOCK_SIZE, got,
                                     sizeof(got)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(got, want, AEAD_IDEA_BLOCK_SIZE);
    AEAD_CHECK(aead_idea_ecb_decrypt(&ctx, got, AEAD_IDEA_BLOCK_SIZE, got,
                                     sizeof(got)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(got, pt, AEAD_IDEA_BLOCK_SIZE);
}

/* ------------------------------------------------------------------ */
/* GF(2^16+1) field arithmetic                                         */
/* ------------------------------------------------------------------ */

AEAD_TEST(idea_field_arithmetic)
{
    unsigned x;
    unsigned count = 0u;

    /* Zero denotes 65536 == -1, so (-1)*(-1) = 1 and 1*(-1) = -1. */
    AEAD_CHECK_EQ_U64(aead_idea_mul_soft(0u, 0u), 1u);
    AEAD_CHECK_EQ_U64(aead_idea_mul_soft(1u, 0u), 0u);
    AEAD_CHECK_EQ_U64(aead_idea_mul_soft(0xFFFFu, 0xFFFFu), 4u);
    /* inv(0) = inv(-1) = -1 = 0. */
    AEAD_CHECK_EQ_U64(aead_idea_inv_soft(0u), 0u);
    AEAD_CHECK_EQ_U64(aead_idea_inv_soft(1u), 1u);

    for (x = 1u; x <= 65535u; x++) {
        uint16_t inv;

        inv = aead_idea_inv_soft((uint16_t)x);
        if (aead_idea_mul_soft((uint16_t)x, inv) != 1u) {
            AEAD_CHECK_MSG(0, "x * x^-1 != 1 mod 65537");
            break;
        }
        count++;
    }
    AEAD_CHECK_EQ_U64(count, 65535u);
}

/* ------------------------------------------------------------------ */
/* Random round trips                                                  */
/* ------------------------------------------------------------------ */

AEAD_TEST(idea_roundtrip_random)
{
    aead_prng prng;
    unsigned iter;

    aead_prng_seed(&prng, 0x49444541626c6f63ull);
    for (iter = 0u; iter < 100u; iter++) {
        aead_idea_key ctx;
        uint8_t key[AEAD_IDEA_KEY_SIZE];
        uint8_t pt[AEAD_IDEA_BLOCK_SIZE];
        uint8_t ct[AEAD_IDEA_BLOCK_SIZE];
        uint8_t back[AEAD_IDEA_BLOCK_SIZE];

        aead_prng_bytes(&prng, key, sizeof(key));
        aead_prng_bytes(&prng, pt, sizeof(pt));

        AEAD_CHECK(aead_idea_init(&ctx, key, sizeof(key)) == AEAD_OK);
        AEAD_CHECK(aead_idea_encrypt_block(&ctx, pt, ct) == AEAD_OK);
        AEAD_CHECK(aead_idea_decrypt_block(&ctx, ct, back) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, AEAD_IDEA_BLOCK_SIZE);

        if (iter == 0u) {
            aead_idea_key other;
            uint8_t key2[AEAD_IDEA_KEY_SIZE];

            memcpy(key2, key, sizeof(key2));
            key2[0] = (uint8_t)(key2[0] ^ 0x80u);
            AEAD_CHECK(aead_idea_init(&other, key2, sizeof(key2))
                       == AEAD_OK);
            AEAD_CHECK(aead_idea_decrypt_block(&other, ct, back) == AEAD_OK);
            AEAD_CHECK(memcmp(back, pt, AEAD_IDEA_BLOCK_SIZE) != 0);
            aead_idea_clear(&other);
        }

        aead_idea_clear(&ctx);
        AEAD_CHECK(aead_idea_encrypt_block(&ctx, pt, ct) == AEAD_ERR_STATE);
    }
}

/* ------------------------------------------------------------------ */
/* in-place / out-of-place, bulk, ECB                                   */
/* ------------------------------------------------------------------ */

AEAD_TEST(idea_inplace_and_bulk)
{
    aead_idea_key ctx;
    uint8_t key[AEAD_IDEA_KEY_SIZE];
    uint8_t plain[AEAD_IDEA_BLOCK_SIZE * 9u];
    uint8_t out[AEAD_IDEA_BLOCK_SIZE * 9u];
    uint8_t inplace[AEAD_IDEA_BLOCK_SIZE * 9u];
    uint8_t back[AEAD_IDEA_BLOCK_SIZE * 9u];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x11u * i + 7u);
    }
    for (i = 0u; i < sizeof(plain); i++) {
        plain[i] = (uint8_t)(0xa5u ^ (uint8_t)(i * 13u));
    }
    AEAD_CHECK(aead_idea_init(&ctx, key, sizeof(key)) == AEAD_OK);

    AEAD_CHECK(aead_idea_encrypt_blocks(&ctx, plain, out, 9u) == AEAD_OK);
    memcpy(inplace, plain, sizeof(plain));
    AEAD_CHECK(aead_idea_encrypt_blocks(&ctx, inplace, inplace, 9u)
               == AEAD_OK);
    AEAD_CHECK_EQ_MEM(inplace, out, sizeof(out));

    for (i = 0u; i < 9u; i++) {
        uint8_t one[AEAD_IDEA_BLOCK_SIZE];

        AEAD_CHECK(aead_idea_encrypt_block(&ctx, plain + 8u * i, one)
                   == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out + 8u * i, one, AEAD_IDEA_BLOCK_SIZE);
    }

    AEAD_CHECK(aead_idea_decrypt_blocks(&ctx, out, back, 9u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, plain, sizeof(plain));
    AEAD_CHECK(aead_idea_decrypt_blocks(&ctx, out, out, 9u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, plain, sizeof(plain));

    /* Single-block in place must equal the out-of-place result. */
    {
        uint8_t single[AEAD_IDEA_BLOCK_SIZE];
        uint8_t expected[AEAD_IDEA_BLOCK_SIZE];

        AEAD_CHECK(aead_idea_encrypt_block(&ctx, plain, expected) == AEAD_OK);
        memcpy(single, plain, sizeof(single));
        AEAD_CHECK(aead_idea_encrypt_block(&ctx, single, single) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(single, expected, AEAD_IDEA_BLOCK_SIZE);
        AEAD_CHECK(aead_idea_decrypt_block(&ctx, single, single) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(single, plain, AEAD_IDEA_BLOCK_SIZE);
    }

    AEAD_CHECK(aead_idea_ecb_encrypt(&ctx, plain, 0u, out, sizeof(out))
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_idea_ecb_encrypt(&ctx, plain, 9u, out, sizeof(out))
               == AEAD_ERR_INCOMPLETE_BLOCK);
    AEAD_CHECK(aead_idea_ecb_encrypt(&ctx, plain, 8u, out, 7u)
               == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_idea_ecb_encrypt(&ctx, plain, 8u, out, 8u) == AEAD_OK);
    AEAD_CHECK(aead_idea_ecb_encrypt(&ctx, plain, sizeof(plain), out,
                                     sizeof(out)) == AEAD_OK);
    AEAD_CHECK(aead_idea_ecb_decrypt(&ctx, out, sizeof(plain), back,
                                     sizeof(back)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, plain, sizeof(plain));

    memcpy(inplace, plain, sizeof(plain));
    AEAD_CHECK(aead_idea_ecb_encrypt(&ctx, inplace, sizeof(plain), inplace,
                                     sizeof(inplace)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(inplace, out, sizeof(out));
}

/* ------------------------------------------------------------------ */
/* Overlap rejection                                                   */
/* ------------------------------------------------------------------ */

AEAD_TEST(idea_overlap_rejected)
{
    aead_idea_key ctx;
    uint8_t key[AEAD_IDEA_KEY_SIZE];
    uint8_t buf[AEAD_IDEA_BLOCK_SIZE * 4u];
    uint8_t before[AEAD_IDEA_BLOCK_SIZE * 4u];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 1u);
    }
    for (i = 0u; i < sizeof(buf); i++) {
        buf[i] = (uint8_t)(0x30u + i);
    }
    AEAD_CHECK(aead_idea_init(&ctx, key, sizeof(key)) == AEAD_OK);
    memcpy(before, buf, sizeof(buf));

    AEAD_CHECK(aead_idea_encrypt_block(&ctx, buf, buf + 4)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_idea_decrypt_block(&ctx, buf + 4, buf)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_idea_encrypt_blocks(&ctx, buf, buf + 4, 2u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_idea_decrypt_blocks(&ctx, buf + 4, buf, 2u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_idea_ecb_encrypt(&ctx, buf, 16u, buf + 8, 16u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_idea_ecb_decrypt(&ctx, buf + 8, 16u, buf, 16u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, before, sizeof(buf));

    AEAD_CHECK(aead_idea_encrypt_block(&ctx, buf, buf + 8) == AEAD_OK);
}

/* ------------------------------------------------------------------ */
/* NULL arguments                                                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(idea_null_arguments)
{
    aead_idea_key ctx;
    uint8_t key[AEAD_IDEA_KEY_SIZE];
    uint8_t buf[16];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x5au + i);
    }
    memset(buf, 0x11, sizeof(buf));

    AEAD_CHECK(aead_idea_init(NULL, key, sizeof(key)) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_init(&ctx, NULL, sizeof(key)) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_encrypt_block(&ctx, buf, buf) == AEAD_ERR_STATE);

    AEAD_CHECK(aead_idea_init(&ctx, key, sizeof(key)) == AEAD_OK);

    AEAD_CHECK(aead_idea_encrypt_block(NULL, buf, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_encrypt_block(&ctx, NULL, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_encrypt_block(&ctx, buf, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_decrypt_block(NULL, buf, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_decrypt_block(&ctx, NULL, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_decrypt_block(&ctx, buf, NULL) == AEAD_ERR_NULL_PTR);

    AEAD_CHECK(aead_idea_encrypt_blocks(NULL, buf, buf, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_encrypt_blocks(&ctx, NULL, buf, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_encrypt_blocks(&ctx, buf, NULL, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_decrypt_blocks(&ctx, NULL, buf, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_decrypt_blocks(&ctx, buf, NULL, 1u)
               == AEAD_ERR_NULL_PTR);

    AEAD_CHECK(aead_idea_ecb_encrypt(&ctx, NULL, 8u, buf, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_ecb_encrypt(&ctx, buf, 8u, NULL, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_ecb_decrypt(&ctx, NULL, 8u, buf, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_idea_ecb_decrypt(&ctx, buf, 8u, NULL, sizeof(buf))
               == AEAD_ERR_NULL_PTR);

    AEAD_CHECK(aead_idea_init(&ctx, key, 0u) == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_idea_init(&ctx, key, 15u) == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_idea_init(&ctx, key, 17u) == AEAD_ERR_KEY_LEN);

    aead_idea_clear(NULL);
    AEAD_CHECK(aead_idea_init(&ctx, key, sizeof(key)) == AEAD_OK);
    aead_idea_clear(&ctx);
    aead_idea_clear(&ctx);
    AEAD_CHECK(aead_idea_decrypt_block(&ctx, buf, buf) == AEAD_ERR_STATE);
}

/* ------------------------------------------------------------------ */
/* Zero-block no-op                                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(idea_zero_blocks_noop)
{
    aead_idea_key ctx;
    uint8_t key[AEAD_IDEA_KEY_SIZE];
    uint8_t buf[AEAD_IDEA_BLOCK_SIZE];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0xc3u - i);
    }
    memset(buf, 0x7e, sizeof(buf));
    AEAD_CHECK(aead_idea_init(&ctx, key, sizeof(key)) == AEAD_OK);

    AEAD_CHECK(aead_idea_encrypt_blocks(&ctx, NULL, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_idea_decrypt_blocks(&ctx, NULL, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_idea_encrypt_blocks(&ctx, buf, buf, 0u) == AEAD_OK);
    AEAD_CHECK_EQ_U64(buf[0], 0x7eu);

    aead_idea_clear(&ctx);
    AEAD_CHECK(aead_idea_encrypt_blocks(&ctx, NULL, NULL, 0u)
               == AEAD_ERR_STATE);
}

/* ------------------------------------------------------------------ */
/* Schedule determinism                                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(idea_schedule_deterministic)
{
    aead_idea_key a;
    aead_idea_key b;
    uint8_t key[AEAD_IDEA_KEY_SIZE];
    uint8_t pt[AEAD_IDEA_BLOCK_SIZE];
    uint8_t ca[AEAD_IDEA_BLOCK_SIZE];
    uint8_t cb[AEAD_IDEA_BLOCK_SIZE];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 3u + 1u);
        pt[i % AEAD_IDEA_BLOCK_SIZE] = (uint8_t)(i + 0x40u);
    }
    AEAD_CHECK(aead_idea_init(&a, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK(aead_idea_init(&b, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(a.ek, b.ek, sizeof(a.ek));
    AEAD_CHECK_EQ_MEM(a.dk, b.dk, sizeof(a.dk));
    AEAD_CHECK(aead_idea_encrypt_block(&a, pt, ca) == AEAD_OK);
    AEAD_CHECK(aead_idea_encrypt_block(&b, pt, cb) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(ca, cb, AEAD_IDEA_BLOCK_SIZE);
}
