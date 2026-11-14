/*
 * test_cmac_soft.c -- CMAC over AES and over SM4.
 *
 * This file exists because the CMAC primitive was once hard-wired to AES: the
 * single aead_cmac_subkeys() called the AES block function unconditionally, so
 * an SM4 caller passed a 128-byte SM4 schedule where AES round keys were
 * expected and a round count of 32 where AES allows 10/12/14. Every SM4-CMAC
 * value was therefore wrong. The contract (aead_modes.h: "`key` must be an AES
 * or SM4 context") requires SM4-CMAC, so the fix is tested here, per cipher,
 * with no shared code path left that could confuse the two.
 *
 * SM4 vectors: no official CMAC-over-SM4 KAT is published, so the expected
 * values were produced with an INDEPENDENT implementation (the `cryptography`
 * package's CMAC with algorithms.SM4, cross-checked against the same package's
 * SM4-ECB for L = E(K, 0^128) and a separate dbl() in Python). They are
 * therefore external evidence, not a snapshot of this code's own output.
 * The generation script is .opencode/tmp/sm4cmac_ref.py.
 *
 * AES vectors: RFC 4493 section 4, unchanged from the AES suite, repeated here
 * so a change to the shared generic body cannot break AES unnoticed.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"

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

/* Multiply a block by x, SP 800-38B convention.  Written out here so the
 * expected K1/K2 can be checked without calling the code under test. */
static void ref_dbl(uint8_t out[16], const uint8_t in[16])
{
    uint32_t msb = (uint32_t)(in[0] >> 7);
    uint32_t mask = 0u - msb;
    unsigned i;

    for (i = 0u; i + 1u < 16u; i++) {
        out[i] = (uint8_t)((in[i] << 1) | (uint8_t)(in[i + 1u] >> 7));
    }
    out[15] = (uint8_t)(in[15] << 1);
    out[15] = (uint8_t)(out[15] ^ (uint8_t)(0x87u & mask));
}

/* ------------------------------------------------------------------ */
/* SM4: subkeys are dbl(E_SM4(K, 0)) and dbl(K1)                       */
/* ------------------------------------------------------------------ */

AEAD_TEST(cmac_soft_sm4_subkeys_are_doubled_encryption_of_zero)
{
    static const uint8_t key[16] = {
        0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xabu, 0xcdu, 0xefu,
        0xfeu, 0xdcu, 0xbau, 0x98u, 0x76u, 0x54u, 0x32u, 0x10u
    };
    static const char *l_hex = "2677f46b09c122cc975533105bd4a22a";
    static const char *k1_hex = "4cefe8d6138245992eaa6620b7a94454";
    static const char *k2_hex = "99dfd1ac27048b325d54cc416f5288a8";
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t l[16];
    uint8_t k1[16];
    uint8_t k2[16];
    uint8_t want_l[16];
    uint8_t want_k1[16];
    uint8_t want_k2[16];
    uint8_t zero[16];
    uint8_t dbl_l[16];
    uint8_t dbl_k1[16];

    AEAD_CHECK(decode(l_hex, want_l, sizeof(want_l)) == 16u);
    AEAD_CHECK(decode(k1_hex, want_k1, sizeof(want_k1)) == 16u);
    AEAD_CHECK(decode(k2_hex, want_k2, sizeof(want_k2)) == 16u);

    memset(zero, 0, sizeof(zero));
    aead_sm4_expand_key(rk, key);

    /* L must be the SM4 encryption of a zero block, checked against the
     * independent reference value. */
    aead_sm4_encrypt_block_soft(l, zero, rk);
    AEAD_CHECK_EQ_MEM(l, want_l, 16u);

    /* The subkeys must be exactly the two doublings of that L.  This is the
     * property that the AES-hard-wired version violated: it produced
     * dbl(AES(0)) with a bogus schedule instead. */
    ref_dbl(dbl_l, l);
    ref_dbl(dbl_k1, dbl_l);
    AEAD_CHECK_EQ_MEM(dbl_l, want_k1, 16u);
    AEAD_CHECK_EQ_MEM(dbl_k1, want_k2, 16u);

    aead_cmac_subkeys_sm4(k1, k2, rk);
    AEAD_CHECK_EQ_MEM(k1, want_k1, 16u);
    AEAD_CHECK_EQ_MEM(k2, want_k2, 16u);

    /* K1 != K2 and neither is the zero block: a stub returning zeros would
     * otherwise pass the "doubling" identities above trivially. */
    AEAD_CHECK(memcmp(k1, k2, 16u) != 0);
    AEAD_CHECK(memcmp(k1, zero, 16u) != 0);
}

/* ------------------------------------------------------------------ */
/* SM4: full CMAC values                                               */
/* ------------------------------------------------------------------ */

AEAD_TEST(cmac_soft_sm4_kat)
{
    static const uint8_t key[16] = {
        0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xabu, 0xcdu, 0xefu,
        0xfeu, 0xdcu, 0xbau, 0x98u, 0x76u, 0x54u, 0x32u, 0x10u
    };
    struct sm4_case {
        const char *id;
        const char *msg_hex;   /* "" means empty */
        const char *tag_hex;
    };
    static const struct sm4_case cases[] = {
        { "empty message (K2 padding path)",
          "",
          "29e154322e5c7bd8ee6a25ba549b24bc" },
        { "one full block, message == key (K1 path)",
          "0123456789abcdeffedcba9876543210",
          "492950917932f9852dd47d1ba1aeb534" },
        { "one zero block (K1 path, no padding bit)",
          "00000000000000000000000000000000",
          "909f5e6ed15518c01252302383c63e8c" },
        { "17 bytes (one CBC block + padded tail)",
          "000102030405060708090a0b0c0d0e0f10",
          "f2502b5e191ef735da559cc453b68399" },
        { "32 bytes (one CBC block + K1 block)",
          "000102030405060708090a0b0c0d0e0f"
          "101112131415161718191a1b1c1d1e1f",
          "9faa86ca987a5c834083c4b79601e12b" },
        { "64 bytes (three CBC blocks + K1 block)",
          "000102030405060708090a0b0c0d0e0f"
          "101112131415161718191a1b1c1d1e1f"
          "202122232425262728292a2b2c2d2e2f"
          "303132333435363738393a3b3c3d3e3f",
          "c7989b593d5cba8d9cb2cedc515b4e88" },
        { "ASCII text, 20 bytes (padded tail)",
          "534d342d434d4143207465737420766563746f72",
          "423c58f2fe5e791d88af9a91fbe34aef" }
    };
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t k1[16];
    uint8_t k2[16];
    uint8_t msg[64];
    uint8_t want[16];
    uint8_t got[16];
    size_t c;

    aead_sm4_expand_key(rk, key);
    aead_cmac_subkeys_sm4(k1, k2, rk);

    for (c = 0u; c < sizeof(cases) / sizeof(cases[0]); c++) {
        size_t len = decode(cases[c].msg_hex, msg, sizeof(msg));

        AEAD_CHECK_MSG(len != (size_t)-1, cases[c].id);
        AEAD_CHECK_MSG(decode(cases[c].tag_hex, want, sizeof(want)) == 16u,
                       cases[c].id);
        aead_cmac_compute_sm4(got, rk, k1, k2, msg, len);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
    }
}

AEAD_TEST(cmac_soft_sm4_second_key)
{
    /* A second key, so a coincidence on one schedule cannot carry the test. */
    static const uint8_t key[16] = {
        0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
        0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu
    };
    static const char *l_hex = "1e9634b770f9aebaa9344f5aff9f82a3";
    static const char *k1_hex = "3d2c696ee1f35d7552689eb5ff3f0546";
    static const char *empty_hex = "4dcf78c73b13a3b9494de1152e66e9ef";
    static const char *m32_hex = "b9059acad8b81dbffc8e2485df452bbf";
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t zero[16];
    uint8_t l[16];
    uint8_t k1[16];
    uint8_t k2[16];
    uint8_t want_l[16];
    uint8_t want_k1[16];
    uint8_t want_tag[16];
    uint8_t msg[32];
    uint8_t got[16];
    unsigned i;

    memset(zero, 0, sizeof(zero));
    AEAD_CHECK(decode(l_hex, want_l, sizeof(want_l)) == 16u);
    AEAD_CHECK(decode(k1_hex, want_k1, sizeof(want_k1)) == 16u);

    aead_sm4_expand_key(rk, key);
    aead_sm4_encrypt_block_soft(l, zero, rk);
    AEAD_CHECK_EQ_MEM(l, want_l, 16u);

    aead_cmac_subkeys_sm4(k1, k2, rk);
    AEAD_CHECK_EQ_MEM(k1, want_k1, 16u);
    /* K2 must be dbl(K1), not an independent value. */
    {
        uint8_t dbl[16];

        ref_dbl(dbl, k1);
        AEAD_CHECK_EQ_MEM(k2, dbl, 16u);
    }

    AEAD_CHECK(decode(empty_hex, want_tag, sizeof(want_tag)) == 16u);
    aead_cmac_compute_sm4(got, rk, k1, k2, NULL, 0u);
    AEAD_CHECK_EQ_MEM(got, want_tag, 16u);

    for (i = 0u; i < sizeof(msg); i++) {
        msg[i] = (uint8_t)i;
    }
    AEAD_CHECK(decode(m32_hex, want_tag, sizeof(want_tag)) == 16u);
    aead_cmac_compute_sm4(got, rk, k1, k2, msg, sizeof(msg));
    AEAD_CHECK_EQ_MEM(got, want_tag, 16u);
}

/* ------------------------------------------------------------------ */
/* AES: RFC 4493, repeated to guard the shared generic body            */
/* ------------------------------------------------------------------ */

AEAD_TEST(cmac_soft_aes_rfc4493)
{
    static const uint8_t key[16] = {
        0x2bu, 0x7eu, 0x15u, 0x16u, 0x28u, 0xaeu, 0xd2u, 0xa6u,
        0xabu, 0xf7u, 0x15u, 0x88u, 0x09u, 0xcfu, 0x4fu, 0x3cu
    };
    static const char *msg_hex[4] = {
        "",
        "6bc1bee22e409f96e93d7e117393172a",
        "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
        "30c81c46a35ce411",
        "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
        "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710"
    };
    static const char *tag_hex[4] = {
        "bb1d6929e95937287fa37d129b756746",
        "070a16b46b4d4144f79bdd9dd04a287c",
        "dfa66747de9ae63030ca32611497c827",
        "51f0bebf7e3b9d92fc49741779363cfe"
    };
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t k1[16];
    uint8_t k2[16];
    uint8_t msg[64];
    uint8_t want[16];
    uint8_t got[16];
    unsigned rounds = 0u;
    unsigned c;

    aead_aes_expand_key(rk, key, sizeof(key), &rounds);
    aead_cmac_subkeys_aes(k1, k2, rk, rounds);

    for (c = 0u; c < 4u; c++) {
        size_t len = decode(msg_hex[c], msg, sizeof(msg));

        AEAD_CHECK_MSG(len != (size_t)-1, "msg hex");
        AEAD_CHECK_MSG(decode(tag_hex[c], want, sizeof(want)) == 16u,
                       "tag hex");
        aead_cmac_compute_aes(got, rk, rounds, k1, k2, msg, len);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
    }

    /* The AES alias must be byte-identical to the explicit AES entry point. */
    {
        uint8_t alias_k1[16];
        uint8_t alias_k2[16];
        uint8_t alias_tag[16];

        aead_cmac_subkeys(alias_k1, alias_k2, rk, rounds);
        AEAD_CHECK_EQ_MEM(alias_k1, k1, 16u);
        AEAD_CHECK_EQ_MEM(alias_k2, k2, 16u);

        aead_cmac_compute(alias_tag, rk, rounds, k1, k2, msg, 16u);
        aead_cmac_compute_aes(got, rk, rounds, k1, k2, msg, 16u);
        AEAD_CHECK_EQ_MEM(alias_tag, got, 16u);
    }
}

/* ------------------------------------------------------------------ */
/* aead_cmac_fill_key must dispatch on the cipher in the key header    */
/* ------------------------------------------------------------------ */

AEAD_TEST(cmac_soft_fill_key_dispatches_on_cipher)
{
    static const uint8_t aes_key[16] = {
        0x2bu, 0x7eu, 0x15u, 0x16u, 0x28u, 0xaeu, 0xd2u, 0xa6u,
        0xabu, 0xf7u, 0x15u, 0x88u, 0x09u, 0xcfu, 0x4fu, 0x3cu
    };
    static const uint8_t sm4_key[16] = {
        0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xabu, 0xcdu, 0xefu,
        0xfeu, 0xdcu, 0xbau, 0x98u, 0x76u, 0x54u, 0x32u, 0x10u
    };
    static const char *sm4_k1_hex = "4cefe8d6138245992eaa6620b7a94454";
    static const char *sm4_k2_hex = "99dfd1ac27048b325d54cc416f5288a8";
    static const char *aes_k1_hex = "fbeed618357133667c85e08f7236a8de";
    static const char *aes_k2_hex = "f7ddac306ae266ccf90bc11ee46d513b";
    aead_key key_ctx;
    uint8_t want_k1[16];
    uint8_t want_k2[16];
    uint8_t rk[AEAD_AES_RK_BYTES];
    unsigned rounds = 0u;

    /* SM4 context: 32 rounds, 16-byte key. */
    memset(&key_ctx, 0, sizeof(key_ctx));
    aead_sm4_expand_key(AEAD_KEY_RK(&key_ctx), sm4_key);
    aead_hdr_init(&key_ctx, AEAD_CTX_KIND_KEY, AEAD_CIPHER_SM4,
                  AEAD_BACKEND_SOFT, (uint8_t)AEAD_SM4_ROUNDS, 16u, 0u);

    AEAD_CHECK(decode(sm4_k1_hex, want_k1, sizeof(want_k1)) == 16u);
    AEAD_CHECK(decode(sm4_k2_hex, want_k2, sizeof(want_k2)) == 16u);
    aead_cmac_fill_key(&key_ctx);
    AEAD_CHECK_EQ_MEM(key_ctx.opaque + AEAD_KEY_OFF_CMAC_K1, want_k1, 16u);
    AEAD_CHECK_EQ_MEM(key_ctx.opaque + AEAD_KEY_OFF_CMAC_K2, want_k2, 16u);

    /* The SM4 values must differ from the AES ones derived from the same
     * 16-byte key: if the dispatch silently fell through to AES, this fails. */
    aead_aes_expand_key(rk, sm4_key, sizeof(sm4_key), &rounds);
    {
        uint8_t aes_k1[16];
        uint8_t aes_k2[16];

        aead_cmac_subkeys_aes(aes_k1, aes_k2, rk, rounds);
        AEAD_CHECK(memcmp(key_ctx.opaque + AEAD_KEY_OFF_CMAC_K1, aes_k1,
                          16u) != 0);
        AEAD_CHECK(memcmp(key_ctx.opaque + AEAD_KEY_OFF_CMAC_K2, aes_k2,
                          16u) != 0);
    }

    /* AES context: 10 rounds. */
    memset(&key_ctx, 0, sizeof(key_ctx));
    aead_aes_expand_key(AEAD_KEY_RK(&key_ctx), aes_key, sizeof(aes_key),
                        &rounds);
    aead_hdr_init(&key_ctx, AEAD_CTX_KIND_KEY, AEAD_CIPHER_AES_128,
                  AEAD_BACKEND_SOFT, (uint8_t)rounds, 16u, 0u);

    AEAD_CHECK(decode(aes_k1_hex, want_k1, sizeof(want_k1)) == 16u);
    AEAD_CHECK(decode(aes_k2_hex, want_k2, sizeof(want_k2)) == 16u);
    aead_cmac_fill_key(&key_ctx);
    AEAD_CHECK_EQ_MEM(key_ctx.opaque + AEAD_KEY_OFF_CMAC_K1, want_k1, 16u);
    AEAD_CHECK_EQ_MEM(key_ctx.opaque + AEAD_KEY_OFF_CMAC_K2, want_k2, 16u);

    /* NULL must be a no-op, not a crash. */
    aead_cmac_fill_key(NULL);
    AEAD_CHECK(1);
}
