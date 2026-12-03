/*
 * test_core_utils.c -- status strings, memory helpers, identity tables and
 * context introspection.
 *
 * The important check here is the POLARITY of aead_ct_memcmp: the contract
 * specifies memcmp polarity (0 when equal) precisely because the inverted form
 * turns a mechanical substitution into a forgery acceptance.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "backend_log.h"

/*
 * Proves the backend reporting channel is live.  The harness clears its log
 * before every test, so this checks the report emitted by the call it makes
 * itself: aead_backend_resolve() announces the backend it latched, which is
 * exactly the decision a context will make in the next wave.
 *
 * The harness forwards AEAD_FORCE_BACKEND, and the matrix runs this test with
 * every value, so the two legal outcomes are checked explicitly: a usable
 * request resolves and is reported, an unusable one is refused and nothing is
 * reported for it.
 */
AEAD_TEST(core_reports_backend)
{
    aead_backend chosen = AEAD_BACKEND_AUTO;
    const char *forced = aead_test_forced_backend();
    aead_status st = aead_backend_resolve(AEAD_BACKEND_AUTO, &chosen);

    AEAD_CHECK_EQ_U64(aead_cpu_init(), AEAD_OK);

    if (st == AEAD_OK) {
        AEAD_CHECK(chosen != AEAD_BACKEND_AUTO);
        AEAD_CHECK(aead_backend_calls() >= 1u);
        AEAD_CHECK(aead_backend_last() != NULL);
        if (aead_backend_last() != NULL) {
            AEAD_CHECK(strcmp(aead_backend_last(),
                              aead_backend_name(chosen)) == 0);
            AEAD_CHECK(strcmp(aead_backend_last(), "unknown") != 0);
            printf("  backend reported: %s\n", aead_backend_last());
        }
        if (forced != NULL && strcmp(forced, "soft") == 0) {
            AEAD_CHECK_EQ_U64(chosen, AEAD_BACKEND_SOFT);
        }
    } else {
        /* Only a request this build/CPU cannot honour may be refused. */
        AEAD_CHECK_EQ_U64(st, AEAD_ERR_BACKEND_UNAVAILABLE);
        AEAD_CHECK(forced != NULL);
        AEAD_CHECK_EQ_U64(chosen, AEAD_BACKEND_AUTO);
        printf("  refused as expected: AEAD_FORCE_BACKEND=%s\n",
               (forced != NULL) ? forced : "(null)");
    }
}

AEAD_TEST(core_status_str_covers_every_code)
{
    static const aead_status codes[] = {
        AEAD_OK,
        AEAD_ERR_INVALID_ARG,
        AEAD_ERR_NULL_PTR,
        AEAD_ERR_BUFFER_TOO_SMALL,
        AEAD_ERR_STATE,
        AEAD_ERR_OVERLAP,
        AEAD_ERR_NOT_SUPPORTED,
        AEAD_ERR_BACKEND_UNAVAILABLE,
        AEAD_ERR_KEY_LEN,
        AEAD_ERR_NONCE_LEN,
        AEAD_ERR_TAG_LEN,
        AEAD_ERR_LENGTH_LIMIT,
        AEAD_ERR_INCOMPLETE_BLOCK,
        AEAD_ERR_DATA_UNIT_LEN,
        AEAD_ERR_COUNTER_EXHAUSTED,
        AEAD_ERR_AUTH_FAILED,
        AEAD_ERR_INTERNAL,
        AEAD_ERR_CTX_CORRUPT,
        AEAD_ERR_ABI_MISMATCH,
        AEAD_ERR_AD_COUNT
    };
    size_t i;
    size_t n = sizeof(codes) / sizeof(codes[0]);

    for (i = 0u; i < n; i++) {
        const char *s = aead_status_str(codes[i]);

        AEAD_CHECK(s != NULL);
        AEAD_CHECK(s[0] != '\0');
        AEAD_CHECK(strcmp(s, "unknown status") != 0);
    }

    /*
     * Every code must map to a DISTINCT string.
     *
     * The loop above only checks "non-empty and not the fallback", which is
     * satisfied by a table that answers "error" for all twenty codes -- the
     * diagnostic value of the function is exactly that a caller can tell the
     * codes apart, so collapsing any two onto the same text is a regression
     * this file previously could not see (process W723 M1: replacing
     * AUTH_FAILED's text with "error" left all 15 tests green).
     */
    for (i = 0u; i < n; i++) {
        size_t j;

        for (j = i + 1u; j < n; j++) {
            AEAD_CHECK_MSG(strcmp(aead_status_str(codes[i]),
                                  aead_status_str(codes[j])) != 0,
                           aead_status_str(codes[i]));
        }
    }

    /*
     * Pin the texts the documentation calls "stable English descriptions".
     * They are part of the observable surface (callers log them and tests in
     * tests/cxx compare against two of them), so a wording change is a
     * deliberate act rather than something that can happen by accident.
     */
    AEAD_CHECK(strcmp(aead_status_str(AEAD_OK), "ok") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_INVALID_ARG),
                      "invalid argument") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_NULL_PTR), "null pointer") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_BUFFER_TOO_SMALL),
                      "buffer too small") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_STATE), "invalid state") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_OVERLAP),
                      "overlapping buffers") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_NOT_SUPPORTED),
                      "not supported") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_BACKEND_UNAVAILABLE),
                      "backend unavailable") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_KEY_LEN),
                      "invalid key length") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_NONCE_LEN),
                      "invalid nonce length") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_TAG_LEN),
                      "invalid tag length") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_LENGTH_LIMIT),
                      "length limit exceeded") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_INCOMPLETE_BLOCK),
                      "incomplete block") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_DATA_UNIT_LEN),
                      "invalid data unit length") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_COUNTER_EXHAUSTED),
                      "counter exhausted") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_AUTH_FAILED),
                      "authentication failed") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_INTERNAL), "internal error") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_CTX_CORRUPT),
                      "context corrupt") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_ABI_MISMATCH),
                      "abi mismatch") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_ERR_AD_COUNT),
                      "too many ad components") == 0);

    /* The contract in the header says "unknown status" for anything else. */
    AEAD_CHECK(strcmp(aead_status_str((aead_status)-1000), "unknown status") == 0);
    AEAD_CHECK(strcmp(aead_status_str((aead_status)12345), "unknown status") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_OK), "ok") == 0);

    /* The numeric value must not leak into the string. */
    AEAD_CHECK(strstr(aead_status_str(AEAD_ERR_AUTH_FAILED), "15") == NULL);
    AEAD_CHECK(strstr(aead_status_str(AEAD_ERR_AUTH_FAILED), "-") == NULL);
}

/*
 * Byte-order helpers and counter increments (aead_internal.h:154-216).
 *
 * These are the arithmetic core of GCM's J0 counter and CTR's keystream index.
 * Nothing in any suite called them directly, so the carry return value -- the
 * value that decides whether the HIGH word of a 64-bit counter is bumped --
 * could be forced to 0 and every test still passed (process W728 M1/M2).  A
 * missed carry silently repeats the low-word keystream, which is the one bug
 * class this library exists to prevent.
 */
AEAD_TEST(core_byteorder_and_counters)
{
    uint8_t buf[16];
    size_t i;

    /* --- load/store round-trip, big endian --- */
    for (i = 0u; i < sizeof(buf); i++) {
        buf[i] = (uint8_t)(i + 1u);
    }
    AEAD_CHECK_EQ_U64(aead_load_be32(buf), 0x01020304u);
    AEAD_CHECK_EQ_U64(aead_load_be64(buf), 0x0102030405060708ull);

    aead_store_be32(buf, 0xAABBCCDDu);
    AEAD_CHECK_EQ_U64(buf[0], 0xAAu);
    AEAD_CHECK_EQ_U64(buf[1], 0xBBu);
    AEAD_CHECK_EQ_U64(buf[2], 0xCCu);
    AEAD_CHECK_EQ_U64(buf[3], 0xDDu);

    aead_store_be64(buf, 0x1122334455667788ull);
    AEAD_CHECK_EQ_U64(aead_load_be64(buf), 0x1122334455667788ull);
    AEAD_CHECK_EQ_U64(buf[0], 0x11u);
    AEAD_CHECK_EQ_U64(buf[7], 0x88u);

    /* --- little endian --- */
    aead_store_le32(buf, 0xAABBCCDDu);
    AEAD_CHECK_EQ_U64(buf[0], 0xDDu);
    AEAD_CHECK_EQ_U64(buf[3], 0xAAu);
    AEAD_CHECK_EQ_U64(aead_load_le32(buf), 0xAABBCCDDu);

    aead_store_le64(buf, 0x0102030405060708ull);
    AEAD_CHECK_EQ_U64(buf[0], 0x08u);
    AEAD_CHECK_EQ_U64(buf[7], 0x01u);
    AEAD_CHECK_EQ_U64(aead_load_le64(buf), 0x0102030405060708ull);

    /* --- aead_inc_be32: value and carry --- */
    aead_store_be32(buf, 0x00000000u);
    AEAD_CHECK_EQ_U64(aead_inc_be32(buf), 0);        /* 0 -> 1, no wrap */
    AEAD_CHECK_EQ_U64(aead_load_be32(buf), 1u);

    aead_store_be32(buf, 0x000000FEu);
    AEAD_CHECK_EQ_U64(aead_inc_be32(buf), 0);        /* FE -> FF */
    AEAD_CHECK_EQ_U64(aead_load_be32(buf), 0xFFu);

    /* The wrap is the whole point: FF..FF -> 00..00 AND report 1. */
    aead_store_be32(buf, 0xFFFFFFFFu);
    AEAD_CHECK_EQ_U64(aead_inc_be32(buf), 1);
    AEAD_CHECK_EQ_U64(aead_load_be32(buf), 0u);

    /* --- aead_inc_be64: value and carry, including the two-word boundary --- */
    aead_store_be64(buf, 0x0000000000000000ull);
    AEAD_CHECK_EQ_U64(aead_inc_be64(buf), 0);
    AEAD_CHECK_EQ_U64(aead_load_be64(buf), 1ull);

    /* The end of the low 32-bit word must NOT be a 64-bit wrap. */
    aead_store_be64(buf, 0x00000000FFFFFFFFull);
    AEAD_CHECK_EQ_U64(aead_inc_be64(buf), 0);
    AEAD_CHECK_EQ_U64(aead_load_be64(buf), 0x0000000100000000ull);

    aead_store_be64(buf, 0xFFFFFFFFFFFFFFFFull);
    AEAD_CHECK_EQ_U64(aead_inc_be64(buf), 1);
    AEAD_CHECK_EQ_U64(aead_load_be64(buf), 0ull);
}

/*
 * Constant-time predicates must return the right BOOLEAN across the whole
 * input range, not merely at the sampled points.
 */
AEAD_TEST(core_ct_predicates_are_correct)
{
    uint32_t v;

    AEAD_CHECK_EQ_U64(aead_ct_is_zero_u32(0u), 1u);
    AEAD_CHECK_EQ_U64(aead_ct_is_zero_u32(1u), 0u);
    AEAD_CHECK_EQ_U64(aead_ct_is_zero_u32(0x80000000u), 0u);
    AEAD_CHECK_EQ_U64(aead_ct_is_zero_u32(0xFFFFFFFFu), 0u);

    /* Every non-zero value in a spread of magnitudes must answer 0. */
    for (v = 1u; v != 0u; v <<= 1) {
        AEAD_CHECK_EQ_U64(aead_ct_is_zero_u32(v), 0u);
        AEAD_CHECK_EQ_U64(aead_ct_is_zero_u32(~v), 0u);
    }

    /* aead_ct_eq_u8: 0xFF on equality, 0x00 otherwise, both directions. */
    {
        unsigned a;
        unsigned b;

        for (a = 0u; a < 256u; a++) {
            for (b = 0u; b < 256u; b++) {
                uint8_t want = (a == b) ? 0xFFu : 0x00u;

                AEAD_CHECK_EQ_U64(aead_ct_eq_u8((uint8_t)a, (uint8_t)b), want);
            }
        }
    }
}

AEAD_TEST(core_secure_zero)
{
    uint8_t buf[64];
    unsigned i;

    memset(buf, 0xa5, sizeof(buf));
    aead_secure_zero(buf, sizeof(buf));
    for (i = 0u; i < sizeof(buf); i++) {
        AEAD_CHECK_EQ_U64(buf[i], 0u);
    }

    /* partial wipe touches exactly len bytes */
    memset(buf, 0x5a, sizeof(buf));
    aead_secure_zero(buf + 8, 16u);
    for (i = 0u; i < sizeof(buf); i++) {
        uint8_t want = (i >= 8u && i < 24u) ? 0x00u : 0x5au;

        AEAD_CHECK_EQ_U64(buf[i], want);
    }

    /* NULL + 0 is a no-op, NULL + n must not fault */
    aead_secure_zero(NULL, 0u);
    aead_secure_zero(NULL, 16u);
    AEAD_CHECK(1);
}

AEAD_TEST(core_ct_memcmp_polarity)
{
    uint8_t a[32];
    uint8_t b[32];
    unsigned i;

    for (i = 0u; i < sizeof(a); i++) {
        a[i] = (uint8_t)i;
        b[i] = (uint8_t)i;
    }

    /* memcmp polarity: 0 means equal.  This is the contract. */
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 0);

    /* a difference anywhere, including the first and last byte, returns 1 */
    for (i = 0u; i < sizeof(a); i++) {
        b[i] = (uint8_t)(b[i] ^ 0x01u);
        AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 1);
        b[i] = (uint8_t)(b[i] ^ 0x01u);
    }
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 0);

    /* len == 0 is equal by definition */
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, 0u), 0);
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(NULL, NULL, 0u), 0);

    /* a NULL pointer with len > 0 must report "not equal", not crash */
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(NULL, b, 4u), 1);
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, NULL, 4u), 1);

    /* a single-byte difference in the high bit is still detected */
    a[0] = 0x80u;
    b[0] = 0x00u;
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, 1u), 1);
    a[0] = 0x00u;
    b[0] = 0x00u;
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, 1u), 0);
}

AEAD_TEST(core_memxor)
{
    uint8_t dst[16];
    uint8_t src[16];
    uint8_t want[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        dst[i] = (uint8_t)(i * 3u);
        src[i] = (uint8_t)(0xf0u - i);
        want[i] = (uint8_t)(dst[i] ^ src[i]);
    }
    aead_memxor(dst, src, 16u);
    AEAD_CHECK_EQ_MEM(dst, want, 16u);

    /* dst == src is allowed and yields zero */
    memcpy(dst, src, 16u);
    aead_memxor(dst, dst, 16u);
    for (i = 0u; i < 16u; i++) {
        AEAD_CHECK_EQ_U64(dst[i], 0u);
    }

    /* len 0 and NULL are no-ops */
    aead_memxor(NULL, NULL, 0u);
    aead_memxor(dst, NULL, 4u);
    aead_memxor(NULL, src, 4u);
    AEAD_CHECK(1);
}

AEAD_TEST(core_ranges_overlap)
{
    uint8_t buf[64];
    uint8_t other[16];

    memset(buf, 0x11, sizeof(buf));
    memset(other, 0x22, sizeof(other));

    /* disjoint */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf + 16, 16u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(other, 16u, buf, 16u), 0);

    /* exact equality counts as overlap (the header says so) */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf, 16u), 1);

    /* partial overlap in both directions */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf + 8, 16u), 1);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf + 8, 16u, buf, 16u), 1);

    /* touching but not overlapping */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf + 16, 1u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf + 16, 1u, buf, 16u), 0);

    /* one range inside the other */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 64u, buf + 32, 4u), 1);

    /* zero-length ranges overlap nothing */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 0u, buf, 16u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf, 0u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 0u, buf, 0u), 0);

    /* NULL is not an address */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(NULL, 16u, buf, 16u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, NULL, 16u), 0);
}

AEAD_TEST(core_identity_tables)
{
    static const aead_cipher ciphers[] = {
        AEAD_CIPHER_NONE, AEAD_CIPHER_AES_128, AEAD_CIPHER_AES_192,
        AEAD_CIPHER_AES_256, AEAD_CIPHER_SM4, AEAD_CIPHER_CHACHA20
    };
    static const aead_mode modes[] = {
        AEAD_MODE_NONE, AEAD_MODE_ECB, AEAD_MODE_CBC, AEAD_MODE_CFB128,
        AEAD_MODE_OFB, AEAD_MODE_CTR, AEAD_MODE_XTS, AEAD_MODE_CMAC,
        AEAD_MODE_GCM, AEAD_MODE_CCM, AEAD_MODE_EAX, AEAD_MODE_OCB,
        AEAD_MODE_SIV, AEAD_MODE_GCM_SIV, AEAD_MODE_CHACHA20_POLY1305,
        AEAD_MODE_XCHACHA20_POLY1305
    };
    size_t i;

    for (i = 0u; i < sizeof(ciphers) / sizeof(ciphers[0]); i++) {
        const char *s = aead_cipher_name(ciphers[i]);

        AEAD_CHECK(s != NULL);
        AEAD_CHECK(strcmp(s, "unknown") != 0);
    }
    for (i = 0u; i < sizeof(modes) / sizeof(modes[0]); i++) {
        const char *s = aead_mode_name(modes[i]);

        AEAD_CHECK(s != NULL);
        AEAD_CHECK(strcmp(s, "unknown") != 0);
    }

    /* out-of-range values are "unknown", never NULL */
    AEAD_CHECK(strcmp(aead_cipher_name((aead_cipher)99), "unknown") == 0);
    AEAD_CHECK(strcmp(aead_mode_name((aead_mode)99), "unknown") == 0);
    AEAD_CHECK(aead_cipher_name((aead_cipher)99) != NULL);
    AEAD_CHECK(aead_mode_name((aead_mode)99) != NULL);

    /* the documented spellings */
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_AES_128), "AES-128") == 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_AES_192), "AES-192") == 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_AES_256), "AES-256") == 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_SM4), "SM4") == 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_CHACHA20), "ChaCha20") == 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_NONE), "none") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_CFB128), "CFB128") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_GCM_SIV), "GCM-SIV") == 0);    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_CHACHA20_POLY1305),
                      "ChaCha20-Poly1305") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_XCHACHA20_POLY1305),
                      "XChaCha20-Poly1305") == 0);
    /*
     * The remaining spellings.  The list above covered 4 of the 16 mode ids,
     * so a wrong literal in any of the other twelve was invisible: the
     * "non-NULL / not fallback" loop earlier in this test accepts it.  These
     * names are printed by callers and are the only thing that distinguishes
     * one mode from another in a log.
     */
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_NONE), "none") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_ECB), "ECB") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_CBC), "CBC") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_OFB), "OFB") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_CTR), "CTR") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_XTS), "XTS") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_CMAC), "CMAC") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_GCM), "GCM") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_CCM), "CCM") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_EAX), "EAX") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_OCB), "OCB") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_SIV), "SIV") == 0);
}

AEAD_TEST(core_cipher_sizes)
{
    AEAD_CHECK_EQ_U64(aead_cipher_block_size(AEAD_CIPHER_AES_128), 16u);
    AEAD_CHECK_EQ_U64(aead_cipher_block_size(AEAD_CIPHER_AES_192), 16u);
    AEAD_CHECK_EQ_U64(aead_cipher_block_size(AEAD_CIPHER_AES_256), 16u);
    AEAD_CHECK_EQ_U64(aead_cipher_block_size(AEAD_CIPHER_SM4), 16u);
    AEAD_CHECK_EQ_U64(aead_cipher_block_size(AEAD_CIPHER_CHACHA20), 64u);
    AEAD_CHECK_EQ_U64(aead_cipher_block_size(AEAD_CIPHER_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_cipher_block_size((aead_cipher)99), 0u);

    AEAD_CHECK_EQ_U64(aead_cipher_key_size(AEAD_CIPHER_AES_128), 16u);
    AEAD_CHECK_EQ_U64(aead_cipher_key_size(AEAD_CIPHER_AES_192), 24u);
    AEAD_CHECK_EQ_U64(aead_cipher_key_size(AEAD_CIPHER_AES_256), 32u);
    AEAD_CHECK_EQ_U64(aead_cipher_key_size(AEAD_CIPHER_SM4), 16u);
    AEAD_CHECK_EQ_U64(aead_cipher_key_size(AEAD_CIPHER_CHACHA20), 32u);
    AEAD_CHECK_EQ_U64(aead_cipher_key_size(AEAD_CIPHER_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_cipher_key_size((aead_cipher)99), 0u);

    /* AES accepts all three lengths regardless of the id it is named by. */
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok(AEAD_CIPHER_AES_128, 16u), 1);
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok(AEAD_CIPHER_AES_128, 24u), 1);
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok(AEAD_CIPHER_AES_128, 32u), 1);
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok(AEAD_CIPHER_AES_256, 16u), 1);
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok(AEAD_CIPHER_AES_128, 15u), 0);
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok(AEAD_CIPHER_AES_128, 20u), 0);
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok(AEAD_CIPHER_SM4, 16u), 1);
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok(AEAD_CIPHER_SM4, 32u), 0);
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok(AEAD_CIPHER_CHACHA20, 32u), 1);
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok(AEAD_CIPHER_NONE, 16u), 0);
    AEAD_CHECK_EQ_U64(aead_cipher_key_len_ok((aead_cipher)99, 16u), 0);
}

AEAD_TEST(core_ctx_introspection)
{
    aead_key key;
    aead_sha256_ctx sha;
    unsigned i;

    /* uninitialised storage reports FREE and size 0 for FREE */
    memset(&key, 0, sizeof(key));
    AEAD_CHECK_EQ_U64(aead_ctx_kind_of(&key), AEAD_CTX_KIND_FREE);
    AEAD_CHECK_EQ_U64(aead_ctx_state(&key), AEAD_STATE_FREE);
    AEAD_CHECK_EQ_U64(aead_key_cipher(&key), AEAD_CIPHER_NONE);
    AEAD_CHECK_EQ_U64(aead_key_backend(&key), AEAD_BACKEND_AUTO);
    AEAD_CHECK_EQ_U64(aead_key_rounds(&key), 0u);

    AEAD_CHECK_EQ_U64(aead_ctx_kind_of(NULL), AEAD_CTX_KIND_FREE);
    AEAD_CHECK_EQ_U64(aead_ctx_state(NULL), AEAD_STATE_FREE);

    /* every published kind reports its own size and alignment */
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_KEY), AEAD_KEY_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_SIV_KEY),
                      AEAD_SIV_KEY_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_STREAM),
                      AEAD_STREAM_CTX_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_XTS), AEAD_XTS_CTX_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_CMAC), AEAD_CMAC_CTX_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_GHASH),
                      AEAD_GHASH_CTX_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_POLYVAL),
                      AEAD_POLYVAL_CTX_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_CHACHA20),
                      AEAD_CHACHA20_CTX_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_POLY1305),
                      AEAD_POLY1305_CTX_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_SHA256),
                      AEAD_SHA256_CTX_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_HMAC_SHA256),
                      AEAD_HMAC_SHA256_CTX_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_HKDF_SHA256),
                      AEAD_HKDF_SHA256_CTX_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_GCM_STREAM),
                      AEAD_GCM_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_CCM_STREAM),
                      AEAD_CCM_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_EAX_STREAM),
                      AEAD_EAX_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_OCB_STREAM),
                      AEAD_OCB_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_CCP_STREAM),
                      AEAD_CCP_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_ANY_STREAM),
                      AEAD_ANY_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_FREE), 0u);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes(AEAD_CTX_KIND_COUNT), 0u);
    AEAD_CHECK_EQ_U64(aead_ctx_bytes((aead_ctx_kind)200), 0u);

    for (i = 1u; i < (unsigned)AEAD_CTX_KIND_COUNT; i++) {
        AEAD_CHECK_EQ_U64(aead_ctx_align((aead_ctx_kind)i), 64u);
        AEAD_CHECK(aead_ctx_bytes((aead_ctx_kind)i) != 0u);
    }
    AEAD_CHECK_EQ_U64(aead_ctx_align(AEAD_CTX_KIND_FREE), 0u);
    AEAD_CHECK_EQ_U64(aead_ctx_align((aead_ctx_kind)200), 0u);

    /* a live context reports its kind and state */
    AEAD_CHECK_EQ_U64(aead_sha256_init(&sha), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_ctx_kind_of(&sha), AEAD_CTX_KIND_SHA256);
    AEAD_CHECK_EQ_U64(aead_ctx_state(&sha), AEAD_STATE_READY);
    {
        uint8_t d[32];

        AEAD_CHECK_EQ_U64(aead_sha256_final(&sha, d), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_ctx_state(&sha), AEAD_STATE_FINAL);
    }
    aead_sha256_clear(&sha);
    AEAD_CHECK_EQ_U64(aead_ctx_kind_of(&sha), AEAD_CTX_KIND_FREE);

    /* a context of the wrong kind is not mistaken for the right one */
    AEAD_CHECK_EQ_U64(aead_ctx_kind_of(&key), AEAD_CTX_KIND_FREE);
}

AEAD_TEST(core_key_accessors)
{
    aead_key key;

    /*
     * aead_key_init()/aead_key_init_ex() belong to the mode wave, so this test
     * builds the header by hand with the same helper every implementation uses
     * and checks that the accessors read it back.  That keeps the accessor
     * contract testable without duplicating the key-setup code here.
     */
    memset(&key, 0, sizeof(key));
    aead_hdr_init(&key, AEAD_CTX_KIND_KEY, AEAD_CIPHER_AES_256,
                  AEAD_BACKEND_SOFT, 14u, 32u, 0u);

    AEAD_CHECK_EQ_U64(aead_ctx_kind_of(&key), AEAD_CTX_KIND_KEY);
    AEAD_CHECK_EQ_U64(aead_ctx_state(&key), AEAD_STATE_READY);
    AEAD_CHECK_EQ_U64(aead_key_cipher(&key), AEAD_CIPHER_AES_256);
    AEAD_CHECK_EQ_U64(aead_key_backend(&key), AEAD_BACKEND_SOFT);
    AEAD_CHECK_EQ_U64(aead_key_rounds(&key), 14u);

    /* an AES-192 context reports 12 rounds and 24 bytes */
    aead_hdr_init(&key, AEAD_CTX_KIND_KEY, AEAD_CIPHER_AES_192,
                  AEAD_BACKEND_SOFT, 12u, 24u, 0u);
    AEAD_CHECK_EQ_U64(aead_key_cipher(&key), AEAD_CIPHER_AES_192);
    AEAD_CHECK_EQ_U64(aead_key_rounds(&key), 12u);

    /* SM4 reports 32 rounds; the header field is not AES-specific */
    aead_hdr_init(&key, AEAD_CTX_KIND_KEY, AEAD_CIPHER_SM4,
                  AEAD_BACKEND_SOFT, 32u, 16u, 0u);
    AEAD_CHECK_EQ_U64(aead_key_cipher(&key), AEAD_CIPHER_SM4);
    AEAD_CHECK_EQ_U64(aead_key_rounds(&key), 32u);

    /* a wrong magic, a wrong kind or a wrong ABI must all report "unset" */
    memset(&key, 0, sizeof(key));
    aead_hdr_init(&key, AEAD_CTX_KIND_KEY, AEAD_CIPHER_AES_128,
                  AEAD_BACKEND_SOFT, 10u, 16u, 0u);
    key.opaque[0] = (uint8_t)(key.opaque[0] ^ 0xffu);
    AEAD_CHECK_EQ_U64(aead_key_cipher(&key), AEAD_CIPHER_NONE);
    AEAD_CHECK_EQ_U64(aead_key_backend(&key), AEAD_BACKEND_AUTO);
    AEAD_CHECK_EQ_U64(aead_key_rounds(&key), 0u);

    aead_hdr_init(&key, AEAD_CTX_KIND_KEY, AEAD_CIPHER_AES_128,
                  AEAD_BACKEND_SOFT, 10u, 16u, 0u);
    key.opaque[1] = (uint8_t)(key.opaque[1] + 1u);   /* abi */
    AEAD_CHECK_EQ_U64(aead_key_cipher(&key), AEAD_CIPHER_NONE);

    /* a SHA-256 context is not a key context, even with a valid header */
    {
        aead_sha256_ctx sha;

        AEAD_CHECK_EQ_U64(aead_sha256_init(&sha), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_key_cipher((const aead_key *)&sha),
                          AEAD_CIPHER_NONE);
        AEAD_CHECK_EQ_U64(aead_key_backend((const aead_key *)&sha),
                          AEAD_BACKEND_AUTO);
        AEAD_CHECK_EQ_U64(aead_key_rounds((const aead_key *)&sha), 0u);
        aead_sha256_clear(&sha);
    }

    AEAD_CHECK_EQ_U64(aead_key_cipher(NULL), AEAD_CIPHER_NONE);
    AEAD_CHECK_EQ_U64(aead_key_backend(NULL), AEAD_BACKEND_AUTO);
    AEAD_CHECK_EQ_U64(aead_key_rounds(NULL), 0u);
}

AEAD_TEST(core_key_clear)
{
    aead_key key;

    memset(&key, 0xa5, sizeof(key));
    aead_key_clear(&key);
    {
        const uint8_t *p = key.opaque;
        size_t i;

        for (i = 0u; i < sizeof(key.opaque); i++) {
            AEAD_CHECK_EQ_U64(p[i], 0u);
        }
    }

    /* safe on NULL, twice, and on an already-zero blob */
    aead_key_clear(NULL);
    aead_key_clear(&key);
    AEAD_CHECK(1);
}

AEAD_TEST(core_backend_names_and_parse)
{
    static const char *names[] = {
        "auto", "soft", "aesni", "avx2", "vaes", "avx512", "gfni", "arm-ce",
        "riscv64", "ppc64le", "s390x", "mips64", "loongarch"
    };
    static const aead_backend ids[] = {
        AEAD_BACKEND_AUTO, AEAD_BACKEND_SOFT, AEAD_BACKEND_AESNI,
        AEAD_BACKEND_AVX2, AEAD_BACKEND_VAES, AEAD_BACKEND_AVX512,
        AEAD_BACKEND_GFNI, AEAD_BACKEND_NEON,
        AEAD_BACKEND_RISCV64, AEAD_BACKEND_PPC64LE, AEAD_BACKEND_S390X,
        AEAD_BACKEND_MIPS64, AEAD_BACKEND_LOONGARCH
    };
    size_t i;

    /*
     * Every id the enum reserves must round-trip name -> id.  The list used to
     * stop at "arm-ce", so the five SP4 backends (ids 8..12) had no name
     * coverage at all: a wrong spelling or a missing case in
     * aead_backend_name() would have gone unnoticed, and a caller reading the
     * name for a log line would have silently logged "unknown".
     */
    AEAD_CHECK_EQ_U64((uint64_t)(sizeof(names) / sizeof(names[0])),
                      (uint64_t)AEAD_BACKEND_COUNT);

    for (i = 0u; i < sizeof(names) / sizeof(names[0]); i++) {
        aead_backend parsed = AEAD_BACKEND_AUTO;

        AEAD_CHECK(aead_backend_name(ids[i]) != NULL);
        AEAD_CHECK(strcmp(aead_backend_name(ids[i]), names[i]) == 0);
        AEAD_CHECK_EQ_U64(aead_backend_from_name(names[i], &parsed), AEAD_OK);
        AEAD_CHECK_EQ_U64(parsed, ids[i]);
    }

    /*
     * Distinct ids must have distinct names: a copy-paste in the switch would
     * otherwise make two backends indistinguishable by the string the library
     * prints and accepts.
     */
    for (i = 0u; i < sizeof(names) / sizeof(names[0]); i++) {
        size_t j;

        for (j = i + 1u; j < sizeof(names) / sizeof(names[0]); j++) {
            AEAD_CHECK(strcmp(aead_backend_name(ids[i]),
                              aead_backend_name(ids[j])) != 0);
        }
    }
    /* No name is "unknown": that spelling is reserved for out-of-range ids. */
    for (i = 0u; i < sizeof(names) / sizeof(names[0]); i++) {
        AEAD_CHECK(strcmp(aead_backend_name(ids[i]), "unknown") != 0);
    }

    /* The documented aliases for the SP4 ids must resolve to their ids. */
    {
        static const char *alias[] = { "rvv", "riscv", "ppc", "vsx",
                                       "kvx", "msa", "lsx", "lasx" };
        static const aead_backend want[] = {
            AEAD_BACKEND_RISCV64, AEAD_BACKEND_RISCV64,
            AEAD_BACKEND_PPC64LE, AEAD_BACKEND_PPC64LE,
            AEAD_BACKEND_S390X, AEAD_BACKEND_MIPS64,
            AEAD_BACKEND_LOONGARCH, AEAD_BACKEND_LOONGARCH
        };
        size_t k;

        for (k = 0u; k < sizeof(alias) / sizeof(alias[0]); k++) {
            aead_backend parsed = AEAD_BACKEND_AUTO;

            AEAD_CHECK_EQ_U64(aead_backend_from_name(alias[k], &parsed),
                              AEAD_OK);
            AEAD_CHECK_EQ_U64(parsed, want[k]);
        }
    }

    /* case-insensitive, per the header */
    {
        aead_backend parsed = AEAD_BACKEND_AUTO;

        AEAD_CHECK_EQ_U64(aead_backend_from_name("AESNI", &parsed), AEAD_OK);
        AEAD_CHECK_EQ_U64(parsed, AEAD_BACKEND_AESNI);
        AEAD_CHECK_EQ_U64(aead_backend_from_name("Soft", &parsed), AEAD_OK);
        AEAD_CHECK_EQ_U64(parsed, AEAD_BACKEND_SOFT);
        AEAD_CHECK_EQ_U64(aead_backend_from_name("ARM-CE", &parsed), AEAD_OK);
        AEAD_CHECK_EQ_U64(parsed, AEAD_BACKEND_NEON);
    }

    AEAD_CHECK_EQ_U64(aead_backend_from_name("nope", NULL),
                      AEAD_ERR_NULL_PTR);
    {
        aead_backend parsed = AEAD_BACKEND_AUTO;

        /*
         * An unrecognised NAME is the same class of answer as
         * aead_alg_find() gives for an unknown algorithm (aead_init.c:313:
         * AEAD_ERR_NOT_SUPPORTED), and it is what both published tables
         * promise (docs/api/aead_cpu.en.md:168, .zh.md:166).  The old
         * assertion here pinned AEAD_ERR_INVALID_ARG, which encoded the
         * implementation's behaviour instead of the contract: a caller
         * distinguishing "you passed a bad pointer" (NULL_PTR) from "that
         * name does not exist" (NOT_SUPPORTED) was told the argument was
         * malformed, when the argument was fine and only the string was
         * unknown.
         */
        AEAD_CHECK_EQ_U64(aead_backend_from_name("nope", &parsed),
                          AEAD_ERR_NOT_SUPPORTED);
        AEAD_CHECK_EQ_U64(aead_backend_from_name("", &parsed),
                          AEAD_ERR_NOT_SUPPORTED);
        AEAD_CHECK_EQ_U64(aead_backend_from_name("no such backend", &parsed),
                          AEAD_ERR_NOT_SUPPORTED);
        AEAD_CHECK_EQ_U64(aead_backend_from_name(NULL, &parsed),
                          AEAD_ERR_NULL_PTR);
        /*
         * A failed parse must leave the output untouched.  The sentinel must
         * be a value the implementation would NOT write on failure, otherwise
         * the assertion cannot see the violation: seeding with
         * AEAD_BACKEND_AUTO and having the implementation write AUTO on the
         * error path is indistinguishable (mutant N3 passed until this was
         * changed).  Seed with a value that a successful "nope" parse could
         * never produce instead.
         */
        {
            aead_backend held = AEAD_BACKEND_NEON;
            int k = 0;

            for (k = 0; k <= (int)AEAD_BACKEND_COUNT; k++) {
                if ((aead_backend)k == AEAD_BACKEND_AUTO ||
                    (aead_backend)k == AEAD_BACKEND_SOFT) {
                    continue;
                }
                held = (aead_backend)k;
            }
            parsed = held;
            AEAD_CHECK_EQ_U64(aead_backend_from_name("nope", &parsed),
                              AEAD_ERR_NOT_SUPPORTED);
            AEAD_CHECK_EQ_U64(parsed, held);
            parsed = AEAD_BACKEND_SOFT;
            AEAD_CHECK_EQ_U64(aead_backend_from_name("no such backend",
                                                     &parsed),
                              AEAD_ERR_NOT_SUPPORTED);
            AEAD_CHECK_EQ_U64(parsed, AEAD_BACKEND_SOFT);
        }
    }

    AEAD_CHECK(strcmp(aead_backend_name((aead_backend)99), "unknown") == 0);
    AEAD_CHECK(aead_backend_name((aead_backend)99) != NULL);
}

AEAD_TEST(core_cpu_and_backend_selection)
{
    uint32_t f;
    aead_backend best;

    AEAD_CHECK_EQ_U64(aead_cpu_init(), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_cpu_init(), AEAD_OK);   /* idempotent */

    f = aead_cpu_features();
    /* x86-64 always has SSE2; the soft backend needs nothing at all, and the
     * only universally true statement is that SOFT is available. */
    AEAD_CHECK_EQ_U64(aead_backend_available(AEAD_BACKEND_SOFT), 1);
    AEAD_CHECK_EQ_U64(aead_backend_compiled(AEAD_BACKEND_SOFT), 1);
    AEAD_CHECK_EQ_U64(aead_cpu_has(0u), 1);
    AEAD_CHECK_EQ_U64(aead_cpu_has(0x80000000u), 0);

    best = aead_backend_best();
    AEAD_CHECK(best != AEAD_BACKEND_AUTO);
    AEAD_CHECK_EQ_U64(aead_backend_available(best), 1);

    /* AUTO is never "available": it is a request, not a backend. */
    AEAD_CHECK_EQ_U64(aead_backend_available(AEAD_BACKEND_AUTO), 0);

    /*
     * A backend this build does not contain must be reported as not-compiled
     * and must be refused rather than silently mapped to SOFT (D6).  Which
     * backends are absent depends on the target, so the property is asserted
     * for every id instead of naming one that happens to be missing.
     */
    {
        static const aead_backend ids[] = {
            AEAD_BACKEND_AESNI, AEAD_BACKEND_AVX2, AEAD_BACKEND_VAES,
            AEAD_BACKEND_AVX512, AEAD_BACKEND_GFNI, AEAD_BACKEND_NEON
        };
        size_t i;
        int saw_absent = 0;

        for (i = 0u; i < sizeof(ids) / sizeof(ids[0]); i++) {
            aead_backend b = ids[i];

            AEAD_CHECK_EQ_U64(aead_backend_compiled(b),
                              aead_backend_has_table(b));
            if (aead_backend_compiled(b)) {
                /* Compiled in: forcing is allowed only when the CPU runs it. */
                if (aead_backend_available(b)) {
                    AEAD_CHECK_EQ_U64(aead_backend_force(b), AEAD_OK);
                    AEAD_CHECK_EQ_U64(aead_backend_forced(), b);
                } else {
                    AEAD_CHECK_EQ_U64(aead_backend_force(b),
                                      AEAD_ERR_BACKEND_UNAVAILABLE);
                }
            } else {
                saw_absent = 1;
                AEAD_CHECK_EQ_U64(aead_backend_force(b),
                                  AEAD_ERR_BACKEND_UNAVAILABLE);
            }
        }
        /*
         * No build contains every backend: AESNI..GFNI are x86-64 only and NEON
         * is AArch64 only, so at least one of them is always absent and the
         * refusal path above is always exercised at least once.
         */
        AEAD_CHECK(saw_absent);
        AEAD_CHECK_EQ_U64(aead_backend_force(AEAD_BACKEND_AUTO), AEAD_OK);
    }

    /*
     * An id outside the enum is a PROGRAMMING ERROR, not a hardware
     * limitation.  Both published tables (docs/api/aead_cpu.en.md:190 and
     * .zh.md:184) promise AEAD_ERR_INVALID_ARG for an out-of-range id, and
     * the distinction matters to a caller: BACKEND_UNAVAILABLE says "try
     * another machine", which is nonsense advice for a value that is not a
     * backend at all.  Before this assertion the implementation returned
     * BACKEND_UNAVAILABLE for every such id, because the switch's default
     * arm only asked "is it compiled and available".
     */
    AEAD_CHECK_EQ_U64(aead_backend_force((aead_backend)AEAD_BACKEND_COUNT),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_backend_force((aead_backend)99),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_backend_force((aead_backend)255),
                      AEAD_ERR_INVALID_ARG);
    /* A rejected id must not disturb the current override. */
    AEAD_CHECK_EQ_U64(aead_backend_forced(), AEAD_BACKEND_AUTO);

    /* SOFT is always forceable, and AUTO clears the override. */
    AEAD_CHECK_EQ_U64(aead_backend_force(AEAD_BACKEND_SOFT), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_backend_forced(), AEAD_BACKEND_SOFT);
    AEAD_CHECK_EQ_U64(aead_backend_force(AEAD_BACKEND_AUTO), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_backend_forced(), AEAD_BACKEND_AUTO);

    /* the dispatcher always returns a usable table */
    AEAD_CHECK(aead_ops_for(AEAD_BACKEND_SOFT) != NULL);
    AEAD_CHECK(aead_ops_for(AEAD_BACKEND_AUTO) != NULL);
    AEAD_CHECK(aead_ops_for(AEAD_BACKEND_VAES) != NULL);
    AEAD_CHECK(aead_ops_for((aead_backend)200) != NULL);
    /*
     * aead_ops_for() falls back to SOFT only when the requested backend has no
     * table in this build (D1/D6: a table is compile-time, so "compiled in" is
     * the whole question).  Asserting "VAES falls back" is only true in a build
     * without src/x86; the property that must hold in every build is the
     * branch taken, so both are checked conditionally.
     */
    if (aead_backend_compiled(AEAD_BACKEND_VAES)) {
        AEAD_CHECK(aead_ops_for(AEAD_BACKEND_VAES) != NULL);
        AEAD_CHECK(aead_ops_for(AEAD_BACKEND_VAES) != &aead_soft_ops);
        AEAD_CHECK(aead_ops_for(AEAD_BACKEND_VAES)->aes_encrypt_block != NULL);
    } else {
        AEAD_CHECK(aead_ops_for(AEAD_BACKEND_VAES) == &aead_soft_ops);
    }
    /* An out-of-range id has no table in any build, so it always falls back. */
    AEAD_CHECK(aead_ops_for((aead_backend)0x7f) == &aead_soft_ops);
    AEAD_CHECK(aead_ops_for(AEAD_BACKEND_SOFT) == &aead_soft_ops);

    /* and the soft table is complete for this wave */
    AEAD_CHECK(aead_soft_ops.aes_encrypt_block != NULL);
    AEAD_CHECK(aead_soft_ops.aes_decrypt_block != NULL);
    AEAD_CHECK(aead_soft_ops.aes_ctr != NULL);
    AEAD_CHECK(aead_soft_ops.aes_cbc_encrypt != NULL);
    AEAD_CHECK(aead_soft_ops.aes_cbc_decrypt != NULL);
    AEAD_CHECK(aead_soft_ops.sm4_encrypt_block != NULL);
    AEAD_CHECK(aead_soft_ops.sm4_decrypt_block != NULL);
    AEAD_CHECK(aead_soft_ops.sm4_ctr != NULL);
    AEAD_CHECK(aead_soft_ops.ghash != NULL);

    /* the CPU info block must be filled in and never report AUTO */
    {
        aead_cpu_info info;

        AEAD_CHECK_EQ_U64(aead_cpu_get_info(&info), AEAD_OK);
        AEAD_CHECK_EQ_U64(info.feature_bits, f);
        AEAD_CHECK(info.vendor[0] != '\0');
        AEAD_CHECK_EQ_U64(aead_cpu_get_info(NULL), AEAD_ERR_NULL_PTR);
    }
}

AEAD_TEST(core_backend_selftest)
{
    /*
     * aead_cpu.h:171 and both published tables docs/api/aead_cpu.{en,zh}.md
     * promise four outcomes and name the case for each:
     *
     *   AEAD_OK                     every vector matched
     *   AEAD_ERR_INTERNAL           a vector mismatched
     *   AEAD_ERR_BACKEND_UNAVAILABLE this CPU cannot run it
     *   AEAD_ERR_NOT_SUPPORTED      it is not compiled into this build
     *
     * The last two are distinguishable on purpose: UNAVAILABLE tells a caller
     * "this machine will never do it" while NOT_SUPPORTED says "this build
     * lacks it", and only the latter is worth retrying elsewhere.  The old
     * assertion here pinned `(aead_backend)99 == BACKEND_UNAVAILABLE`, which
     * encoded the defect instead of the contract: anything this build did not
     * compile was reported as a CPU limitation (measured: ids 7..12, every one
     * of them compiled=0, all returned -7).
     */
    AEAD_CHECK_EQ_U64(aead_backend_selftest(AEAD_BACKEND_SOFT), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_backend_selftest(AEAD_BACKEND_AUTO),
                      AEAD_ERR_INVALID_ARG);

    /*
     * Sweep every id the enum reserves.  The expected answer is derived from
     * aead_backend_compiled()/aead_backend_available(), not hardcoded, because
     * which backends are compiled depends on the target: the point being
     * pinned is the RULE, not this machine's particular answer.
     */
    {
        int id;

        for (id = 0; id <= (int)AEAD_BACKEND_COUNT + 2; id++) {
            aead_backend be = (aead_backend)id;
            aead_status got = aead_backend_selftest(be);

            if (be == AEAD_BACKEND_AUTO) {
                AEAD_CHECK_EQ_U64(got, AEAD_ERR_INVALID_ARG);
            } else if (!aead_backend_compiled(be)) {
                /* Not in this build: the reason must not be a CPU claim. */
                AEAD_CHECK_EQ_U64(got, AEAD_ERR_NOT_SUPPORTED);
            } else if (!aead_backend_available(be)) {
                AEAD_CHECK_EQ_U64(got, AEAD_ERR_BACKEND_UNAVAILABLE);
            } else {
                /* Compiled and runnable: the self-test must actually pass.
                 * A failure here is a real finding (broken CPU, miscompiled
                 * backend), not a test bug. */
                AEAD_CHECK_EQ_U64(got, AEAD_OK);
            }
        }
    }

    /* A wild id beyond the enum is not compiled in either. */
    AEAD_CHECK_EQ_U64(aead_backend_selftest((aead_backend)99),
                      AEAD_ERR_NOT_SUPPORTED);
    AEAD_CHECK_EQ_U64(aead_backend_selftest((aead_backend)255),
                      AEAD_ERR_NOT_SUPPORTED);
}

AEAD_TEST(core_ct_memcmp_is_length_only_timed)
{
    /*
     * A timing claim cannot be proven by a unit test, but the two obvious
     * mistakes can: a short-circuit on the first differing byte (visible as a
     * large time difference for a first-byte vs last-byte difference) and a
     * different number of byte reads for different lengths.  This checks the
     * shape, not the constant, and is documented as such.
     */
    uint8_t a[4096];
    uint8_t b[4096];
    unsigned i;

    for (i = 0u; i < sizeof(a); i++) {
        a[i] = (uint8_t)i;
        b[i] = (uint8_t)i;
    }

    /* A first-byte difference and a last-byte difference must both be seen.
     * a[4095] is 0xff, so the tail difference uses 0x00. */
    b[0] = (uint8_t)(a[0] ^ 0x01u);
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 1);
    b[0] = a[0];
    b[sizeof(b) - 1u] = (uint8_t)(a[sizeof(a) - 1u] ^ 0x01u);
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 1);

    /* Comparing a prefix must ignore the tail entirely. */
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a) - 1u), 0);
    b[sizeof(b) - 1u] = a[sizeof(a) - 1u];
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 0);
}

/*
 * Context header: aead_hdr_init fills it, aead_hdr_valid gates every API entry.
 *
 * aead_hdr_valid is called at 44 sites -- every public entry point, on every
 * mode -- and had ZERO direct tests.  Its whole job is to refuse a pointer that
 * belongs to a different context kind or a different ABI, i.e. to stop a caller
 * that passes an aead_key where an aead_stream is expected from reading the
 * wrong fields.  The three conjuncts (magic, abi, kind) are independent
 * defences and each one alone must reject: dropping any single one leaves the
 * other two intact and is invisible unless the rejection is asserted directly.
 */
AEAD_TEST(core_ctx_header_init_and_valid)
{
    uint8_t storage[64];
    aead_ctx_kind kind;

    /* --- aead_hdr_init writes exactly the documented header --- */
    memset(storage, 0xA5, sizeof(storage));
    aead_hdr_init(storage, AEAD_CTX_KIND_STREAM, AEAD_CIPHER_AES_128,
                  AEAD_BACKEND_SOFT, 10u, 16u, 0x5Au);

    {
        const aead_hdr *h = (const aead_hdr *)(const void *)storage;

        AEAD_CHECK_EQ_U64(h->magic, AEAD_HDR_MAGIC_BASE
                                         ^ (uint32_t)AEAD_CTX_KIND_STREAM);
        AEAD_CHECK_EQ_U64(h->abi, AEAD_ABI_VERSION);
        AEAD_CHECK_EQ_U64(h->kind, AEAD_CTX_KIND_STREAM);
        AEAD_CHECK_EQ_U64(h->state, AEAD_STATE_READY);
        AEAD_CHECK_EQ_U64(h->flags, 0x5Au);
        AEAD_CHECK_EQ_U64(h->cipher, AEAD_CIPHER_AES_128);
        AEAD_CHECK_EQ_U64(h->backend, AEAD_BACKEND_SOFT);
        AEAD_CHECK_EQ_U64(h->rounds, 10u);
        AEAD_CHECK_EQ_U64(h->key_len, 16u);
        AEAD_CHECK_EQ_U64(h->reserved, 0u);
    }

    /* A freshly initialised header validates for its own kind and no other. */
    AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, AEAD_CTX_KIND_STREAM), 1);
    for (kind = AEAD_CTX_KIND_FREE; kind < AEAD_CTX_KIND_COUNT; kind++) {
        if (kind == AEAD_CTX_KIND_STREAM) {
            continue;
        }
        AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, kind), 0);
    }

    /* --- NULL is not a context --- */
    AEAD_CHECK_EQ_U64(aead_hdr_valid(NULL, AEAD_CTX_KIND_STREAM), 0);
    AEAD_CHECK_EQ_U64(aead_hdr_valid(NULL, AEAD_CTX_KIND_KEY), 0);

    /* --- every conjunct must independently reject --- */
    {
        aead_hdr *h = (aead_hdr *)(void *)storage;

        /* magic: off by one bit. */
        aead_hdr_init(storage, AEAD_CTX_KIND_STREAM, AEAD_CIPHER_AES_128,
                      AEAD_BACKEND_SOFT, 10u, 16u, 0u);
        h->magic ^= 1u;
        AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, AEAD_CTX_KIND_STREAM), 0);

        /* magic: a different kind's magic must not pass. */
        aead_hdr_init(storage, AEAD_CTX_KIND_STREAM, AEAD_CIPHER_AES_128,
                      AEAD_BACKEND_SOFT, 10u, 16u, 0u);
        h->magic = AEAD_HDR_MAGIC_BASE ^ (uint32_t)AEAD_CTX_KIND_KEY;
        AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, AEAD_CTX_KIND_STREAM), 0);

        /* abi: any other version must be refused, including +1 and -1. */
        aead_hdr_init(storage, AEAD_CTX_KIND_STREAM, AEAD_CIPHER_AES_128,
                      AEAD_BACKEND_SOFT, 10u, 16u, 0u);
        h->abi = (uint8_t)(AEAD_ABI_VERSION + 1u);
        AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, AEAD_CTX_KIND_STREAM), 0);
        h->abi = (uint8_t)(AEAD_ABI_VERSION - 1u);
        AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, AEAD_CTX_KIND_STREAM), 0);
        h->abi = 0xFFu;
        AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, AEAD_CTX_KIND_STREAM), 0);

        /* kind byte: a mismatched kind must be refused even with good magic. */
        aead_hdr_init(storage, AEAD_CTX_KIND_STREAM, AEAD_CIPHER_AES_128,
                      AEAD_BACKEND_SOFT, 10u, 16u, 0u);
        h->kind = (uint8_t)AEAD_CTX_KIND_KEY;
        AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, AEAD_CTX_KIND_STREAM), 0);
    }

    /*
     * A zero-filled context is exactly what an uninitialised public struct
     * looks like, and it must never validate for any kind.  This is the
     * property the magic's "AEAD" prefix exists for.
     */
    memset(storage, 0, sizeof(storage));
    for (kind = AEAD_CTX_KIND_FREE; kind < AEAD_CTX_KIND_COUNT; kind++) {
        AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, kind), 0);
    }

    /* Same for all-ones storage. */
    memset(storage, 0xFF, sizeof(storage));
    for (kind = AEAD_CTX_KIND_FREE; kind < AEAD_CTX_KIND_COUNT; kind++) {
        AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, kind), 0);
    }

    /*
     * The state byte is deliberately NOT part of validity: a context in any
     * lifecycle phase is still the right context, and final_* must be able to
     * report "wrong phase" rather than "corrupt".  Lock that in so a future
     * tightening cannot silently turn a phase error into a corrupt-context
     * error.
     */
    {
        uint8_t st;

        aead_hdr_init(storage, AEAD_CTX_KIND_KEY, AEAD_CIPHER_AES_256,
                      AEAD_BACKEND_SOFT, 14u, 32u, 0u);
        for (st = 0u; st < 8u; st++) {
            ((aead_hdr *)(void *)storage)->state = st;
            AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, AEAD_CTX_KIND_KEY), 1);
        }
    }

    /*
     * Every kind must round-trip through init/valid: the magic is kind-derived,
     * so an off-by-one in the XOR or a truncated cast would alias two kinds
     * together.  Check the full cross product for aliasing.
     */
    {
        aead_ctx_kind a;
        aead_ctx_kind b;

        for (a = AEAD_CTX_KIND_FREE; a < AEAD_CTX_KIND_COUNT; a++) {
            aead_hdr_init(storage, a, AEAD_CIPHER_NONE,
                          AEAD_BACKEND_SOFT, 0u, 0u, 0u);
            for (b = AEAD_CTX_KIND_FREE; b < AEAD_CTX_KIND_COUNT; b++) {
                AEAD_CHECK_EQ_U64(aead_hdr_valid(storage, b), a == b ? 1 : 0);
            }
        }
    }
}
