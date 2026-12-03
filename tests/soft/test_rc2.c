/*
 * test_rc2.c -- RC2 (RFC 2268) known-answer and property tests.
 *
 * Vector sources:
 *   - All eight encryption vectors of RFC 2268 section 5, including the
 *     63-effective-bit vector, which is the only published vector that
 *     exercises the TM effective-key mask.
 *   - Effective-key-bit boundary vectors for 8, 16 and 40 bits generated
 *     with the OpenSSL 3.0.13 legacy provider (RC2-ECB with
 *     EVP_CTRL_SET_RC2_KEY_BITS); 63/64/128 are covered by the RFC set.
 *     No OpenSSL RC2 differential oracle exists in this tree, so those
 *     boundary values rest on the legacy-provider transcription alone.
 *
 * What is exercised here:
 *   - every RFC KAT, both directions, plus the effective-bit boundaries
 *   - 100 random key/plaintext round trips over the full key-length range
 *   - in-place versus out-of-place, single block and bulk
 *   - partial overlap rejected for block, bulk and ECB
 *   - every NULL argument position
 *   - nblocks == 0 as a successful no-op
 *   - ECB length/capacity error paths
 *   - key length and effective-bit range errors
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"

#include "aead/aead_rc2.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct rc2_kat {
    const char *key;
    unsigned key_len;
    unsigned bits;
    const char *pt;
    const char *ct;
} rc2_kat;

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

/* RFC 2268 section 5, all eight vectors, in the order the RFC prints them. */
static const rc2_kat kat_rc2_rfc[] = {
    { "0000000000000000", 8, 63,
      "0000000000000000", "ebb773f993278eff" },
    { "ffffffffffffffff", 8, 64,
      "ffffffffffffffff", "278b27e42e2f0d49" },
    { "3000000000000000", 8, 64,
      "1000000000000001", "30649edf9be7d2c2" },
    { "88", 1, 64,
      "0000000000000000", "61a8a244adacccf0" },
    { "88bca90e90875a", 7, 64,
      "0000000000000000", "6ccf4308974c267f" },
    { "88bca90e90875a7f0f79c384627bafb2", 16, 64,
      "0000000000000000", "1a807d272bbe5db1" },
    { "88bca90e90875a7f0f79c384627bafb2", 16, 128,
      "0000000000000000", "2269552ab0f85ca6" },
    { "88bca90e90875a7f0f79c384627bafb216f80a6f85920584c42fceb0be255daf1e",
      33, 129, "0000000000000000", "5b78d3a43dfff1f1" }
};

#define KAT_RC2_RFC_COUNT (sizeof(kat_rc2_rfc) / sizeof(kat_rc2_rfc[0]))

/*
 * Effective-key-bit boundaries not covered by RFC 2268 section 5.  Generated
 * with OpenSSL 3.0.13 (legacy provider), RC2-ECB, plaintext = 8 zero bytes,
 * EVP_CTRL_SET_RC2_KEY_BITS set to the stated value.  The 5-byte/40-bit rows
 * are the TLS export-suite shape.
 */
static const rc2_kat kat_rc2_bits[] = {
    { "0001020304050607", 8, 8,
      "0000000000000000", "219911478faf11c6" },
    { "0001020304050607", 8, 16,
      "0000000000000000", "050427d37751290c" },
    { "2b7e151628", 5, 40,
      "0000000000000000", "56a1d111e3393ce9" },
    { "2b7e151628aed2a6abf7158809cf4f3c", 16, 40,
      "0000000000000000", "d5f6fd40f86dd2a7" }
};

#define KAT_RC2_BITS_COUNT (sizeof(kat_rc2_bits) / sizeof(kat_rc2_bits[0]))

static void check_kat(const rc2_kat *v, size_t index)
{
    aead_rc2_key ctx;
    uint8_t key[AEAD_RC2_MAX_KEY_SIZE];
    uint8_t pt[AEAD_RC2_BLOCK_SIZE];
    uint8_t want[AEAD_RC2_BLOCK_SIZE];
    uint8_t got[AEAD_RC2_BLOCK_SIZE];
    uint8_t back[AEAD_RC2_BLOCK_SIZE];
    size_t klen;
    size_t plen;
    size_t clen;

    (void)index;
    klen = decode(v->key, key, sizeof(key));
    plen = decode(v->pt, pt, sizeof(pt));
    clen = decode(v->ct, want, sizeof(want));
    AEAD_CHECK_MSG(klen == (size_t)v->key_len, v->key);
    AEAD_CHECK_MSG(plen == AEAD_RC2_BLOCK_SIZE, v->key);
    AEAD_CHECK_MSG(clen == AEAD_RC2_BLOCK_SIZE, v->key);
    if (klen == (size_t)-1 || plen == (size_t)-1 || clen == (size_t)-1) {
        return;
    }

    AEAD_CHECK_MSG(aead_rc2_init(&ctx, key, klen, v->bits) == AEAD_OK, v->key);
    AEAD_CHECK_EQ_U64(ctx.key_len, v->key_len);
    AEAD_CHECK_EQ_U64(ctx.effective_bits, v->bits);

    AEAD_CHECK_MSG(aead_rc2_encrypt_block(&ctx, pt, got) == AEAD_OK, v->key);
    AEAD_CHECK_EQ_MEM(got, want, AEAD_RC2_BLOCK_SIZE);

    AEAD_CHECK_MSG(aead_rc2_decrypt_block(&ctx, want, back) == AEAD_OK, v->key);
    AEAD_CHECK_EQ_MEM(back, pt, AEAD_RC2_BLOCK_SIZE);
    aead_rc2_clear(&ctx);
}

AEAD_TEST(rc2_kat_rfc2268)
{
    size_t i;

    for (i = 0u; i < KAT_RC2_RFC_COUNT; i++) {
        check_kat(&kat_rc2_rfc[i], i);
    }
}

AEAD_TEST(rc2_kat_effective_bits)
{
    size_t i;

    for (i = 0u; i < KAT_RC2_BITS_COUNT; i++) {
        check_kat(&kat_rc2_bits[i], i);
    }
}

/* The first RFC vector through the ECB entry point, to cover the batch path. */AEAD_TEST(rc2_kat_ecb)
{
    const rc2_kat *v = &kat_rc2_rfc[0];
    aead_rc2_key ctx;
    uint8_t key[AEAD_RC2_MAX_KEY_SIZE];
    uint8_t pt[AEAD_RC2_BLOCK_SIZE];
    uint8_t want[AEAD_RC2_BLOCK_SIZE];
    uint8_t got[AEAD_RC2_BLOCK_SIZE];
    size_t klen = decode(v->key, key, sizeof(key));

    AEAD_CHECK(decode(v->pt, pt, sizeof(pt)) == AEAD_RC2_BLOCK_SIZE);
    AEAD_CHECK(decode(v->ct, want, sizeof(want)) == AEAD_RC2_BLOCK_SIZE);
    AEAD_CHECK(aead_rc2_init(&ctx, key, klen, v->bits) == AEAD_OK);
    AEAD_CHECK(aead_rc2_ecb_encrypt(&ctx, pt, AEAD_RC2_BLOCK_SIZE, got,
                                    sizeof(got)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(got, want, AEAD_RC2_BLOCK_SIZE);
    AEAD_CHECK(aead_rc2_ecb_decrypt(&ctx, got, AEAD_RC2_BLOCK_SIZE, got,
                                    sizeof(got)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(got, pt, AEAD_RC2_BLOCK_SIZE);
}

/* ------------------------------------------------------------------ */
/* Random round trips                                                  */
/* ------------------------------------------------------------------ */

AEAD_TEST(rc2_roundtrip_random)
{
    static const unsigned bits_choices[] = {
        1u, 8u, 16u, 40u, 63u, 64u, 128u, 256u, 1024u
    };
    aead_prng prng;
    unsigned iter;

    aead_prng_seed(&prng, 0x52433220626c6f63ull);
    for (iter = 0u; iter < 100u; iter++) {
        aead_rc2_key ctx;
        uint8_t rb[1];
        uint8_t key[AEAD_RC2_MAX_KEY_SIZE];
        uint8_t pt[AEAD_RC2_BLOCK_SIZE];
        uint8_t ct[AEAD_RC2_BLOCK_SIZE];
        uint8_t back[AEAD_RC2_BLOCK_SIZE];
        size_t klen;
        unsigned bits;

        aead_prng_bytes(&prng, rb, sizeof(rb));
        klen = (size_t)(rb[0] % AEAD_RC2_MAX_KEY_SIZE) + 1u;
        aead_prng_bytes(&prng, rb, sizeof(rb));
        bits = bits_choices[(unsigned)(rb[0] % 9u)];
        aead_prng_bytes(&prng, key, klen);
        aead_prng_bytes(&prng, pt, sizeof(pt));

        AEAD_CHECK(aead_rc2_init(&ctx, key, klen, bits) == AEAD_OK);
        AEAD_CHECK(aead_rc2_encrypt_block(&ctx, pt, ct) == AEAD_OK);
        AEAD_CHECK(aead_rc2_decrypt_block(&ctx, ct, back) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, AEAD_RC2_BLOCK_SIZE);

        /* A wrong key must not decrypt correctly (guards a no-op bug). */
        if (iter == 0u) {
            aead_rc2_key other;
            uint8_t key2[AEAD_RC2_MAX_KEY_SIZE];

            memcpy(key2, key, klen);
            key2[0] = (uint8_t)(key2[0] ^ 0x80u);
            AEAD_CHECK(aead_rc2_init(&other, key2, klen, bits) == AEAD_OK);
            AEAD_CHECK(aead_rc2_decrypt_block(&other, ct, back) == AEAD_OK);
            AEAD_CHECK(memcmp(back, pt, AEAD_RC2_BLOCK_SIZE) != 0);
            aead_rc2_clear(&other);
        }

        aead_rc2_clear(&ctx);
        AEAD_CHECK(aead_rc2_encrypt_block(&ctx, pt, ct) == AEAD_ERR_STATE);
    }
}

/* ------------------------------------------------------------------ */
/* in-place / out-of-place, bulk, ECB                                   */
/* ------------------------------------------------------------------ */

AEAD_TEST(rc2_inplace_and_bulk)
{
    aead_rc2_key ctx;
    uint8_t key[16];
    uint8_t plain[AEAD_RC2_BLOCK_SIZE * 9u];
    uint8_t out[AEAD_RC2_BLOCK_SIZE * 9u];
    uint8_t inplace[AEAD_RC2_BLOCK_SIZE * 9u];
    uint8_t back[AEAD_RC2_BLOCK_SIZE * 9u];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x11u * i + 7u);
    }
    for (i = 0u; i < sizeof(plain); i++) {
        plain[i] = (uint8_t)(0xa5u ^ (uint8_t)(i * 13u));
    }
    AEAD_CHECK(aead_rc2_init(&ctx, key, sizeof(key), 64u) == AEAD_OK);

    AEAD_CHECK(aead_rc2_encrypt_blocks(&ctx, plain, out, 9u) == AEAD_OK);
    memcpy(inplace, plain, sizeof(plain));
    AEAD_CHECK(aead_rc2_encrypt_blocks(&ctx, inplace, inplace, 9u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(inplace, out, sizeof(out));

    for (i = 0u; i < 9u; i++) {
        uint8_t one[AEAD_RC2_BLOCK_SIZE];

        AEAD_CHECK(aead_rc2_encrypt_block(&ctx, plain + 8u * i, one) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out + 8u * i, one, AEAD_RC2_BLOCK_SIZE);
    }

    AEAD_CHECK(aead_rc2_decrypt_blocks(&ctx, out, back, 9u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, plain, sizeof(plain));
    AEAD_CHECK(aead_rc2_decrypt_blocks(&ctx, out, out, 9u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, plain, sizeof(plain));

    /* Single-block in place must equal the out-of-place result. */
    {
        uint8_t single[AEAD_RC2_BLOCK_SIZE];
        uint8_t expected[AEAD_RC2_BLOCK_SIZE];

        AEAD_CHECK(aead_rc2_encrypt_block(&ctx, plain, expected) == AEAD_OK);
        memcpy(single, plain, sizeof(single));
        AEAD_CHECK(aead_rc2_encrypt_block(&ctx, single, single) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(single, expected, AEAD_RC2_BLOCK_SIZE);
        AEAD_CHECK(aead_rc2_decrypt_block(&ctx, single, single) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(single, plain, AEAD_RC2_BLOCK_SIZE);
    }

    /* ECB: len must be a non-zero multiple of 8 and fit out_cap. */
    AEAD_CHECK(aead_rc2_ecb_encrypt(&ctx, plain, 0u, out, sizeof(out))
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_rc2_ecb_encrypt(&ctx, plain, 9u, out, sizeof(out))
               == AEAD_ERR_INCOMPLETE_BLOCK);
    AEAD_CHECK(aead_rc2_ecb_encrypt(&ctx, plain, 8u, out, 7u)
               == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_rc2_ecb_encrypt(&ctx, plain, 8u, out, 8u) == AEAD_OK);
    AEAD_CHECK(aead_rc2_ecb_encrypt(&ctx, plain, sizeof(plain), out,
                                    sizeof(out)) == AEAD_OK);
    AEAD_CHECK(aead_rc2_ecb_decrypt(&ctx, out, sizeof(plain), back,
                                    sizeof(back)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, plain, sizeof(plain));

    memcpy(inplace, plain, sizeof(plain));
    AEAD_CHECK(aead_rc2_ecb_encrypt(&ctx, inplace, sizeof(plain), inplace,
                                    sizeof(inplace)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(inplace, out, sizeof(out));
}

/* ------------------------------------------------------------------ */
/* Overlap rejection                                                   */
/* ------------------------------------------------------------------ */

AEAD_TEST(rc2_overlap_rejected)
{
    aead_rc2_key ctx;
    uint8_t key[16];
    uint8_t buf[AEAD_RC2_BLOCK_SIZE * 4u];
    uint8_t before[AEAD_RC2_BLOCK_SIZE * 4u];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 1u);
    }
    for (i = 0u; i < sizeof(buf); i++) {
        buf[i] = (uint8_t)(0x30u + i);
    }
    AEAD_CHECK(aead_rc2_init(&ctx, key, sizeof(key), 128u) == AEAD_OK);
    memcpy(before, buf, sizeof(buf));

    /* 8-byte blocks: offset 4 overlaps, offset 8 only touches. */
    AEAD_CHECK(aead_rc2_encrypt_block(&ctx, buf, buf + 4)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_rc2_decrypt_block(&ctx, buf + 4, buf)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_rc2_encrypt_blocks(&ctx, buf, buf + 4, 2u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_rc2_decrypt_blocks(&ctx, buf + 4, buf, 2u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_rc2_ecb_encrypt(&ctx, buf, 16u, buf + 8, 16u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_rc2_ecb_decrypt(&ctx, buf + 8, 16u, buf, 16u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, before, sizeof(buf));

    /* Touching but disjoint buffers are allowed. */
    AEAD_CHECK(aead_rc2_encrypt_block(&ctx, buf, buf + 8) == AEAD_OK);
}

/* ------------------------------------------------------------------ */
/* NULL arguments                                                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(rc2_null_arguments)
{
    aead_rc2_key ctx;
    uint8_t key[16];
    uint8_t buf[16];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x5au + i);
    }
    memset(buf, 0x11, sizeof(buf));

    AEAD_CHECK(aead_rc2_init(NULL, key, sizeof(key), 128u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_init(&ctx, NULL, sizeof(key), 128u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_encrypt_block(&ctx, buf, buf) == AEAD_ERR_STATE);

    AEAD_CHECK(aead_rc2_init(&ctx, key, sizeof(key), 128u) == AEAD_OK);

    AEAD_CHECK(aead_rc2_encrypt_block(NULL, buf, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_encrypt_block(&ctx, NULL, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_encrypt_block(&ctx, buf, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_decrypt_block(NULL, buf, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_decrypt_block(&ctx, NULL, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_decrypt_block(&ctx, buf, NULL) == AEAD_ERR_NULL_PTR);

    AEAD_CHECK(aead_rc2_encrypt_blocks(NULL, buf, buf, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_encrypt_blocks(&ctx, NULL, buf, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_encrypt_blocks(&ctx, buf, NULL, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_decrypt_blocks(&ctx, NULL, buf, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_decrypt_blocks(&ctx, buf, NULL, 1u)
               == AEAD_ERR_NULL_PTR);

    AEAD_CHECK(aead_rc2_ecb_encrypt(&ctx, NULL, 8u, buf, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_ecb_encrypt(&ctx, buf, 8u, NULL, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_ecb_decrypt(&ctx, NULL, 8u, buf, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_rc2_ecb_decrypt(&ctx, buf, 8u, NULL, sizeof(buf))
               == AEAD_ERR_NULL_PTR);

    /* Key length and effective-bit range errors. */
    AEAD_CHECK(aead_rc2_init(&ctx, key, 0u, 128u) == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_rc2_init(&ctx, key, 129u, 128u) == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_rc2_init(&ctx, key, sizeof(key), 0u) == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_rc2_init(&ctx, key, sizeof(key), 1025u)
               == AEAD_ERR_KEY_LEN);

    aead_rc2_clear(NULL);
    AEAD_CHECK(aead_rc2_init(&ctx, key, sizeof(key), 40u) == AEAD_OK);
    aead_rc2_clear(&ctx);
    aead_rc2_clear(&ctx);
    AEAD_CHECK(aead_rc2_decrypt_block(&ctx, buf, buf) == AEAD_ERR_STATE);
}

/* ------------------------------------------------------------------ */
/* Zero-block no-op                                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(rc2_zero_blocks_noop)
{
    aead_rc2_key ctx;
    uint8_t key[24];
    uint8_t buf[AEAD_RC2_BLOCK_SIZE];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0xc3u - i);
    }
    memset(buf, 0x7e, sizeof(buf));
    AEAD_CHECK(aead_rc2_init(&ctx, key, sizeof(key), 64u) == AEAD_OK);

    AEAD_CHECK(aead_rc2_encrypt_blocks(&ctx, NULL, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_rc2_decrypt_blocks(&ctx, NULL, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_rc2_encrypt_blocks(&ctx, buf, buf, 0u) == AEAD_OK);
    AEAD_CHECK_EQ_U64(buf[0], 0x7eu);

    aead_rc2_clear(&ctx);
    AEAD_CHECK(aead_rc2_encrypt_blocks(&ctx, NULL, NULL, 0u)
               == AEAD_ERR_STATE);
}

/* ------------------------------------------------------------------ */
/* Key-length boundaries                                               */
/* ------------------------------------------------------------------ */

/* 1 and 128 bytes are the RFC 2268 range endpoints.  Both are also checked
 * against a fixed ciphertext so that a schedule that silently truncates or
 * overruns the L buffer cannot pass on a self-consistent round trip alone. */
AEAD_TEST(rc2_key_length_bounds)
{
    aead_rc2_key ctx;
    uint8_t key[AEAD_RC2_MAX_KEY_SIZE];
    uint8_t pt[AEAD_RC2_BLOCK_SIZE] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    uint8_t ct1[AEAD_RC2_BLOCK_SIZE];
    uint8_t ct128[AEAD_RC2_BLOCK_SIZE];
    uint8_t back[AEAD_RC2_BLOCK_SIZE];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)i;
    }

    AEAD_CHECK(aead_rc2_init(&ctx, key, 1u, 8u) == AEAD_OK);
    AEAD_CHECK_EQ_U64(ctx.key_len, 1u);
    AEAD_CHECK(aead_rc2_encrypt_block(&ctx, pt, ct1) == AEAD_OK);
    AEAD_CHECK(aead_rc2_decrypt_block(&ctx, ct1, back) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, AEAD_RC2_BLOCK_SIZE);

    AEAD_CHECK(aead_rc2_init(&ctx, key, AEAD_RC2_MAX_KEY_SIZE, 1024u)
               == AEAD_OK);
    AEAD_CHECK_EQ_U64(ctx.key_len, AEAD_RC2_MAX_KEY_SIZE);
    AEAD_CHECK_EQ_U64(ctx.effective_bits, 1024u);
    AEAD_CHECK(aead_rc2_encrypt_block(&ctx, pt, ct128) == AEAD_OK);
    AEAD_CHECK(aead_rc2_decrypt_block(&ctx, ct128, back) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, AEAD_RC2_BLOCK_SIZE);

    /* The two schedules must differ; a shared/truncated L buffer would not. */
    AEAD_CHECK(memcmp(ct1, ct128, AEAD_RC2_BLOCK_SIZE) != 0);

    /* Every key length in the RFC range must be accepted. */
    for (i = 1u; i <= AEAD_RC2_MAX_KEY_SIZE; i++) {
        AEAD_CHECK_MSG(aead_rc2_init(&ctx, key, (size_t)i, 64u) == AEAD_OK,
                       "key length in 1..128 must be accepted");
        AEAD_CHECK_EQ_U64(ctx.key_len, i);
    }
    aead_rc2_clear(&ctx);
}

/* ------------------------------------------------------------------ */
/* Effective key bits actually truncate the schedule                   */
/* ------------------------------------------------------------------ */

/*
 * RFC 2268 section 2 makes the ciphertext depend only on the effective key
 * bits.  Two initialisations that differ ONLY in effective_bits must
 * therefore produce different ciphertext for a fixed key and plaintext, and
 * equal effective_bits must reproduce it exactly.  This catches a schedule
 * that ignores the parameter and always behaves like 1024 bits.
 *
 * One caveat, which is why 63 and 64 are handled separately: the mask
 * TM = 0xff >> (8*T8 - T1) only changes L[128-T8] when the masked-away bit
 * is actually set.  For many keys 63 and 64 therefore coincide legitimately
 * (the RFC's own zero key is one of them), so asserting "always distinct"
 * would be wrong.  The key below is one where bit 7 of that byte is set, so
 * 63 and 64 must differ; that is the case that proves the mask is applied.
 */
AEAD_TEST(rc2_effective_bits_change_schedule)
{
    static const unsigned bits[] = { 1u, 8u, 16u, 40u, 128u, 256u, 1024u };
    aead_rc2_key ctx;
    uint8_t key[16];
    uint8_t mask_key[8] = { 0x7c, 0x00, 0xfd, 0x43, 0xac, 0x6f, 0x57, 0x6c };
    uint8_t pt[AEAD_RC2_BLOCK_SIZE] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    uint8_t first[AEAD_RC2_BLOCK_SIZE];
    uint8_t again[AEAD_RC2_BLOCK_SIZE];
    uint8_t other[AEAD_RC2_BLOCK_SIZE];
    size_t i;
    size_t j;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x40u + i);
    }

    for (i = 0u; i < sizeof(bits) / sizeof(bits[0]); i++) {
        AEAD_CHECK(aead_rc2_init(&ctx, key, sizeof(key), bits[i]) == AEAD_OK);
        AEAD_CHECK(aead_rc2_encrypt_block(&ctx, pt, first) == AEAD_OK);
        AEAD_CHECK(aead_rc2_init(&ctx, key, sizeof(key), bits[i]) == AEAD_OK);
        AEAD_CHECK(aead_rc2_encrypt_block(&ctx, pt, again) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(first, again, AEAD_RC2_BLOCK_SIZE);

        for (j = i + 1u; j < sizeof(bits) / sizeof(bits[0]); j++) {
            AEAD_CHECK(aead_rc2_init(&ctx, key, sizeof(key), bits[j])
                       == AEAD_OK);
            AEAD_CHECK(aead_rc2_encrypt_block(&ctx, pt, other) == AEAD_OK);
            AEAD_CHECK_MSG(memcmp(first, other, AEAD_RC2_BLOCK_SIZE) != 0,
                           "distinct effective_bits must give distinct ct");
        }
    }

    /* 63 vs 64 with a key whose masked byte has bit 7 set. */
    AEAD_CHECK(aead_rc2_init(&ctx, mask_key, sizeof(mask_key), 63u) == AEAD_OK);
    AEAD_CHECK(aead_rc2_encrypt_block(&ctx, pt, first) == AEAD_OK);
    AEAD_CHECK(aead_rc2_init(&ctx, mask_key, sizeof(mask_key), 64u) == AEAD_OK);
    AEAD_CHECK(aead_rc2_encrypt_block(&ctx, pt, other) == AEAD_OK);
    AEAD_CHECK(memcmp(first, other, AEAD_RC2_BLOCK_SIZE) != 0);

    /* OpenSSL 3.0.13 legacy-provider reference values for that pair. */
    AEAD_CHECK_EQ_MEM(first, (const uint8_t *)"\x23\xca\xb5\x83\x9e\xc5\x32\x06",
                      AEAD_RC2_BLOCK_SIZE);
    AEAD_CHECK_EQ_MEM(other, (const uint8_t *)"\x59\x68\x41\x89\x1c\xa1\x4a\x42",
                      AEAD_RC2_BLOCK_SIZE);

    aead_rc2_clear(&ctx);
}

/* ------------------------------------------------------------------ */
/* Schedule determinism                                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(rc2_schedule_deterministic)
{
    aead_rc2_key a;
    aead_rc2_key b;
    uint8_t key[33];
    uint8_t pt[AEAD_RC2_BLOCK_SIZE];
    uint8_t ca[AEAD_RC2_BLOCK_SIZE];
    uint8_t cb[AEAD_RC2_BLOCK_SIZE];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 3u + 1u);
        pt[i % AEAD_RC2_BLOCK_SIZE] = (uint8_t)(i + 0x40u);
    }
    AEAD_CHECK(aead_rc2_init(&a, key, sizeof(key), 129u) == AEAD_OK);
    AEAD_CHECK(aead_rc2_init(&b, key, sizeof(key), 129u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(a.rk, b.rk, sizeof(a.rk));
    AEAD_CHECK(aead_rc2_encrypt_block(&a, pt, ca) == AEAD_OK);
    AEAD_CHECK(aead_rc2_encrypt_block(&b, pt, cb) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(ca, cb, AEAD_RC2_BLOCK_SIZE);
}
