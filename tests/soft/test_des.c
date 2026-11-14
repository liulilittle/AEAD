/*
 * test_des.c -- DES and Triple-DES known-answer and contract tests.
 *
 * Sources of the vectors:
 *   - NIST CAVP "KAT_TDES" archive (TECBsubtab.rsp, TECBpermop.rsp,
 *     TECBvarkey.rsp, TECBvartext.rsp, TECBinvperm.rsp): single DES ECB.
 *   - NIST CAVP "tdesmmt" archive (TECBMMT3.rsp, TECBMMT2.rsp): 3DES EDE3 and
 *     EDE2 ECB multi-block messages, with KEY1/KEY2/KEY3 given separately.
 *   - FIPS 81 / FIPS 46-3 Appendix B-style vector 0123456789abcdef with
 *     plaintext 4e6f772069732074 (the classic "Now is t" vector).
 *
 * KEY ORDER: the CAVP EDE3 vectors fix the convention this implementation
 * uses, C = E_{K3}(D_{K2}(E_{K1}(P))), i.e. K1 innermost.  That is also the
 * order OpenSSL's EVP_des_ede3_ecb() consumes a 24-byte key in, which the
 * differential test in .opencode/tmp/des_diff.c exercises independently.
 *
 * WEAK KEYS: DES has four weak keys and twelve semi-weak pairs, and 3DES
 * degenerates to single DES when K1 == K2 == K3.  FIPS 46-3 does not forbid
 * them and OpenSSL does not reject them by default, so this implementation
 * does not either (aead_common.h invariant I10).  The tests below RECORD that
 * behaviour rather than assert a rejection that would not happen.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include <aead/aead_des.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Local helpers                                                       */
/* ------------------------------------------------------------------ */

/* Decode a hex string of exactly `bytes` bytes.  Returns 0 on success. */
static int dec(const char *hex, uint8_t *out, size_t bytes)
{
    size_t n = 0u;

    if (hex == NULL || out == NULL) {
        return -1;
    }
    if (aead_hex_decode(hex, out, bytes, &n) != 0) {
        return -1;
    }
    return n == bytes ? 0 : -1;
}

static int dec_any(const char *hex, uint8_t *out, size_t cap, size_t *len)
{
    size_t n = 0u;

    if (hex == NULL || out == NULL || len == NULL) {
        return -1;
    }
    if (aead_hex_decode(hex, out, cap, &n) != 0) {
        return -1;
    }
    *len = n;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Single DES known answers (NIST CAVP TECB*)                          */
/* ------------------------------------------------------------------ */

typedef struct des_kat {
    const char *key;
    const char *pt;
    const char *ct;
} des_kat;

/* TECBsubtab.rsp and TECBpermop.rsp, plus the FIPS 81 vector. */
static const des_kat des_kats[] = {
    { "7ca110454a1a6e57", "01a1d6d039776742", "690f5b0d9a26939b" },
    { "0131d9619dc1376e", "5cd54ca83def57da", "7a389d10354bd271" },
    { "07a1133e4a0b2686", "0248d43806f67172", "868ebb51cab4599a" },
    { "3849674c2602319e", "51454b582ddf440a", "7178876e01f19b2a" },
    { "04b915ba43feb5b6", "42fd443059577fa2", "af37fb421f8c4095" },
    { "0113b970fd34f2ce", "059b5e0851cf143a", "86a560f10ec6d85b" },
    { "1046913489980131", "0000000000000000", "88d55e54f54c97b4" },
    { "1007103489988020", "0000000000000000", "0c0cc00c83ea48fd" },
    { "10071034c8980120", "0000000000000000", "83bc8ef3a6570183" },
    { "1046103489988020", "0000000000000000", "df725dcad94ea2e9" },
    { "8001010101010101", "0000000000000000", "95a8d72813daa94d" },
    { "4001010101010101", "0000000000000000", "0eec1487dd8c26d5" },
    { "0101010101010101", "8000000000000000", "95f8a5e5dd31d900" },
    { "0123456789abcdef", "4e6f772069732074", "3fa40e8a984d4815" }
};

AEAD_TEST(des_single_kat)
{
    size_t i;

    for (i = 0u; i < sizeof(des_kats) / sizeof(des_kats[0]); i++) {
        const des_kat *v = &des_kats[i];
        aead_des_key key;
        uint8_t kb[AEAD_DES_KEY_SIZE];
        uint8_t pt[AEAD_DES_BLOCK_SIZE];
        uint8_t want[AEAD_DES_BLOCK_SIZE];
        uint8_t got[AEAD_DES_BLOCK_SIZE];
        uint8_t back[AEAD_DES_BLOCK_SIZE];

        AEAD_CHECK_MSG(dec(v->key, kb, sizeof(kb)) == 0, v->key);
        AEAD_CHECK_MSG(dec(v->pt, pt, sizeof(pt)) == 0, v->key);
        AEAD_CHECK_MSG(dec(v->ct, want, sizeof(want)) == 0, v->key);

        AEAD_CHECK_EQ_U64(aead_des_init(&key, kb, sizeof(kb)), AEAD_OK);

        AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&key, pt, got), AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, AEAD_DES_BLOCK_SIZE);

        AEAD_CHECK_EQ_U64(aead_des_decrypt_block(&key, want, back), AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, AEAD_DES_BLOCK_SIZE);

        aead_des_clear(&key);
    }
}

/* The key schedule, pinned without relying on a ciphertext.
 *
 * PC-1 discards the eight parity bits (the low bit of each key byte), so
 * flipping any subset of them must leave all 16 subkeys unchanged.  Flipping
 * a data bit must change them.  This is the property that catches a PC-1
 * transcription error, and it is checked in both directions so a schedule
 * that ignored the whole key would fail too.
 */
AEAD_TEST(des_key_schedule)
{
    uint8_t kb[AEAD_DES_KEY_SIZE];
    uint8_t flipped[AEAD_DES_KEY_SIZE];
    aead_des_key a;
    aead_des_key b;
    unsigned i;

    for (i = 0u; i < AEAD_DES_KEY_SIZE; i++) {
        kb[i] = (uint8_t)(0x11u * i + 0x5au);
    }
    /* Clear every parity bit first so the baseline has defined parity. */
    for (i = 0u; i < AEAD_DES_KEY_SIZE; i++) {
        kb[i] = (uint8_t)(kb[i] & 0xfeu);
    }

    /* All parity bits set: same schedule. */
    memcpy(flipped, kb, sizeof(kb));
    for (i = 0u; i < AEAD_DES_KEY_SIZE; i++) {
        flipped[i] = (uint8_t)(flipped[i] | 0x01u);
    }
    AEAD_CHECK_EQ_U64(aead_des_init(&a, kb, sizeof(kb)), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_init(&b, flipped, sizeof(flipped)), AEAD_OK);
    AEAD_CHECK_EQ_MEM(a.rk, b.rk, sizeof(a.rk));

    /* Every subkey fits in 48 bits. */
    for (i = 0u; i < AEAD_DES_RK_WORDS; i++) {
        AEAD_CHECK_EQ_U64((a.rk[i] >> 48) & 0xffffu, 0u);
    }

    /* Flipping one data bit changes the schedule. */
    memcpy(flipped, kb, sizeof(kb));
    flipped[3] = (uint8_t)(flipped[3] ^ 0x40u);
    AEAD_CHECK_EQ_U64(aead_des_init(&b, flipped, sizeof(flipped)), AEAD_OK);
    AEAD_CHECK(aead_ct_memcmp(a.rk, b.rk, sizeof(a.rk)) != 0);

    /* The all-zero key yields all-zero subkeys (PC-2 of zero is zero). */
    memset(kb, 0, sizeof(kb));
    AEAD_CHECK_EQ_U64(aead_des_init(&a, kb, sizeof(kb)), AEAD_OK);
    for (i = 0u; i < AEAD_DES_RK_WORDS; i++) {
        AEAD_CHECK_EQ_U64(a.rk[i], 0u);
    }

    aead_des_clear(&a);
    aead_des_clear(&b);
}

/* IP and FP are exact inverses, and match their FIPS 46-3 definitions on a
 * value whose bit numbering is easy to reason about by hand. */
AEAD_TEST(des_ip_fp)
{
    uint64_t x = 0x0123456789abcdefull;
    uint64_t p = aead_des_ip_soft(x);

    AEAD_CHECK_EQ_U64(aead_des_fp_soft(p), x);

    /* FIPS 46-3 IP: output bit 1 is input bit 58, output bit 2 is input bit 50,
     * ...  For x = 0x0123456789abcdef the first output byte is 0xcc and the
     * first output byte of FP(x) is 0xff (computed from the published tables
     * independently of this implementation). */
    AEAD_CHECK_EQ_U64(p >> 56, 0xccu);
    AEAD_CHECK_EQ_U64(aead_des_fp_soft(x) >> 56, 0xffu);
}

/* ------------------------------------------------------------------ */
/* EDE3 known answers (NIST CAVP tdesmmt TECBMMT3)                     */
/* ------------------------------------------------------------------ */

typedef struct des3_kat {
    const char *k1;
    const char *k2;
    const char *k3;
    const char *pt;
    const char *ct;
} des3_kat;

static const des3_kat ede3_kats[] = {
    { "e97c8313ba265d43", "254cbf9e8f7c2aa8", "a754d65e8ae997e3",
      "4656ed81a8bc58a9", "426a0ac26586bf6c" },
    { "866d3894b3670efe", "3754a2e50e767fcd", "3451fb6889dafeb5",
      "50eaab2a141407c47d716b703650f3a8",
      "b784aff11d715d60185d111a2910ebca" },
    { "02200483ba6df767", "5dea4073b02a1c5b", "85025423e5c4a4b5",
      "300ce0178d4d545640243b9db818904ae917195de7bb9ada",
      "8f834b37f7404e5edb32d10b175c28ac6d943b19c2598349" },
    { "2c29202c10797985", "efc252b3da378a89", "e9a7f88c98c73b1c",
      "4058771b9c808e6935650f97db27e9e69641fcc5e7bc7fa551a29f0918b669dc",
      "9438d7b8b2057a624a4071de46c986a3393da868a29647041418cb946a51d368" }
};

AEAD_TEST(des_ede3_kat)
{
    size_t i;

    for (i = 0u; i < sizeof(ede3_kats) / sizeof(ede3_kats[0]); i++) {
        const des3_kat *v = &ede3_kats[i];
        aead_des_ede3_key key;
        uint8_t kb[AEAD_DES_EDE3_KEY_SIZE];
        uint8_t pt[256];
        uint8_t want[256];
        uint8_t got[256];
        uint8_t back[256];
        size_t pt_len = 0u;
        size_t ct_len = 0u;

        AEAD_CHECK_MSG(dec(v->k1, kb + 0u, 8u) == 0, v->k1);
        AEAD_CHECK_MSG(dec(v->k2, kb + 8u, 8u) == 0, v->k2);
        AEAD_CHECK_MSG(dec(v->k3, kb + 16u, 8u) == 0, v->k3);
        AEAD_CHECK_MSG(dec_any(v->pt, pt, sizeof(pt), &pt_len) == 0, v->k1);
        AEAD_CHECK_MSG(dec_any(v->ct, want, sizeof(want), &ct_len) == 0, v->k1);
        AEAD_CHECK_EQ_U64(pt_len, ct_len);
        AEAD_CHECK_EQ_U64(pt_len % AEAD_DES_BLOCK_SIZE, 0u);

        AEAD_CHECK_EQ_U64(aead_des_ede3_init(&key, kb, sizeof(kb)), AEAD_OK);

        memset(got, 0, sizeof(got));
        AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&key, pt, pt_len, got,
                                                   sizeof(got)), AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, pt_len);

        memset(back, 0, sizeof(back));
        AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_decrypt(&key, want, ct_len, back,
                                                   sizeof(back)), AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, pt_len);

        aead_des_ede3_clear(&key);
    }
}

/* ------------------------------------------------------------------ */
/* EDE2 known answers (NIST CAVP tdesmmt TECBMMT2, KEY1 == KEY3)       */
/* ------------------------------------------------------------------ */

typedef struct des2_kat {
    const char *k1;
    const char *k2;
    const char *pt;
    const char *ct;
} des2_kat;

static const des2_kat ede2_kats[] = {
    { "151f10383d6d199b", "4a763bd54a46a445",
      "d8da89298878ed7d", "89321ba75ba545db" },
    { "e3e93bd05b0b7967", "79491ff8bf1fd65e",
      "d3fa3571b85c4781e7c1a7e61c6ff997",
      "a89a367d0158dc22899cc2a3b5542515" },
    { "cd3d9bf72f8c8ab5", "fee67334311ca462",
      "2f2a361c8e145dc0a74a1bdb7ca929c338144d89135b50a7",
      "7f1fd32b3690054bfa1b17351579338099ffa84fea168c6b" },
    { "135e26347f377cc7", "641abc454a8c4068",
      "ad817a4248b4642f57a4473fa2c5fbb3125fedcce5b388983c5eb27842e3777b",
      "c1d09d7c7d52368df140cde3dfe3d72d0b86c32ff72adc14f17b70064f0232fd" }
};

AEAD_TEST(des_ede2_kat)
{
    size_t i;

    for (i = 0u; i < sizeof(ede2_kats) / sizeof(ede2_kats[0]); i++) {
        const des2_kat *v = &ede2_kats[i];
        aead_des_ede2_key key;
        uint8_t kb[AEAD_DES_EDE2_KEY_SIZE];
        uint8_t pt[256];
        uint8_t want[256];
        uint8_t got[256];
        uint8_t back[256];
        size_t pt_len = 0u;
        size_t ct_len = 0u;

        AEAD_CHECK_MSG(dec(v->k1, kb + 0u, 8u) == 0, v->k1);
        AEAD_CHECK_MSG(dec(v->k2, kb + 8u, 8u) == 0, v->k2);
        AEAD_CHECK_MSG(dec_any(v->pt, pt, sizeof(pt), &pt_len) == 0, v->k1);
        AEAD_CHECK_MSG(dec_any(v->ct, want, sizeof(want), &ct_len) == 0, v->k1);
        AEAD_CHECK_EQ_U64(pt_len, ct_len);

        AEAD_CHECK_EQ_U64(aead_des_ede2_init(&key, kb, sizeof(kb)), AEAD_OK);

        memset(got, 0, sizeof(got));
        AEAD_CHECK_EQ_U64(aead_des_ede2_encrypt_block(&key, pt, got), AEAD_OK);
        AEAD_CHECK_EQ_MEM(got, want, AEAD_DES_BLOCK_SIZE);

        memset(back, 0, sizeof(back));
        AEAD_CHECK_EQ_U64(aead_des_ede2_decrypt_block(&key, want, back), AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, AEAD_DES_BLOCK_SIZE);

        /* For multi-block vectors, the bulk entry point must produce the same
         * bytes; this also checks that the CBC-less ECB loop is block-wise. */
        if (pt_len > AEAD_DES_BLOCK_SIZE) {
            aead_des_ede3_key key3;
            uint8_t kb3[AEAD_DES_EDE3_KEY_SIZE];
            uint8_t bulk[256];

            memcpy(kb3 + 0u, kb + 0u, 8u);
            memcpy(kb3 + 8u, kb + 8u, 8u);
            memcpy(kb3 + 16u, kb + 0u, 8u);
            AEAD_CHECK_EQ_U64(aead_des_ede3_init(&key3, kb3, sizeof(kb3)),
                              AEAD_OK);
            memset(bulk, 0, sizeof(bulk));
            AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&key3, pt, pt_len, bulk,
                                                       sizeof(bulk)), AEAD_OK);
            AEAD_CHECK_EQ_MEM(bulk, want, pt_len);
            aead_des_ede3_clear(&key3);
        }

        aead_des_ede2_clear(&key);
    }
}

/* ------------------------------------------------------------------ */
/* EDE3(k1, k2, k1) == EDE2(k1, k2)                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(des_ede2_ede3_equivalence)
{
    aead_prng prng;
    uint8_t kb2[AEAD_DES_EDE2_KEY_SIZE];
    uint8_t kb3[AEAD_DES_EDE3_KEY_SIZE];
    unsigned trial;

    aead_prng_seed(&prng, 0x0de5d352u);

    for (trial = 0u; trial < 32u; trial++) {
        aead_des_ede2_key k2;
        aead_des_ede3_key k3;
        uint8_t pt[8];
        uint8_t a[8];
        uint8_t b[8];
        uint8_t c[8];
        uint8_t d[8];

        aead_prng_bytes(&prng, kb2, sizeof(kb2));
        aead_prng_bytes(&prng, pt, sizeof(pt));
        memcpy(kb3 + 0u, kb2 + 0u, 8u);
        memcpy(kb3 + 8u, kb2 + 8u, 8u);
        memcpy(kb3 + 16u, kb2 + 0u, 8u);

        AEAD_CHECK_EQ_U64(aead_des_ede2_init(&k2, kb2, sizeof(kb2)), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k3, kb3, sizeof(kb3)), AEAD_OK);

        AEAD_CHECK_EQ_U64(aead_des_ede2_encrypt_block(&k2, pt, a), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&k3, pt, b), AEAD_OK);
        AEAD_CHECK_EQ_MEM(a, b, 8u);

        AEAD_CHECK_EQ_U64(aead_des_ede2_decrypt_block(&k2, a, c), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_ede3_decrypt_block(&k3, b, d), AEAD_OK);
        AEAD_CHECK_EQ_MEM(c, d, 8u);
        AEAD_CHECK_EQ_MEM(c, pt, 8u);

        aead_des_ede2_clear(&k2);
        aead_des_ede3_clear(&k3);
    }
}

/* K1 == K2 == K3 must degenerate to single DES, in both directions. */
AEAD_TEST(des_ede3_degenerates_to_des)
{
    aead_prng prng;
    uint8_t kb[8];
    uint8_t kb3[AEAD_DES_EDE3_KEY_SIZE];
    unsigned trial;

    aead_prng_seed(&prng, 0x5eed1234u);

    for (trial = 0u; trial < 16u; trial++) {
        aead_des_key k1;
        aead_des_ede3_key k3;
        uint8_t pt[8];
        uint8_t a[8];
        uint8_t b[8];
        uint8_t c[8];

        aead_prng_bytes(&prng, kb, sizeof(kb));
        aead_prng_bytes(&prng, pt, sizeof(pt));
        memcpy(kb3 + 0u, kb, 8u);
        memcpy(kb3 + 8u, kb, 8u);
        memcpy(kb3 + 16u, kb, 8u);

        AEAD_CHECK_EQ_U64(aead_des_init(&k1, kb, sizeof(kb)), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k3, kb3, sizeof(kb3)), AEAD_OK);

        AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k1, pt, a), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&k3, pt, b), AEAD_OK);
        AEAD_CHECK_EQ_MEM(a, b, 8u);

        AEAD_CHECK_EQ_U64(aead_des_ede3_decrypt_block(&k3, b, c), AEAD_OK);
        AEAD_CHECK_EQ_MEM(c, pt, 8u);

        aead_des_clear(&k1);
        aead_des_ede3_clear(&k3);
    }
}

/* ------------------------------------------------------------------ */
/* Round trips                                                         */
/* ------------------------------------------------------------------ */

AEAD_TEST(des_roundtrip_100)
{
    aead_prng prng;
    unsigned trial;

    aead_prng_seed(&prng, 0xdeadbeefu);

    for (trial = 0u; trial < 100u; trial++) {
        uint8_t kb[24];
        uint8_t pt[8];
        uint8_t ct[8];
        uint8_t back[8];
        aead_des_key k1;
        aead_des_ede2_key k2;
        aead_des_ede3_key k3;

        aead_prng_bytes(&prng, kb, sizeof(kb));
        aead_prng_bytes(&prng, pt, sizeof(pt));

        AEAD_CHECK_EQ_U64(aead_des_init(&k1, kb, AEAD_DES_KEY_SIZE), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k1, pt, ct), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_decrypt_block(&k1, ct, back), AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, 8u);

        AEAD_CHECK_EQ_U64(aead_des_ede2_init(&k2, kb, AEAD_DES_EDE2_KEY_SIZE),
                          AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_ede2_encrypt_block(&k2, pt, ct), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_ede2_decrypt_block(&k2, ct, back), AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, 8u);

        AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k3, kb, AEAD_DES_EDE3_KEY_SIZE),
                          AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&k3, pt, ct), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_ede3_decrypt_block(&k3, ct, back), AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, 8u);

        aead_des_clear(&k1);
        aead_des_ede2_clear(&k2);
        aead_des_ede3_clear(&k3);
    }
}

/* ------------------------------------------------------------------ */
/* In-place, bulk and ECB                                              */
/* ------------------------------------------------------------------ */

AEAD_TEST(des_inplace_and_bulk)
{
    aead_prng prng;
    uint8_t kb[24];
    uint8_t pt[8u * 33u];
    uint8_t out[8u * 33u];
    uint8_t inplace[8u * 33u];
    uint8_t back[8u * 33u];
    aead_des_ede3_key k3;
    unsigned i;

    aead_prng_seed(&prng, 0x1234abcd);
    aead_prng_bytes(&prng, kb, sizeof(kb));
    aead_prng_bytes(&prng, pt, sizeof(pt));

    AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k3, kb, sizeof(kb)), AEAD_OK);

    /* out-of-place */
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k3, pt, sizeof(pt), out,
                                               sizeof(out)), AEAD_OK);

    /* block-by-block in-place must agree */
    memcpy(inplace, pt, sizeof(pt));
    for (i = 0u; i < sizeof(pt) / 8u; i++) {
        AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&k3, inplace + 8u * i,
                                                      inplace + 8u * i),
                          AEAD_OK);
    }
    AEAD_CHECK_EQ_MEM(inplace, out, sizeof(pt));

    /* whole-buffer in-place bulk must agree */
    memcpy(inplace, pt, sizeof(pt));
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_blocks(&k3, inplace, inplace,
                                                   sizeof(pt) / 8u), AEAD_OK);
    AEAD_CHECK_EQ_MEM(inplace, out, sizeof(pt));

    /* bulk out-of-place must agree with ECB */
    memset(back, 0, sizeof(back));
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_blocks(&k3, pt, back,
                                                   sizeof(pt) / 8u), AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, out, sizeof(pt));

    /* and the whole thing decrypts */
    memset(back, 0, sizeof(back));
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_decrypt(&k3, out, sizeof(out), back,
                                               sizeof(back)), AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));

    /* nblocks == 0 is a successful no-op */
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_blocks(&k3, NULL, NULL, 0u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_ede3_decrypt_blocks(&k3, NULL, NULL, 0u), AEAD_OK);

    aead_des_ede3_clear(&k3);
}

AEAD_TEST(des_ecb_validation)
{
    uint8_t kb[24];
    uint8_t buf[32];
    aead_des_ede3_key k3;

    memset(kb, 0x5a, sizeof(kb));
    memset(buf, 0, sizeof(buf));
    AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k3, kb, sizeof(kb)), AEAD_OK);

    /* len == 0 */
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k3, buf, 0u, buf, sizeof(buf)),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_decrypt(&k3, buf, 0u, buf, sizeof(buf)),
                      AEAD_ERR_INVALID_ARG);
    /* not a multiple of 8 */
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k3, buf, 12u, buf, sizeof(buf)),
                      AEAD_ERR_INCOMPLETE_BLOCK);
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k3, buf, 7u, buf, sizeof(buf)),
                      AEAD_ERR_INCOMPLETE_BLOCK);
    /* out_cap too small */
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k3, buf, 16u, buf, 15u),
                      AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k3, buf, 16u, buf, 16u),
                      AEAD_OK);

    /* length overflow in the bulk form */
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_blocks(&k3, buf, buf,
                                                   ((size_t)-1) / 4u),
                      AEAD_ERR_LENGTH_LIMIT);

    aead_des_ede3_clear(&k3);
}

/* ------------------------------------------------------------------ */
/* Overlap and NULL                                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(des_overlap_rejected)
{
    uint8_t kb[24];
    uint8_t buf[32];
    uint8_t want[32];
    aead_des_ede3_key k3;
    aead_des_key k1;
    aead_des_ede2_key k2;
    uint8_t kb1[8];
    uint8_t kb2[16];

    memset(kb, 0x11, sizeof(kb));
    memset(kb1, 0x22, sizeof(kb1));
    memset(kb2, 0x33, sizeof(kb2));
    memset(buf, 0x77, sizeof(buf));
    memcpy(want, buf, sizeof(want));

    AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k3, kb, sizeof(kb)), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_init(&k1, kb1, sizeof(kb1)), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_ede2_init(&k2, kb2, sizeof(kb2)), AEAD_OK);

    /* partial overlap: out starts one byte into in */
    AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k1, buf, buf + 1),
                      AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_U64(aead_des_decrypt_block(&k1, buf, buf + 1),
                      AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_U64(aead_des_ede2_encrypt_block(&k2, buf, buf + 1),
                      AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&k3, buf, buf + 1),
                      AEAD_ERR_OVERLAP);

    /* reverse partial overlap: out ends one byte into in */
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&k3, buf + 1, buf),
                      AEAD_ERR_OVERLAP);

    /* rejected before any write: the buffer is untouched */
    AEAD_CHECK_EQ_MEM(buf, want, sizeof(buf));

    /* bulk and ECB partial overlap */
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_blocks(&k3, buf, buf + 8, 4u),
                      AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k3, buf, 32u, buf + 8,
                                               sizeof(buf)), AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, want, sizeof(buf));

    aead_des_clear(&k1);
    aead_des_ede2_clear(&k2);
    aead_des_ede3_clear(&k3);
}

AEAD_TEST(des_null_and_bad_key)
{
    uint8_t kb[24];
    uint8_t buf[16];
    uint8_t out[16];
    aead_des_key k1;
    aead_des_ede2_key k2;
    aead_des_ede3_key k3;

    memset(kb, 0x5c, sizeof(kb));
    memset(buf, 0, sizeof(buf));
    memset(out, 0, sizeof(out));

    /* NULL context */
    AEAD_CHECK_EQ_U64(aead_des_encrypt_block(NULL, buf, out), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_decrypt_block(NULL, buf, out), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede2_encrypt_block(NULL, buf, out),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(NULL, buf, out),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_blocks(NULL, buf, out, 1u),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(NULL, buf, 8u, out, sizeof(out)),
                      AEAD_ERR_NULL_PTR);

    AEAD_CHECK_EQ_U64(aead_des_init(&k1, kb, 8u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_ede2_init(&k2, kb, 16u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k3, kb, 24u), AEAD_OK);

    /* NULL in / out in every parameter position */
    AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k1, NULL, out), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k1, buf, NULL), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_decrypt_block(&k1, NULL, NULL), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede2_encrypt_block(&k2, NULL, out),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede2_decrypt_block(&k2, buf, NULL),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&k3, NULL, out),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_decrypt_block(&k3, buf, NULL),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_blocks(&k3, NULL, out, 1u),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_decrypt_blocks(&k3, buf, NULL, 1u),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k3, NULL, 8u, out, sizeof(out)),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&k3, buf, 8u, NULL, sizeof(out)),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_decrypt(&k3, NULL, 8u, out, sizeof(out)),
                      AEAD_ERR_NULL_PTR);

    /* NULL key pointer at init */
    AEAD_CHECK_EQ_U64(aead_des_init(&k1, NULL, 8u), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_init(NULL, kb, 8u), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede2_init(&k2, NULL, 16u), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k3, NULL, 24u), AEAD_ERR_NULL_PTR);

    /* wrong key length zeroises the context: block calls then report corrupt */
    AEAD_CHECK_EQ_U64(aead_des_init(&k1, kb, 16u), AEAD_ERR_KEY_LEN);
    AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k1, buf, out),
                      AEAD_ERR_CTX_CORRUPT);
    AEAD_CHECK_EQ_U64(aead_des_ede2_init(&k2, kb, 8u), AEAD_ERR_KEY_LEN);
    AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k3, kb, 16u), AEAD_ERR_KEY_LEN);
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&k3, buf, out),
                      AEAD_ERR_CTX_CORRUPT);

    /* cleared context is corrupt, and clear() is safe on NULL / twice */
    AEAD_CHECK_EQ_U64(aead_des_init(&k1, kb, 8u), AEAD_OK);
    aead_des_clear(&k1);
    aead_des_clear(&k1);
    aead_des_clear(NULL);
    AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k1, buf, out),
                      AEAD_ERR_CTX_CORRUPT);

    /* zeroed context (never initialised) is corrupt, not a crash */
    {
        aead_des_ede3_key zero;

        memset(&zero, 0, sizeof(zero));
        AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&zero, buf, out),
                          AEAD_ERR_CTX_CORRUPT);
        AEAD_CHECK_EQ_U64(aead_des_ede3_ecb_encrypt(&zero, buf, 8u, out,
                                                   sizeof(out)),
                          AEAD_ERR_CTX_CORRUPT);
    }
}

/* ------------------------------------------------------------------ */
/* Weak and semi-weak keys: accepted, and the degeneracy is observable  */
/* ------------------------------------------------------------------ */

/*
 * These are the four DES weak keys (E_K == D_K, so the cipher is an
 * involution) and the six semi-weak key pairs (E_K1 == D_K2).  The point of
 * the test is that init() and the block calls ACCEPT them; a library that
 * started rejecting them would break every legacy peer that negotiated one.
 */
AEAD_TEST(des_weak_keys_accepted)
{
    static const char *weak[] = {
        "0101010101010101", "fefefefefefefefe",
        "e0e0e0e0f1f1f1f1", "1f1f1f1f0e0e0e0e"
    };
    static const char *semi[][2] = {
        { "01fe01fe01fe01fe", "fe01fe01fe01fe01" },
        { "1fe01fe00ef10ef1", "e01fe01ff10ef10e" },
        { "01e001e001f101f1", "e001e001f101f101" },
        { "1ffe1ffe0efe0efe", "fe1ffe1ffe0efe0e" },
        { "011f011f010e010e", "1f011f010e010e01" },
        { "e0fee0fef1fef1fe", "fee0fee0fef1fef1" }
    };
    uint8_t pt[8];
    size_t i;

    AEAD_CHECK_EQ_U64(dec("0123456789abcdef", pt, sizeof(pt)), 0u);

    for (i = 0u; i < sizeof(weak) / sizeof(weak[0]); i++) {
        aead_des_key k;
        uint8_t kb[8];
        uint8_t e[8];
        uint8_t d[8];

        AEAD_CHECK_EQ_U64(dec(weak[i], kb, sizeof(kb)), 0u);
        AEAD_CHECK_EQ_U64(aead_des_init(&k, kb, sizeof(kb)), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k, pt, e), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_decrypt_block(&k, pt, d), AEAD_OK);
        /* weak key: E == D, recorded rather than rejected */
        AEAD_CHECK_EQ_MEM(e, d, 8u);
        aead_des_clear(&k);
    }

    for (i = 0u; i < sizeof(semi) / sizeof(semi[0]); i++) {
        aead_des_key ka;
        aead_des_key kb_ctx;
        uint8_t ka_b[8];
        uint8_t kb_b[8];
        uint8_t e[8];
        uint8_t d[8];

        AEAD_CHECK_EQ_U64(dec(semi[i][0], ka_b, sizeof(ka_b)), 0u);
        AEAD_CHECK_EQ_U64(dec(semi[i][1], kb_b, sizeof(kb_b)), 0u);
        AEAD_CHECK_EQ_U64(aead_des_init(&ka, ka_b, sizeof(ka_b)), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_init(&kb_ctx, kb_b, sizeof(kb_b)), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&ka, pt, e), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_decrypt_block(&kb_ctx, pt, d), AEAD_OK);
        /* semi-weak pair: E_K1 == D_K2 */
        AEAD_CHECK_EQ_MEM(e, d, 8u);
        aead_des_clear(&ka);
        aead_des_clear(&kb_ctx);
    }

    /* 3DES with K1 == K2 == K3 is single DES, not an error. */
    {
        aead_des_ede3_key k;
        uint8_t kb3[24];
        uint8_t out[8];

        AEAD_CHECK_EQ_U64(dec("0101010101010101", kb3 + 0u, 8u), 0u);
        memcpy(kb3 + 8u, kb3, 8u);
        memcpy(kb3 + 16u, kb3, 8u);
        AEAD_CHECK_EQ_U64(aead_des_ede3_init(&k, kb3, sizeof(kb3)), AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&k, pt, out), AEAD_OK);
        aead_des_ede3_clear(&k);
    }
}

/* ------------------------------------------------------------------ */
/* Key material order: K1 innermost, as CAVP and OpenSSL use it        */
/* ------------------------------------------------------------------ */

AEAD_TEST(des_key_order_documented)
{
    /*
     * An explicit transcription of C = E_K3(D_K2(E_K1(P))) built from three
     * independent single-DES contexts.  If the EDE3 entry point ever switched
     * to the other key order, this test fails even though a round trip would
     * still succeed.
     */
    uint8_t k1b[8], k2b[8], k3b[8], pt[8];
    uint8_t k24[24];
    uint8_t a[8], b[8], c[8], want[8];
    aead_des_key k1, k2, k3;
    aead_des_ede3_key ede3;

    AEAD_CHECK_EQ_U64(dec("e97c8313ba265d43", k1b, 8u), 0u);
    AEAD_CHECK_EQ_U64(dec("254cbf9e8f7c2aa8", k2b, 8u), 0u);
    AEAD_CHECK_EQ_U64(dec("a754d65e8ae997e3", k3b, 8u), 0u);
    AEAD_CHECK_EQ_U64(dec("4656ed81a8bc58a9", pt, 8u), 0u);
    AEAD_CHECK_EQ_U64(dec("426a0ac26586bf6c", want, 8u), 0u);

    memcpy(k24 + 0u, k1b, 8u);
    memcpy(k24 + 8u, k2b, 8u);
    memcpy(k24 + 16u, k3b, 8u);

    AEAD_CHECK_EQ_U64(aead_des_init(&k1, k1b, 8u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_init(&k2, k2b, 8u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_init(&k3, k3b, 8u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_ede3_init(&ede3, k24, sizeof(k24)), AEAD_OK);

    AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k1, pt, a), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_decrypt_block(&k2, a, b), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k3, b, c), AEAD_OK);
    AEAD_CHECK_EQ_MEM(c, want, 8u);

    memset(a, 0, sizeof(a));
    AEAD_CHECK_EQ_U64(aead_des_ede3_encrypt_block(&ede3, pt, a), AEAD_OK);
    AEAD_CHECK_EQ_MEM(a, c, 8u);

    /* And the other order must NOT match, which proves the test can fail. */
    AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k3, pt, a), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_decrypt_block(&k2, a, b), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_des_encrypt_block(&k1, b, c), AEAD_OK);
    AEAD_CHECK(c[0] != want[0] || memcmp(c, want, 8u) != 0);

    aead_des_clear(&k1);
    aead_des_clear(&k2);
    aead_des_clear(&k3);
    aead_des_ede3_clear(&ede3);
}
