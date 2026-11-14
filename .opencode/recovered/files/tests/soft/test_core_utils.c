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

    /* The contract in the header says "unknown status" for anything else. */
    AEAD_CHECK(strcmp(aead_status_str((aead_status)-1000), "unknown status") == 0);
    AEAD_CHECK(strcmp(aead_status_str((aead_status)12345), "unknown status") == 0);
    AEAD_CHECK(strcmp(aead_status_str(AEAD_OK), "ok") == 0);

    /* The numeric value must not leak into the string. */
    AEAD_CHECK(strstr(aead_status_str(AEAD_ERR_AUTH_FAILED), "15") == NULL);
    AEAD_CHECK(strstr(aead_status_str(AEAD_ERR_AUTH_FAILED), "-") == NULL);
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

/*
 * The wipe body is as wide as the target stores in one volatile access (16
 * bytes where the compiler has __int128, 8 elsewhere), so every length and
 * every start alignment must still touch EXACTLY len bytes: one byte too many
 * would corrupt the caller's neighbouring field, one too few would leave key
 * material behind.  Both defects are invisible to the plain "wipe 64 bytes at
 * offset 0" case above.  The offset range covers a full 16-byte pre-alignment
 * run, because the body only widens once the pointer is 16-byte aligned.
 */
AEAD_TEST(core_secure_zero_all_lengths_and_alignments)
{
    /* 128 bytes with at most 17 + 80 touched, so the tail 31 bytes are a
     * canary: a store that overshoots the requested range lands in the canary
     * and fails an assertion instead of smashing the stack frame. */
    uint8_t buf[128];
    size_t off;
    size_t len;

    for (off = 0u; off < 18u; off++) {
        for (len = 0u; len <= 80u; len++) {
            size_t i;

            memset(buf, 0xa5, sizeof(buf));
            aead_secure_zero(buf + off, len);
            for (i = 0u; i < sizeof(buf); i++) {
                uint8_t want = (i >= off && i < off + len) ? 0x00u : 0xa5u;

                AEAD_CHECK_EQ_U64(buf[i], want);
            }
        }
    }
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
 * per-byte XORs, so diff is in 0..0xFF; aead_ct_is_zero_u32 computes
 * (diff-1) >> 31.  The shift amount is not observable for diff <= 0xFF
 * (>>30 and >>31 agree on the whole 0..0xFF domain -- verified in
 * SP311), but a test that only exercises single-byte differences in the
 * low bytes leaves the high bits of the accumulator untested.  This test
 * drives every high bit of a 4-byte difference so a future widening of
 * the accumulator (or a change in how diff is built) is caught.
        want[i] = (uint8_t)(dst[i] ^ src[i]);
AEAD_TEST(core_ct_memcmp_high_bits)
    aead_memxor(dst, src, 16u);
    AEAD_CHECK_EQ_MEM(dst, want, 16u);
    uint8_t b[4];
    /* dst == src is allowed and yields zero */
    memcpy(dst, src, 16u);
    aead_memxor(dst, dst, 16u);
    for (i = 0u; i < 16u; i++) {
        AEAD_CHECK_EQ_U64(dst[i], 0u);
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 0);

    /* one bit at a time, from bit 0 to bit 31 */
    for (bit = 0u; bit < 32u; bit++) {
        size_t byte = (size_t)(bit / 8u);
        uint8_t mask = (uint8_t)(1u << (bit % 8u));
    AEAD_CHECK(1);
        memset(b, 0, sizeof(b));
        b[byte] = mask;
        AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 1);
    }
    uint8_t buf[64];
    /* all bits set: detected */
    memset(b, 0xff, sizeof(b));
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 1);
    memset(other, 0x22, sizeof(other));
    /* equal again */
    memset(b, 0, sizeof(b));
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf + 16, 16u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(other, 16u, buf, 16u), 0);

    /* exact equality counts as overlap (the header says so) */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf, 16u), 1);
    uint8_t dst[16];
    /* partial overlap in both directions */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf + 8, 16u), 1);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf + 8, 16u, buf, 16u), 1);

    /* touching but not overlapping */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf + 16, 1u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf + 16, 1u, buf, 16u), 0);
        want[i] = (uint8_t)(dst[i] ^ src[i]);
    /* one range inside the other */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 64u, buf + 32, 4u), 1);
    AEAD_CHECK_EQ_MEM(dst, want, 16u);
    /* zero-length ranges overlap nothing */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 0u, buf, 16u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf, 0u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 0u, buf, 0u), 0);
    for (i = 0u; i < 16u; i++) {
        AEAD_CHECK_EQ_U64(dst[i], 0u);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(NULL, 16u, buf, 16u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, NULL, 16u), 0);
    /* len 0 and NULL are no-ops */
    aead_memxor(NULL, NULL, 0u);
AEAD_TEST(core_identity_tables)
    aead_memxor(NULL, src, 4u);
    static const aead_cipher ciphers[] = {
        AEAD_CIPHER_NONE, AEAD_CIPHER_AES_128, AEAD_CIPHER_AES_192,
        AEAD_CIPHER_AES_256, AEAD_CIPHER_SM4, AEAD_CIPHER_CHACHA20
AEAD_TEST(core_ranges_overlap)
    static const aead_mode modes[] = {
        AEAD_MODE_NONE, AEAD_MODE_ECB, AEAD_MODE_CBC, AEAD_MODE_CFB128,
        AEAD_MODE_OFB, AEAD_MODE_CTR, AEAD_MODE_XTS, AEAD_MODE_CMAC,
        AEAD_MODE_GCM, AEAD_MODE_CCM, AEAD_MODE_EAX, AEAD_MODE_OCB,
        AEAD_MODE_SIV, AEAD_MODE_GCM_SIV, AEAD_MODE_CHACHA20_POLY1305,
    memset(other, 0x22, sizeof(other));
    };
    /* disjoint */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf + 16, 16u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(other, 16u, buf, 16u), 0);
        const char *s = aead_cipher_name(ciphers[i]);
    /* strict physical overlap: exact equality of non-empty ranges overlaps */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf, 16u), 1);
        AEAD_CHECK(strcmp(s, "unknown") != 0);
    /* partial overlap in both directions */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf + 8, 16u), 1);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf + 8, 16u, buf, 16u), 1);

    /* touching but not overlapping */
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf + 16, 1u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf + 16, 1u, buf, 16u), 0);

    /* out-of-range values are "unknown", never NULL */
    AEAD_CHECK(strcmp(aead_cipher_name((aead_cipher)99), "unknown") == 0);
    AEAD_CHECK(strcmp(aead_mode_name((aead_mode)99), "unknown") == 0);
    AEAD_CHECK(aead_cipher_name((aead_cipher)99) != NULL);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 0u, buf, 16u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 16u, buf, 0u), 0);
    AEAD_CHECK_EQ_U64(aead_ranges_overlap(buf, 0u, buf, 0u), 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_AES_128), "AES-128") == 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_AES_192), "AES-192") == 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_AES_256), "AES-256") == 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_SM4), "SM4") == 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_CHACHA20), "ChaCha20") == 0);
    AEAD_CHECK(strcmp(aead_cipher_name(AEAD_CIPHER_NONE), "none") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_CFB128), "CFB128") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_GCM_SIV), "GCM-SIV") == 0);
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_CHACHA20_POLY1305),
        AEAD_CIPHER_NONE, AEAD_CIPHER_AES_128, AEAD_CIPHER_AES_192,
    AEAD_CHECK(strcmp(aead_mode_name(AEAD_MODE_XCHACHA20_POLY1305),
                      "XChaCha20-Poly1305") == 0);
    static const aead_mode modes[] = {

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
        "auto", "soft", "aesni", "avx2", "vaes", "avx512", "gfni", "arm-ce"
    };
    static const aead_backend ids[] = {
        AEAD_BACKEND_AUTO, AEAD_BACKEND_SOFT, AEAD_BACKEND_AESNI,
        AEAD_BACKEND_AVX2, AEAD_BACKEND_VAES, AEAD_BACKEND_AVX512,
        AEAD_BACKEND_GFNI, AEAD_BACKEND_NEON
    };
    size_t i;

    for (i = 0u; i < sizeof(names) / sizeof(names[0]); i++) {
        aead_backend parsed = AEAD_BACKEND_AUTO;

        AEAD_CHECK(aead_backend_name(ids[i]) != NULL);
        AEAD_CHECK(strcmp(aead_backend_name(ids[i]), names[i]) == 0);
        AEAD_CHECK_EQ_U64(aead_backend_from_name(names[i], &parsed), AEAD_OK);
        AEAD_CHECK_EQ_U64(parsed, ids[i]);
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

        AEAD_CHECK_EQ_U64(aead_backend_from_name("nope", &parsed),
                          AEAD_ERR_INVALID_ARG);
        AEAD_CHECK_EQ_U64(aead_backend_from_name(NULL, &parsed),
                          AEAD_ERR_NULL_PTR);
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
    AEAD_CHECK_EQ_U64(aead_cpu_init(), AEAD_OK);   /* idempotent */
                    AEAD_CHECK_EQ_U64(aead_backend_force(b),
                                      AEAD_ERR_BACKEND_UNAVAILABLE);
    /* x86-64 always has SSE2; the soft backend needs nothing at all, and the
     * only universally true statement is that SOFT is available. */
    AEAD_CHECK_EQ_U64(aead_backend_available(AEAD_BACKEND_SOFT), 1);
    AEAD_CHECK_EQ_U64(aead_backend_compiled(AEAD_BACKEND_SOFT), 1);
                                  AEAD_ERR_BACKEND_UNAVAILABLE);
    AEAD_CHECK_EQ_U64(aead_cpu_has(0x80000000u), 0);
        }
    best = aead_backend_best();
         * No build contains every backend: AESNI..GFNI are x86-64 only and NEON
         * is AArch64 only, so at least one of them is always absent and the
         * refusal path above is always exercised at least once.
    /* AUTO is never "available": it is a request, not a backend. */
    AEAD_CHECK_EQ_U64(aead_backend_available(AEAD_BACKEND_AUTO), 0);
        AEAD_CHECK_EQ_U64(aead_backend_force(AEAD_BACKEND_AUTO), AEAD_OK);
    /*
     * A backend this build does not contain must be reported as not-compiled
     * and must be refused rather than silently mapped to SOFT (D6).  Which
     * backends are absent depends on the target, so the property is asserted
     * for every id instead of naming one that happens to be missing.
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
    /* SOFT has a real self-test in this wave; AUTO is a request, not a
     * backend, and every other id is not compiled in yet. */
    AEAD_CHECK_EQ_U64(aead_backend_selftest(AEAD_BACKEND_SOFT), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_backend_selftest(AEAD_BACKEND_AUTO),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_backend_selftest((aead_backend)99),
                      AEAD_ERR_BACKEND_UNAVAILABLE);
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
    AEAD_CHECK(aead_soft_ops.aes_cbc_encrypt != NULL);
    AEAD_CHECK(aead_soft_ops.aes_cbc_decrypt != NULL);
    AEAD_CHECK(aead_soft_ops.sm4_encrypt_block != NULL);
    AEAD_CHECK(aead_soft_ops.sm4_decrypt_block != NULL);
    AEAD_CHECK(aead_soft_ops.sm4_ctr != NULL);
    AEAD_CHECK(aead_soft_ops.ghash != NULL);
    /* A first-byte difference and a last-byte difference must both be seen.
    /* the CPU info block must be filled in and never report AUTO */
    b[0] = (uint8_t)(a[0] ^ 0x01u);
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 1);
    b[0] = a[0];
    b[sizeof(b) - 1u] = (uint8_t)(a[sizeof(a) - 1u] ^ 0x01u);
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 1);
        AEAD_CHECK(info.vendor[0] != '\0');
        AEAD_CHECK_EQ_U64(aead_cpu_get_info(NULL), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a) - 1u), 0);
    b[sizeof(b) - 1u] = a[sizeof(a) - 1u];
    AEAD_CHECK_EQ_U64(aead_ct_memcmp(a, b, sizeof(a)), 0);
AEAD_TEST(core_backend_selftest)
{
    /* SOFT has a real self-test in this wave; AUTO is a request, not a
     * backend, and every other id is not compiled in yet. */
    AEAD_CHECK_EQ_U64(aead_backend_selftest(AEAD_BACKEND_SOFT), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_backend_selftest(AEAD_BACKEND_AUTO),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_backend_selftest((aead_backend)99),
                      AEAD_ERR_BACKEND_UNAVAILABLE);
}

AEAD_TEST(core_ct_memcmp_is_length_only_timed)
