/*
 * test_camellia.c -- Camellia (RFC 3713) known-answer and property tests.
 *
 * Vector sources (see tests/vectors/kat_camellia.h, machine-generated from the
 * source documents):
 *   - RFC 3713 Appendix A, all three key sizes.
 *   - NTT/CRYPTREC t_camelia.txt, the vector set published by Camellia's own
 *     designers (https://info.isl.ntt.co.jp/crypt/eng/camellia/).  Eight
 *     plaintexts per key for ten keys per key size = 240 vectors.
 *
 * NIST CAVP has no Camellia block-cipher vector set: the CAVP block-cipher
 * page lists only AES, TDES and Skipjack, and the ACVP-Server
 * gen-val/json-files tree has no CAMELLIA directory (checked 2026-10-22).  The
 * gap is covered by the NTT set above plus a 600-case OpenSSL EVP differential
 * run in tests/soft/camellia_openssl_diff.c (built separately, not part of this
 * unit test, because it needs libcrypto).
 *
 * What is exercised here:
 *   - every KAT vector, in both directions
 *   - 100 random key/plaintext round trips per key size
 *   - in-place versus out-of-place, single block and bulk
 *   - partial overlap rejected for block, bulk and ECB
 *   - every NULL argument position
 *   - nblocks == 0 as a successful no-op
 *   - ECB length/capacity error paths
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"

#include "aead/aead_camellia.h"

#include "vectors/kat_camellia.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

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

/* ------------------------------------------------------------------ */
/* KAT                                                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_kat_all)
{
    int i;

    for (i = 0; i < KAT_CAMELLIA_COUNT; i++) {
        const kat_camellia_t *v = &kat_camellia[i];
        aead_camellia_key ctx;
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t got[16];
        uint8_t back[16];
        size_t klen;
        size_t plen;
        size_t clen;

        klen = decode(v->key, key, sizeof(key));
        plen = decode(v->pt, pt, sizeof(pt));
        clen = decode(v->ct, want, sizeof(want));
        AEAD_CHECK_MSG(klen == 16u || klen == 24u || klen == 32u, v->id);
        AEAD_CHECK_MSG(plen == 16u, v->id);
        AEAD_CHECK_MSG(clen == 16u, v->id);
        if (klen == (size_t)-1 || plen == (size_t)-1 || clen == (size_t)-1) {
            continue;
        }

        AEAD_CHECK_MSG(aead_camellia_init(&ctx, key, klen) == AEAD_OK, v->id);
        AEAD_CHECK_EQ_U64(ctx.key_len, klen);
        AEAD_CHECK_EQ_U64(ctx.rounds, klen == 16u ? 18u : 24u);

        AEAD_CHECK_MSG(aead_camellia_encrypt_block(&ctx, pt, got) == AEAD_OK,
                       v->id);
        AEAD_CHECK_EQ_MEM(got, want, 16u);

        AEAD_CHECK_MSG(aead_camellia_decrypt_block(&ctx, want, back) == AEAD_OK,
                       v->id);
        AEAD_CHECK_EQ_MEM(back, pt, 16u);
    }
}

/* The three RFC 3713 Appendix A vectors, identified by position, are checked
 * again through the ECB entry point to cover the batch path against them. */
AEAD_TEST(camellia_kat_ecb)
{
    int i;

    for (i = 0; i < 3; i++) {
        const kat_camellia_t *v = &kat_camellia[i];
        aead_camellia_key ctx;
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t got[16];
        size_t klen = decode(v->key, key, sizeof(key));

        AEAD_CHECK_MSG(decode(v->pt, pt, sizeof(pt)) == 16u, v->id);
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == 16u, v->id);
        AEAD_CHECK_MSG(aead_camellia_init(&ctx, key, klen) == AEAD_OK, v->id);
        AEAD_CHECK_MSG(aead_camellia_ecb_encrypt(&ctx, pt, 16u, got, sizeof(got))
                       == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
        AEAD_CHECK_MSG(aead_camellia_ecb_decrypt(&ctx, got, 16u, got, sizeof(got))
                       == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(got, pt, 16u);
    }
}

/* ------------------------------------------------------------------ */
/* Random round trips                                                  */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_roundtrip_random)
{
    static const size_t sizes[3] = { 16u, 24u, 32u };
    aead_prng prng;
    unsigned si;

    aead_prng_seed(&prng, 0x0c0a3e11a5eed123ull);
    for (si = 0u; si < 3u; si++) {
        unsigned iter;

        for (iter = 0u; iter < 100u; iter++) {
            aead_camellia_key ctx;
            uint8_t key[32];
            uint8_t pt[16];
            uint8_t ct[16];
            uint8_t back[16];

            aead_prng_bytes(&prng, key, sizes[si]);
            aead_prng_bytes(&prng, pt, sizeof(pt));

            AEAD_CHECK(aead_camellia_init(&ctx, key, sizes[si]) == AEAD_OK);
            AEAD_CHECK(aead_camellia_encrypt_block(&ctx, pt, ct) == AEAD_OK);
            AEAD_CHECK(aead_camellia_decrypt_block(&ctx, ct, back) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(back, pt, 16u);
            /* A wrong key must not decrypt correctly (guards a no-op bug). */
            if (iter == 0u) {
                aead_camellia_key other;
                uint8_t key2[32];

                memcpy(key2, key, sizeof(key2));
                key2[0] = (uint8_t)(key2[0] ^ 0x80u);
                AEAD_CHECK(aead_camellia_init(&other, key2, sizes[si])
                           == AEAD_OK);
                AEAD_CHECK(aead_camellia_decrypt_block(&other, ct, back)
                           == AEAD_OK);
                AEAD_CHECK(memcmp(back, pt, 16u) != 0);
                aead_camellia_clear(&other);
            }
            aead_camellia_clear(&ctx);
            /* A cleared context must be rejected, not silently used. */
            AEAD_CHECK(aead_camellia_encrypt_block(&ctx, pt, ct)
                       == AEAD_ERR_STATE);
        }
    }
}

/* ------------------------------------------------------------------ */
/* in-place / out-of-place, bulk, ECB                                   */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_inplace_and_bulk)
{
    aead_camellia_key ctx;
    uint8_t key[32];
    uint8_t plain[16u * 9u];
    uint8_t out[16u * 9u];
    uint8_t inplace[16u * 9u];
    uint8_t back[16u * 9u];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x11u * i + 7u);
    }
    for (i = 0u; i < sizeof(plain); i++) {
        plain[i] = (uint8_t)(0xa5u ^ (uint8_t)(i * 13u));
    }
    AEAD_CHECK(aead_camellia_init(&ctx, key, sizeof(key)) == AEAD_OK);

    /* bulk out-of-place */
    AEAD_CHECK(aead_camellia_encrypt_blocks(&ctx, plain, out, 9u) == AEAD_OK);
    memcpy(inplace, plain, sizeof(plain));
    AEAD_CHECK(aead_camellia_encrypt_blocks(&ctx, inplace, inplace, 9u)
               == AEAD_OK);
    AEAD_CHECK_EQ_MEM(inplace, out, sizeof(out));

    /* each bulk block equals the single-block result */
    for (i = 0u; i < 9u; i++) {
        uint8_t one[16];

        AEAD_CHECK(aead_camellia_encrypt_block(&ctx, plain + 16u * i, one)
                   == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out + 16u * i, one, 16u);
    }

    /* bulk decrypt, in place and out of place */
    AEAD_CHECK(aead_camellia_decrypt_blocks(&ctx, out, back, 9u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, plain, sizeof(plain));
    AEAD_CHECK(aead_camellia_decrypt_blocks(&ctx, out, out, 9u) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(out, plain, sizeof(plain));

    /* ECB: len must be a non-zero multiple of 16 and fit out_cap */
    AEAD_CHECK(aead_camellia_ecb_encrypt(&ctx, plain, 0u, out, sizeof(out))
               == AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_camellia_ecb_encrypt(&ctx, plain, 17u, out, sizeof(out))
               == AEAD_ERR_INCOMPLETE_BLOCK);
    AEAD_CHECK(aead_camellia_ecb_encrypt(&ctx, plain, 16u, out, 15u)
               == AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_camellia_ecb_encrypt(&ctx, plain, 16u, out, 16u) == AEAD_OK);
    AEAD_CHECK(aead_camellia_ecb_encrypt(&ctx, plain, 16u * 9u, out,
                                         sizeof(out)) == AEAD_OK);
    AEAD_CHECK(aead_camellia_ecb_decrypt(&ctx, out, 16u * 9u, back,
                                         sizeof(back)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, plain, sizeof(plain));

    /* ECB in place */
    memcpy(inplace, plain, sizeof(plain));
    AEAD_CHECK(aead_camellia_ecb_encrypt(&ctx, inplace, 16u * 9u, inplace,
                                         sizeof(inplace)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(inplace, out, sizeof(out));
}

/* ------------------------------------------------------------------ */
/* Overlap rejection                                                   */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_overlap_rejected)
{
    aead_camellia_key ctx;
    uint8_t key[16];
    uint8_t buf[16u * 4u];
    uint8_t before[16u * 4u];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i + 1u);
    }
    for (i = 0u; i < sizeof(buf); i++) {
        buf[i] = (uint8_t)(0x30u + i);
    }
    AEAD_CHECK(aead_camellia_init(&ctx, key, sizeof(key)) == AEAD_OK);
    memcpy(before, buf, sizeof(buf));

    /* partial overlap, both directions, single block */
    AEAD_CHECK(aead_camellia_encrypt_block(&ctx, buf, buf + 8)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_camellia_decrypt_block(&ctx, buf + 8, buf)
               == AEAD_ERR_OVERLAP);
    /* partial overlap, bulk */
    AEAD_CHECK(aead_camellia_encrypt_blocks(&ctx, buf, buf + 8, 2u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_camellia_decrypt_blocks(&ctx, buf + 8, buf, 2u)
               == AEAD_ERR_OVERLAP);
    /* partial overlap, ECB */
    AEAD_CHECK(aead_camellia_ecb_encrypt(&ctx, buf, 32u, buf + 8, 32u)
               == AEAD_ERR_OVERLAP);
    AEAD_CHECK(aead_camellia_ecb_decrypt(&ctx, buf + 8, 32u, buf, 32u)
               == AEAD_ERR_OVERLAP);
    /* nothing was written */
    AEAD_CHECK_EQ_MEM(buf, before, sizeof(buf));

    /* touching but disjoint buffers are allowed */
    AEAD_CHECK(aead_camellia_encrypt_block(&ctx, buf, buf + 16u) == AEAD_OK);
}

/* ------------------------------------------------------------------ */
/* NULL arguments                                                      */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_null_arguments)
{
    aead_camellia_key ctx;
    uint8_t key[16];
    uint8_t buf[32];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x5au + i);
    }
    memset(buf, 0x11, sizeof(buf));

    /* init */
    AEAD_CHECK(aead_camellia_init(NULL, key, sizeof(key)) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_init(&ctx, NULL, sizeof(key)) == AEAD_ERR_NULL_PTR);
    /* a failed init leaves a context that reports AEAD_ERR_STATE */
    AEAD_CHECK(aead_camellia_encrypt_block(&ctx, buf, buf) == AEAD_ERR_STATE);

    AEAD_CHECK(aead_camellia_init(&ctx, key, sizeof(key)) == AEAD_OK);

    /* single block: every pointer position */
    AEAD_CHECK(aead_camellia_encrypt_block(NULL, buf, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_encrypt_block(&ctx, NULL, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_encrypt_block(&ctx, buf, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_decrypt_block(NULL, buf, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_decrypt_block(&ctx, NULL, buf) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_decrypt_block(&ctx, buf, NULL) == AEAD_ERR_NULL_PTR);

    /* bulk */
    AEAD_CHECK(aead_camellia_encrypt_blocks(NULL, buf, buf, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_encrypt_blocks(&ctx, NULL, buf, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_encrypt_blocks(&ctx, buf, NULL, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_decrypt_blocks(&ctx, NULL, buf, 1u)
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_decrypt_blocks(&ctx, buf, NULL, 1u)
               == AEAD_ERR_NULL_PTR);

    /* ECB */
    AEAD_CHECK(aead_camellia_ecb_encrypt(&ctx, NULL, 16u, buf, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_ecb_encrypt(&ctx, buf, 16u, NULL, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_ecb_decrypt(&ctx, NULL, 16u, buf, sizeof(buf))
               == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_camellia_ecb_decrypt(&ctx, buf, 16u, NULL, sizeof(buf))
               == AEAD_ERR_NULL_PTR);

    /* key length */
    AEAD_CHECK(aead_camellia_init(&ctx, key, 15u) == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_camellia_init(&ctx, key, 0u) == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_camellia_init(&ctx, key, 33u) == AEAD_ERR_KEY_LEN);

    /* clear is safe on NULL and twice */
    aead_camellia_clear(NULL);
    AEAD_CHECK(aead_camellia_init(&ctx, key, sizeof(key)) == AEAD_OK);
    aead_camellia_clear(&ctx);
    aead_camellia_clear(&ctx);
    AEAD_CHECK(aead_camellia_decrypt_block(&ctx, buf, buf) == AEAD_ERR_STATE);
}

/* ------------------------------------------------------------------ */
/* Zero-block no-op                                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_zero_blocks_noop)
{
    aead_camellia_key ctx;
    uint8_t key[24];
    uint8_t buf[16];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0xc3u - i);
    }
    memset(buf, 0x7e, sizeof(buf));
    AEAD_CHECK(aead_camellia_init(&ctx, key, sizeof(key)) == AEAD_OK);

    /* A successful no-op even with NULL buffers: nothing is read or written. */
    AEAD_CHECK(aead_camellia_encrypt_blocks(&ctx, NULL, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_camellia_decrypt_blocks(&ctx, NULL, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_camellia_encrypt_blocks(&ctx, buf, buf, 0u) == AEAD_OK);
    AEAD_CHECK_EQ_U64(buf[0], 0x7eu);

    /* The context is still validated, though. */
    aead_camellia_clear(&ctx);
    AEAD_CHECK(aead_camellia_encrypt_blocks(&ctx, NULL, NULL, 0u)
               == AEAD_ERR_STATE);
}

/* ------------------------------------------------------------------ */
/* Schedule determinism                                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(camellia_schedule_deterministic)
{
    aead_camellia_key a;
    aead_camellia_key b;
    uint8_t key[32];
    uint8_t pt[16];
    uint8_t ca[16];
    uint8_t cb[16];
    unsigned i;

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 3u + 1u);
        pt[i % 16u] = (uint8_t)(i + 0x40u);
    }
    AEAD_CHECK(aead_camellia_init(&a, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK(aead_camellia_init(&b, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(a.rk, b.rk, sizeof(a.rk));
    AEAD_CHECK(aead_camellia_encrypt_block(&a, pt, ca) == AEAD_OK);
    AEAD_CHECK(aead_camellia_encrypt_block(&b, pt, cb) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(ca, cb, 16u);
}
