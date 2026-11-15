/*
 * test_rc4_multi.c -- KAT, stream independence and gate/execution-count tests
 * for the 4-stream AVX2 RC4 kernel (src/x86/rc4_multi_avx2.c).
 *
 * The kernel is an INTERNAL entry point, reached directly; this file is
 * compiled WITHOUT ISA flags and only proves byte-identity with the portable
 * aead_rc4_crypt(), never that the test binary needs AVX2.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"

#include "aead_rc4_multi_internal.h"

#include <aead/aead_rc4.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RC4_MULTI_LANES 4u

AEAD_TEST(rc4_multi4_matches_soft)
{
    static const char *const keys_text[RC4_MULTI_LANES] = {
        "Key", "Plaintext", "Wiki", "Secret"
    };
    static const size_t klen[RC4_MULTI_LANES] = { 3u, 9u, 4u, 6u };
    static const uint8_t in[64] = {
        0xf0u, 0x0eu, 0x0du, 0x0cu, 0x0bu, 0x0au, 0x09u, 0x08u,
        0x07u, 0x06u, 0x05u, 0x04u, 0x03u, 0x02u, 0x01u, 0x00u,
        0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u,
        0x18u, 0x19u, 0x1au, 0x1bu, 0x1cu, 0x1du, 0x1eu, 0x1fu,
        0x20u, 0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u,
        0x28u, 0x29u, 0x2au, 0x2bu, 0x2cu, 0x2du, 0x2eu, 0x2fu,
        0x30u, 0x31u, 0x32u, 0x33u, 0x34u, 0x35u, 0x36u, 0x37u,
        0x38u, 0x39u, 0x3au, 0x3bu, 0x3cu, 0x3du, 0x3eu, 0x3fu
    };
    const uint8_t *keys[RC4_MULTI_LANES];
    uint8_t in4[RC4_MULTI_LANES * 64u];
    uint8_t got[RC4_MULTI_LANES * 64u];
    uint8_t ref[64];
    aead_rc4_ctx ctx;
    unsigned r;
    size_t i;

    for (r = 0u; r < RC4_MULTI_LANES; r++) {
        keys[r] = (const uint8_t *)keys_text[r];
        memcpy(in4 + 64u * r, in, sizeof(in));
    }
    aead_rc4_multi4_xor(keys, klen, in4, sizeof(in), got);

    /* Every lane must equal the portable stream for its own key, not just
     * lane 0: this pins all four S-boxes. */
    for (r = 0u; r < RC4_MULTI_LANES; r++) {
        AEAD_CHECK(aead_rc4_init(&ctx, (const uint8_t *)keys_text[r],
                                 klen[r]) == AEAD_OK);
        AEAD_CHECK(aead_rc4_crypt(&ctx, in, sizeof(in), ref) == AEAD_OK);
        for (i = 0u; i < sizeof(in); i++) {
            AEAD_CHECK_EQ_U64((uint64_t)got[64u * r + i],
                              (uint64_t)ref[i]);
        }
    }
}

AEAD_TEST(rc4_multi4_same_key_is_independent)
{
    static const uint8_t key[4] = { 1u, 2u, 3u, 4u };
    static const size_t klen = 4u;
    uint8_t in[32];
    uint8_t in4[RC4_MULTI_LANES * 32u];
    uint8_t got[RC4_MULTI_LANES * 32u];
    uint8_t ref[32];
    const uint8_t *keys[RC4_MULTI_LANES];
    size_t kl[RC4_MULTI_LANES];
    aead_rc4_ctx ctx;
    unsigned r;
    size_t i;

    for (i = 0u; i < sizeof(in); i++) {
        in[i] = (uint8_t)(i * 3u + 1u);
    }
    for (r = 0u; r < RC4_MULTI_LANES; r++) {
        keys[r] = key;
        kl[r] = klen;
        memcpy(in4 + 32u * r, in, sizeof(in));
    }
    aead_rc4_multi4_xor(keys, kl, in4, sizeof(in), got);

    /* All four lanes share one key, so every lane's keystream (input XOR
     * output) must equal the portable keystream for that key. */
    AEAD_CHECK(aead_rc4_init(&ctx, key, klen) == AEAD_OK);
    AEAD_CHECK(aead_rc4_keystream(&ctx, ref, sizeof(ref)) == AEAD_OK);
    for (r = 0u; r < RC4_MULTI_LANES; r++) {
        for (i = 0u; i < sizeof(in); i++) {
            AEAD_CHECK_EQ_U64(
                (uint64_t)(uint8_t)(in[i] ^ got[32u * r + i]),
                (uint64_t)ref[i]);
        }
    }
}
AEAD_TEST(rc4_multi_len_zero_is_noop)
{
    static const uint8_t key[4] = { 5u, 6u, 7u, 8u };
    const size_t klen = 4u;
    const uint8_t *keys[RC4_MULTI_LANES];
    size_t kl[RC4_MULTI_LANES];
    uint8_t out[RC4_MULTI_LANES];
    uint8_t sentinel[RC4_MULTI_LANES];
    uint64_t before;
    uint64_t after;
    unsigned r;

    for (r = 0u; r < RC4_MULTI_LANES; r++) {
        keys[r] = key;
        kl[r] = klen;
        sentinel[r] = (uint8_t)(0xA0u + r);
        out[r] = sentinel[r];
    }

    before = aead_rc4_multi_calls();
    /* len == 0 writes nothing and reads no input (in may be NULL). */
    aead_rc4_multi4_xor(keys, kl, NULL, 0u, out);
    after = aead_rc4_multi_calls();

    /* The kernel body still ran (KSA for four lanes), so it counts. */
    AEAD_CHECK_EQ_U64(after - before, 1u);
    for (r = 0u; r < RC4_MULTI_LANES; r++) {
        AEAD_CHECK_EQ_U64((uint64_t)out[r], (uint64_t)sentinel[r]);
    }
}

AEAD_TEST(rc4_multi_calls_count_real_invocations)
{
    static const uint8_t key[4] = { 9u, 8u, 7u, 6u };
    static const size_t klen = 4u;
    const uint8_t *keys[RC4_MULTI_LANES];
    size_t kl[RC4_MULTI_LANES];
    uint8_t in[RC4_MULTI_LANES * 16u];
    uint8_t out[RC4_MULTI_LANES * 16u];
    unsigned r;
    uint64_t before;
    uint64_t after;
    size_t i;

    for (r = 0u; r < RC4_MULTI_LANES; r++) {
        for (i = 0u; i < 16u; i++) {
            in[16u * r + i] = (uint8_t)i;
        }
        keys[r] = key;
        kl[r] = klen;
    }

    aead_rc4_multi_reset_calls();
    AEAD_CHECK_EQ_U64(aead_rc4_multi_calls(), 0u);

    before = aead_rc4_multi_calls();
    aead_rc4_multi4_xor(keys, kl, in, 16u, out);
    after = aead_rc4_multi_calls();
    AEAD_CHECK_EQ_U64(after - before, 1u);

    aead_rc4_multi_reset_calls();
    AEAD_CHECK_EQ_U64(aead_rc4_multi_calls(), 0u);
}
