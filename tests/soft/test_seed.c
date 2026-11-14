/*
 * test_seed.c -- SEED (RFC 4269) known-answer and contract tests.
 *
 * Sources:
 *   - RFC 4269 Appendix B.1 - B.4: four key/plaintext/ciphertext triples.
 *     B.1 and B.2 are the zero-key and zero-plaintext halves of the classic
 *     pair, B.3/B.4 are the "real-looking" vectors.  All four are used.
 *   - RFC 4269 Appendix B.1 "Intermediate Value" table: all 16 round keys
 *     (Ki0, Ki1) for the all-zero key.  Checking them pins the key schedule
 *     independently of the ciphertext, which is the only way to tell a
 *     schedule bug from a round-function bug when a vector fails.
 *   - RFC 4269 Appendix A.1/A.2: G must be identical whether it is computed
 *     from the two 8x8 S-boxes and the byte masks (section 2.2) or from the
 *     four extended SS-boxes (Appendix A.2).  Exhaustive over 2^16 inputs
 *     plus a spread of 32-bit values.
 *
 * Everything else here is contract behaviour from aead_seed.h: in-place,
 * out-of-place, overlap rejection, NULL rejection, nblocks == 0, ECB
 * validation, and 100 random encrypt/decrypt round trips.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include <aead/aead_seed.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* RFC 4269 Appendix A.1 S-boxes                                       */
/* ------------------------------------------------------------------ */

/*
 * These two tables are the RFC's own Appendix A.1 tables, extracted from the
 * published text (https://www.rfc-editor.org/rfc/rfc4269.txt) by
 * .opencode/tmp/seed_emit_rfc_sbox.py, NOT copied from the implementation.
 * Each is asserted to be a bijection over 0..255 by that extractor, so a
 * mis-parse fails there rather than silently weakening this test.
 *
 * Why this test exists: the RFC's four test vectors only ever index 467 of the
 * 512 entries (S0 235/256, S1 232/256), so 45 entries are invisible to the KAT,
 * to the B.1 intermediate table, and to every round-trip/consistency check
 * (those share one table and are therefore self-consistent even when it is
 * wrong).  Comparing all 512 entries directly is the only way to pin them.
 */
static const uint8_t rfc_s0[256] = {
    0xa9, 0x85, 0xd6, 0xd3, 0x54, 0x1d, 0xac, 0x25,
    0x5d, 0x43, 0x18, 0x1e, 0x51, 0xfc, 0xca, 0x63,
    0x28, 0x44, 0x20, 0x9d, 0xe0, 0xe2, 0xc8, 0x17,
    0xa5, 0x8f, 0x03, 0x7b, 0xbb, 0x13, 0xd2, 0xee,
    0x70, 0x8c, 0x3f, 0xa8, 0x32, 0xdd, 0xf6, 0x74,
    0xec, 0x95, 0x0b, 0x57, 0x5c, 0x5b, 0xbd, 0x01,
    0x24, 0x1c, 0x73, 0x98, 0x10, 0xcc, 0xf2, 0xd9,
    0x2c, 0xe7, 0x72, 0x83, 0x9b, 0xd1, 0x86, 0xc9,
    0x60, 0x50, 0xa3, 0xeb, 0x0d, 0xb6, 0x9e, 0x4f,
    0xb7, 0x5a, 0xc6, 0x78, 0xa6, 0x12, 0xaf, 0xd5,
    0x61, 0xc3, 0xb4, 0x41, 0x52, 0x7d, 0x8d, 0x08,
    0x1f, 0x99, 0x00, 0x19, 0x04, 0x53, 0xf7, 0xe1,
    0xfd, 0x76, 0x2f, 0x27, 0xb0, 0x8b, 0x0e, 0xab,
    0xa2, 0x6e, 0x93, 0x4d, 0x69, 0x7c, 0x09, 0x0a,
    0xbf, 0xef, 0xf3, 0xc5, 0x87, 0x14, 0xfe, 0x64,
    0xde, 0x2e, 0x4b, 0x1a, 0x06, 0x21, 0x6b, 0x66,
    0x02, 0xf5, 0x92, 0x8a, 0x0c, 0xb3, 0x7e, 0xd0,
    0x7a, 0x47, 0x96, 0xe5, 0x26, 0x80, 0xad, 0xdf,
    0xa1, 0x30, 0x37, 0xae, 0x36, 0x15, 0x22, 0x38,
    0xf4, 0xa7, 0x45, 0x4c, 0x81, 0xe9, 0x84, 0x97,
    0x35, 0xcb, 0xce, 0x3c, 0x71, 0x11, 0xc7, 0x89,
    0x75, 0xfb, 0xda, 0xf8, 0x94, 0x59, 0x82, 0xc4,
    0xff, 0x49, 0x39, 0x67, 0xc0, 0xcf, 0xd7, 0xb8,
    0x0f, 0x8e, 0x42, 0x23, 0x91, 0x6c, 0xdb, 0xa4,
    0x34, 0xf1, 0x48, 0xc2, 0x6f, 0x3d, 0x2d, 0x40,
    0xbe, 0x3e, 0xbc, 0xc1, 0xaa, 0xba, 0x4e, 0x55,
    0x3b, 0xdc, 0x68, 0x7f, 0x9c, 0xd8, 0x4a, 0x56,
    0x77, 0xa0, 0xed, 0x46, 0xb5, 0x2b, 0x65, 0xfa,
    0xe3, 0xb9, 0xb1, 0x9f, 0x5e, 0xf9, 0xe6, 0xb2,
    0x31, 0xea, 0x6d, 0x5f, 0xe4, 0xf0, 0xcd, 0x88,
    0x16, 0x3a, 0x58, 0xd4, 0x62, 0x29, 0x07, 0x33,
    0xe8, 0x1b, 0x05, 0x79, 0x90, 0x6a, 0x2a, 0x9a,
};
static const uint8_t rfc_s1[256] = {
    0x38, 0xe8, 0x2d, 0xa6, 0xcf, 0xde, 0xb3, 0xb8,
    0xaf, 0x60, 0x55, 0xc7, 0x44, 0x6f, 0x6b, 0x5b,
    0xc3, 0x62, 0x33, 0xb5, 0x29, 0xa0, 0xe2, 0xa7,
    0xd3, 0x91, 0x11, 0x06, 0x1c, 0xbc, 0x36, 0x4b,
    0xef, 0x88, 0x6c, 0xa8, 0x17, 0xc4, 0x16, 0xf4,
    0xc2, 0x45, 0xe1, 0xd6, 0x3f, 0x3d, 0x8e, 0x98,
    0x28, 0x4e, 0xf6, 0x3e, 0xa5, 0xf9, 0x0d, 0xdf,
    0xd8, 0x2b, 0x66, 0x7a, 0x27, 0x2f, 0xf1, 0x72,
    0x42, 0xd4, 0x41, 0xc0, 0x73, 0x67, 0xac, 0x8b,
    0xf7, 0xad, 0x80, 0x1f, 0xca, 0x2c, 0xaa, 0x34,
    0xd2, 0x0b, 0xee, 0xe9, 0x5d, 0x94, 0x18, 0xf8,
    0x57, 0xae, 0x08, 0xc5, 0x13, 0xcd, 0x86, 0xb9,
    0xff, 0x7d, 0xc1, 0x31, 0xf5, 0x8a, 0x6a, 0xb1,
    0xd1, 0x20, 0xd7, 0x02, 0x22, 0x04, 0x68, 0x71,
    0x07, 0xdb, 0x9d, 0x99, 0x61, 0xbe, 0xe6, 0x59,
    0xdd, 0x51, 0x90, 0xdc, 0x9a, 0xa3, 0xab, 0xd0,
    0x81, 0x0f, 0x47, 0x1a, 0xe3, 0xec, 0x8d, 0xbf,
    0x96, 0x7b, 0x5c, 0xa2, 0xa1, 0x63, 0x23, 0x4d,
    0xc8, 0x9e, 0x9c, 0x3a, 0x0c, 0x2e, 0xba, 0x6e,
    0x9f, 0x5a, 0xf2, 0x92, 0xf3, 0x49, 0x78, 0xcc,
    0x15, 0xfb, 0x70, 0x75, 0x7f, 0x35, 0x10, 0x03,
    0x64, 0x6d, 0xc6, 0x74, 0xd5, 0xb4, 0xea, 0x09,
    0x76, 0x19, 0xfe, 0x40, 0x12, 0xe0, 0xbd, 0x05,
    0xfa, 0x01, 0xf0, 0x2a, 0x5e, 0xa9, 0x56, 0x43,
    0x85, 0x14, 0x89, 0x9b, 0xb0, 0xe5, 0x48, 0x79,
    0x97, 0xfc, 0x1e, 0x82, 0x21, 0x8c, 0x1b, 0x5f,
    0x77, 0x54, 0xb2, 0x1d, 0x25, 0x4f, 0x00, 0x46,
    0xed, 0x58, 0x52, 0xeb, 0x7e, 0xda, 0xc9, 0xfd,
    0x30, 0x95, 0x65, 0x3c, 0xb6, 0xe4, 0xbb, 0x7c,
    0x0e, 0x50, 0x39, 0x26, 0x32, 0x84, 0x69, 0x93,
    0x37, 0xe7, 0x24, 0xa4, 0xcb, 0x53, 0x0a, 0x87,
    0xd9, 0x4c, 0x83, 0x8f, 0xce, 0x3b, 0x4a, 0xb7,
};

/* ------------------------------------------------------------------ */
/* S-boxes vs RFC 4269 Appendix A.1                                    */
/* ------------------------------------------------------------------ */

AEAD_TEST(seed_sbox_matches_rfc)
{
    unsigned i;

    for (i = 0u; i < 256u; i++) {
        AEAD_CHECK_EQ_U64(aead_seed_sbox_soft(0u, i), rfc_s0[i]);
        AEAD_CHECK_EQ_U64(aead_seed_sbox_soft(1u, i), rfc_s1[i]);
    }
    /* Both tables must be permutations: a duplicated entry would still pass a
     * spot check but destroys the diffusion SEED relies on. */
    {
        uint8_t seen0[256];
        uint8_t seen1[256];

        memset(seen0, 0, sizeof(seen0));
        memset(seen1, 0, sizeof(seen1));
        for (i = 0u; i < 256u; i++) {
            seen0[rfc_s0[i]] = 1u;
            seen1[rfc_s1[i]] = 1u;
        }
        for (i = 0u; i < 256u; i++) {
            AEAD_CHECK_EQ_U64(seen0[i], 1u);
            AEAD_CHECK_EQ_U64(seen1[i], 1u);
        }
    }
    /* Out-of-range arguments are defined to return 0, not to read past the
     * table. */
    AEAD_CHECK_EQ_U64(aead_seed_sbox_soft(0u, 256u), 0u);
    AEAD_CHECK_EQ_U64(aead_seed_sbox_soft(1u, 4096u), 0u);
    AEAD_CHECK_EQ_U64(aead_seed_sbox_soft(2u, 0u), 0u);
    printf("  512 S-box entries compared with RFC 4269 Appendix A.1\n");
}

/* ------------------------------------------------------------------ */
/* RFC 4269 Appendix B                                                 */
/* ------------------------------------------------------------------ */

typedef struct seed_kat {
    const char *id;
    const char *key;
    const char *pt;
    const char *ct;
} seed_kat;

static const seed_kat seed_kats[] = {
    { "RFC4269 B.1", "00000000000000000000000000000000",
      "000102030405060708090a0b0c0d0e0f", "5ebac6e0054e166819aff1cc6d346cdb" },
    { "RFC4269 B.2", "000102030405060708090a0b0c0d0e0f",
      "00000000000000000000000000000000", "c11f22f20140505084483597e4370f43" },
    { "RFC4269 B.3", "4706480851e61be85d74bfb3fd956185",
      "83a2f8a288641fb9a4e9a5cc2f131c7d", "ee54d13ebcae706d226bc3142cd40d4a" },
    { "RFC4269 B.4", "28dbc3bc49ffd87dcfa509b11d422be7",
      "b41e6be2eba84a148e2eed84593c5ec7", "9b9b7bfcd1813cb95d0b3618f40f5122" }
};

#define SEED_KAT_COUNT (sizeof(seed_kats) / sizeof(seed_kats[0]))

static size_t decode16(const char *hex, uint8_t *buf, size_t cap)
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
/* KAT: single block, both directions, plus ECB and bulk forms          */
/* ------------------------------------------------------------------ */

AEAD_TEST(seed_rfc4269_vectors)
{
    size_t i;

    for (i = 0u; i < SEED_KAT_COUNT; i++) {
        const seed_kat *v = &seed_kats[i];
        uint8_t key[AEAD_SEED_KEY_SIZE];
        uint8_t pt[AEAD_SEED_BLOCK_SIZE];
        uint8_t want[AEAD_SEED_BLOCK_SIZE];
        uint8_t got[AEAD_SEED_BLOCK_SIZE];
        uint8_t back[AEAD_SEED_BLOCK_SIZE];
        aead_seed_key ctx;

        AEAD_CHECK_MSG(decode16(v->key, key, sizeof(key)) == AEAD_SEED_KEY_SIZE,
                       v->id);
        AEAD_CHECK_MSG(decode16(v->pt, pt, sizeof(pt)) == AEAD_SEED_BLOCK_SIZE,
                       v->id);
        AEAD_CHECK_MSG(decode16(v->ct, want, sizeof(want)) ==
                           AEAD_SEED_BLOCK_SIZE, v->id);

        AEAD_CHECK_MSG(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK,
                       v->id);
        AEAD_CHECK_MSG(aead_seed_encrypt_block(&ctx, pt, got) == AEAD_OK,
                       v->id);
        AEAD_CHECK_EQ_MEM(got, want, AEAD_SEED_BLOCK_SIZE);
        AEAD_CHECK_MSG(aead_seed_decrypt_block(&ctx, got, back) == AEAD_OK,
                       v->id);
        AEAD_CHECK_EQ_MEM(back, pt, AEAD_SEED_BLOCK_SIZE);

        /* ECB over exactly one block must agree with the block call. */
        memset(got, 0, sizeof(got));
        AEAD_CHECK_MSG(aead_seed_ecb_encrypt(&ctx, pt, sizeof(pt), got,
                                             sizeof(got)) == AEAD_OK, v->id);
        AEAD_CHECK_EQ_MEM(got, want, AEAD_SEED_BLOCK_SIZE);

        aead_seed_clear(&ctx);
    }
    printf("  %u RFC 4269 Appendix B vectors checked\n",
           (unsigned)SEED_KAT_COUNT);
}

/* RFC 4269 Appendix B.1 intermediate table: round keys for the zero key. */
AEAD_TEST(seed_rfc4269_round_keys)
{
    /*
     * All 16 rounds x 2 subkeys for each of the four Appendix B keys, taken
     * from the "Intermediate Value" tables in the RFC text.
     *
     * B.1 alone is NOT enough: it uses the all-zero key, so Key0..Key3 stay
     * zero forever and every rotate step is a no-op.  A rotation that shifts by
     * the wrong amount, or a flipped odd/even branch, leaves B.1's round keys
     * completely unchanged.  B.2/B.3/B.4 have non-zero keys and do exercise the
     * rotations, so checking all four tables is what actually separates a
     * schedule bug from a round-function bug.
     */
    static const struct {
        const char *id;
        uint32_t rk[AEAD_SEED_ROUND_KEYS];
    } cases[] = {
        { "B.1", {
            0x7c8f8c7eu, 0xc737a22cu, 0xff276cdbu, 0xa7ca684au,
            0x2f9d01a1u, 0x70049e41u, 0xae59b3c4u, 0x4245e90cu,
            0xa1d6400fu, 0xdbc1394eu, 0x85963508u, 0x0c5f1fcbu,
            0xb684bda7u, 0x61a4aeaeu, 0xd17e0741u, 0xfee90aa1u,
            0x76cc05d5u, 0xe97a7394u, 0x50ac6f92u, 0x1b2666e5u,
            0x65b7904au, 0x8ec3a7b3u, 0x2f7e2e22u, 0xa2b121b9u,
            0x4d0bfde4u, 0x4e888d9bu, 0x631c8ddcu, 0x4378a6c4u,
            0x216af65fu, 0x7878c031u, 0x71891150u, 0x98b255b0u } },
        { "B.2", {
            0xc119f584u, 0x5ae033a0u, 0x62947390u, 0xa600ad14u,
            0xf6f6544eu, 0x596c4b49u, 0xc1a3de02u, 0xce483c49u,
            0x5e742e6du, 0x7e25163du, 0x8299d2b4u, 0x790a46ceu,
            0xea67d836u, 0x55f354f2u, 0xc47329fbu, 0xf50db634u,
            0x2bd30235u, 0x51679ce6u, 0xfa8d6b76u, 0xa9f37e02u,
            0x8b99cc60u, 0x0f6092d4u, 0xbdaefcfau, 0x489c2242u,
            0xf6357c14u, 0xcfccb126u, 0xa0aa6d85u, 0xf8c10774u,
            0x47f4fec5u, 0x353ae1bau, 0xfeccea48u, 0xa4ef9f9bu } },
        { "B.3", {
            0x56be4a0fu, 0xe9f62877u, 0x68bcb66cu, 0x078911ddu,
            0x5b82740bu, 0xfd24d09bu, 0x8d608015u, 0xa120e0beu,
            0x810a75aeu, 0x1bf223e5u, 0xf9c0d2d0u, 0x0f676c02u,
            0x8f9b5c84u, 0x8a7c8dddu, 0xd4ab4896u, 0x18e93447u,
            0xcf090f51u, 0x5a4c8202u, 0x4ec3196fu, 0x61b1a0dcu,
            0x244e07c1u, 0xd0d10b12u, 0x69917c6cu, 0x7ff94fb3u,
            0x9a7eb482u, 0x723b5738u, 0xb97522c5u, 0x39cc6349u,
            0xffc2afd5u, 0x1412e731u, 0xa9af7241u, 0xa3e67359u } },
        { "B.4", {
            0xb2b11b63u, 0x2ee9e2d1u, 0x11967260u, 0x71a62f24u,
            0x2e017a5au, 0x35dad7a7u, 0x1b2ab5ffu, 0xa3ada69fu,
            0x519c9903u, 0xda90aaeeu, 0x29fd95adu, 0xb94c3f13u,
            0x6f629d19u, 0x8ace692fu, 0x30a26e73u, 0x2f22338eu,
            0x9721073au, 0x98ee8daeu, 0xc597a8a9u, 0x27dcdc97u,
            0xf5163a00u, 0x5ffd0003u, 0x5cbe65dau, 0xa73403e4u,
            0x7d5cf070u, 0x1d3b8092u, 0x388c702bu, 0x1baa4945u,
            0x87d1ab5au, 0xfa13fb5cu, 0xc97d7eedu, 0x90724a6eu } }
    };
    static const char *keys[] = {
        "00000000000000000000000000000000",
        "000102030405060708090a0b0c0d0e0f",
        "4706480851e61be85d74bfb3fd956185",
        "28dbc3bc49ffd87dcfa509b11d422be7"
    };
    size_t c;

    for (c = 0u; c < sizeof(cases) / sizeof(cases[0]); c++) {
        uint8_t key[AEAD_SEED_KEY_SIZE];
        uint32_t rk[AEAD_SEED_ROUND_KEYS];
        unsigned i;

        AEAD_CHECK_MSG(decode16(keys[c], key, sizeof(key)) ==
                           AEAD_SEED_KEY_SIZE, cases[c].id);
        aead_seed_expand_key_soft(rk, key);
        for (i = 0u; i < AEAD_SEED_ROUND_KEYS; i++) {
            AEAD_CHECK_MSG(rk[i] == cases[c].rk[i], cases[c].id);
        }
    }
    printf("  4 x 32 round keys compared with RFC 4269 Appendix B\n");
}

/* G: the two RFC definitions must be the same function.
 *
 * Coverage, stated honestly:
 *   - Two exhaustive 2^16 sweeps, one per half of the 32-bit input with the
 *     other half zero.  These cover both halves of every input completely.
 *   - 1,000,000 pseudo-random full 32-bit inputs.  This is the part that
 *     covers CROSS terms between the halves.
 *
 * The sweeps alone are NOT a proof over 2^32: if the two forms differed by a
 * term coupling a low-half byte with a high-half byte (e.g. X0 & X2), both
 * sweeps would still pass, because one half is held at zero in each.  The
 * random block is therefore load-bearing, not decorative -- an injected
 * cross-term mutation is caught by it and missed by the sweeps.
 *
 * Also note the limit of this test: both forms read the same M0..M3 macros, so
 * a wrong mask constant leaves this test green.  The KAT and the round-key
 * tables are what pin the masks; this test pins the two G formulations against
 * each other. */
AEAD_TEST(seed_g_forms_agree)
{
    static const uint32_t probes[] = {
        0x00000000u, 0xffffffffu, 0x000000ffu, 0xff000000u,
        0x12345678u, 0xa5a5a5a5u, 0xdeadbeefu, 0x80000001u,
        0x00ff00ffu, 0x0f1e2d3cu
    };
    aead_prng prng;
    uint32_t x;
    unsigned i;

    /* (X0,X1) exhaustive with the high half zero. */
    for (x = 0u; x < 0x10000u; x++) {
        AEAD_CHECK_EQ_U64(aead_seed_g_ssbox_soft(x), aead_seed_g_soft(x));
    }
    /* (X2,X3) exhaustive with the low half zero. */
    for (x = 0u; x < 0x10000u; x++) {
        uint32_t v = x << 16;

        AEAD_CHECK_EQ_U64(aead_seed_g_ssbox_soft(v), aead_seed_g_soft(v));
    }
    for (x = 0u; x < (uint32_t)(sizeof(probes) / sizeof(probes[0])); x++) {
        AEAD_CHECK_EQ_U64(aead_seed_g_ssbox_soft(probes[x]),
                          aead_seed_g_soft(probes[x]));
    }
    /* 1,000,000 random 32-bit inputs. */
    aead_prng_seed(&prng, 0x9e3779b9u);
    for (i = 0u; i < 1000000u; i++) {
        uint32_t v = (uint32_t)aead_prng_next(&prng);

        AEAD_CHECK_EQ_U64(aead_seed_g_ssbox_soft(v), aead_seed_g_soft(v));
    }
    printf("  G: 2 x 65536 exhaustive sweeps + 1000000 random inputs\n");
}

/* ------------------------------------------------------------------ */
/* Random round trips                                                  */
/* ------------------------------------------------------------------ */

AEAD_TEST(seed_random_roundtrip)
{
    aead_prng prng;
    unsigned i;

    aead_prng_seed(&prng, 0x5eed5eedu);
    for (i = 0u; i < 100u; i++) {
        uint8_t key[AEAD_SEED_KEY_SIZE];
        uint8_t pt[AEAD_SEED_BLOCK_SIZE];
        uint8_t ct[AEAD_SEED_BLOCK_SIZE];
        uint8_t back[AEAD_SEED_BLOCK_SIZE];
        uint8_t ct2[AEAD_SEED_BLOCK_SIZE];
        aead_seed_key ctx;

        aead_prng_bytes(&prng, key, sizeof(key));
        aead_prng_bytes(&prng, pt, sizeof(pt));
        AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);
        AEAD_CHECK(aead_seed_encrypt_block(&ctx, pt, ct) == AEAD_OK);
        AEAD_CHECK(aead_seed_decrypt_block(&ctx, ct, back) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, AEAD_SEED_BLOCK_SIZE);

        /* The same key must be reproducible from the same bytes. */
        AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);
        AEAD_CHECK(aead_seed_encrypt_block(&ctx, pt, ct2) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(ct2, ct, AEAD_SEED_BLOCK_SIZE);

        /* Ciphertext must differ from plaintext for a random key/input. */
        AEAD_CHECK(memcmp(ct, pt, AEAD_SEED_BLOCK_SIZE) != 0);

        aead_seed_clear(&ctx);
    }
    printf("  100 random key/plaintext round trips\n");
}

/* Bulk and ECB round trips over many blocks. */
AEAD_TEST(seed_bulk_and_ecb)
{
    enum { NB = 37, LEN = NB * AEAD_SEED_BLOCK_SIZE };
    aead_prng prng;
    uint8_t key[AEAD_SEED_KEY_SIZE];
    uint8_t pt[LEN];
    uint8_t ct[LEN];
    uint8_t back[LEN];
    aead_seed_key ctx;
    size_t i;

    aead_prng_seed(&prng, 0x1234abcdu);
    aead_prng_bytes(&prng, key, sizeof(key));
    aead_prng_bytes(&prng, pt, sizeof(pt));
    AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);

    AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, pt, ct, NB) == AEAD_OK);
    AEAD_CHECK(aead_seed_decrypt_blocks(&ctx, ct, back, NB) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, LEN);

    /* Block-at-a-time must produce the same bytes as the bulk call. */
    for (i = 0u; i < NB; i++) {
        uint8_t one[AEAD_SEED_BLOCK_SIZE];

        AEAD_CHECK(aead_seed_encrypt_block(&ctx, pt + i * AEAD_SEED_BLOCK_SIZE,
                                           one) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(one, ct + i * AEAD_SEED_BLOCK_SIZE,
                          AEAD_SEED_BLOCK_SIZE);
    }

    /* ECB must agree with the bulk path too. */
    memset(back, 0, sizeof(back));
    AEAD_CHECK(aead_seed_ecb_encrypt(&ctx, pt, LEN, back, LEN) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, ct, LEN);
    memset(back, 0, sizeof(back));
    AEAD_CHECK(aead_seed_ecb_decrypt(&ctx, ct, LEN, back, LEN) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, LEN);

    /* out_cap larger than len is fine. */
    memset(back, 0, sizeof(back));
    AEAD_CHECK(aead_seed_ecb_encrypt(&ctx, pt, LEN, back, sizeof(back)) ==
               AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, ct, LEN);
}

/* ------------------------------------------------------------------ */
/* in-place vs out-of-place                                            */
/* ------------------------------------------------------------------ */

AEAD_TEST(seed_inplace_matches_outofplace)
{
    aead_prng prng;
    unsigned i;

    aead_prng_seed(&prng, 0xc0ffee11u);
    for (i = 0u; i < 20u; i++) {
        uint8_t key[AEAD_SEED_KEY_SIZE];
        uint8_t pt[AEAD_SEED_BLOCK_SIZE];
        uint8_t out[AEAD_SEED_BLOCK_SIZE];
        uint8_t inplace[AEAD_SEED_BLOCK_SIZE];
        aead_seed_key ctx;

        aead_prng_bytes(&prng, key, sizeof(key));
        aead_prng_bytes(&prng, pt, sizeof(pt));
        AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);

        AEAD_CHECK(aead_seed_encrypt_block(&ctx, pt, out) == AEAD_OK);
        memcpy(inplace, pt, sizeof(pt));
        AEAD_CHECK(aead_seed_encrypt_block(&ctx, inplace, inplace) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(inplace, out, AEAD_SEED_BLOCK_SIZE);

        /* Decrypt in place must come back to the plaintext. */
        AEAD_CHECK(aead_seed_decrypt_block(&ctx, inplace, inplace) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(inplace, pt, AEAD_SEED_BLOCK_SIZE);
    }

    /* Same for the bulk form: one buffer, in == out, over many blocks. */
    {
        enum { NB = 8 };
        uint8_t key[AEAD_SEED_KEY_SIZE];
        uint8_t buf[NB * AEAD_SEED_BLOCK_SIZE];
        uint8_t want[NB * AEAD_SEED_BLOCK_SIZE];
        aead_seed_key ctx;

        aead_prng_bytes(&prng, key, sizeof(key));
        aead_prng_bytes(&prng, buf, sizeof(buf));
        memcpy(want, buf, sizeof(buf));
        AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);
        AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, want, want, NB) == AEAD_OK);
        AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, buf, buf, NB) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(buf, want, sizeof(buf));
        AEAD_CHECK(aead_seed_decrypt_blocks(&ctx, buf, buf, NB) == AEAD_OK);
        AEAD_CHECK(memcmp(buf, want, sizeof(buf)) != 0);
    }
}

/* ------------------------------------------------------------------ */
/* Rejection paths                                                     */
/* ------------------------------------------------------------------ */

AEAD_TEST(seed_rejects_bad_args)
{
    uint8_t key[AEAD_SEED_KEY_SIZE];
    uint8_t pt[AEAD_SEED_BLOCK_SIZE];
    uint8_t out[AEAD_SEED_BLOCK_SIZE];
    uint8_t buf[3 * AEAD_SEED_BLOCK_SIZE];
    uint8_t before[sizeof(buf)];
    aead_seed_key ctx;
    aead_seed_key zero_ctx;

    memset(key, 0x11, sizeof(key));
    memset(pt, 0x22, sizeof(pt));
    memset(&zero_ctx, 0, sizeof(zero_ctx));
    AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);

    /* NULL rejection on every pointer position.  A NULL context is NULL_PTR,
     * the same code AES and SM4 return, not CTX_CORRUPT. */
    AEAD_CHECK(aead_seed_init(NULL, key, sizeof(key)) == AEAD_ERR_NULL_PTR);
    /* aead_seed.h promises a fully zeroised context on every failure, so this
     * call destroys ctx by design.  Re-initialise before continuing: otherwise
     * every later check would see CTX_CORRUPT and the test would be asserting
     * the wrong thing. */
    AEAD_CHECK(aead_seed_init(&ctx, NULL, sizeof(key)) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK(aead_seed_encrypt_block(NULL, pt, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_encrypt_block(&ctx, NULL, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_encrypt_block(&ctx, pt, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_decrypt_block(NULL, pt, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_decrypt_block(&ctx, NULL, out) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_decrypt_block(&ctx, pt, NULL) == AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_encrypt_blocks(NULL, pt, out, 1u) ==
               AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, NULL, out, 1u) ==
               AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, pt, NULL, 1u) ==
               AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_ecb_encrypt(NULL, pt, 16u, out, 16u) ==
               AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_ecb_encrypt(&ctx, NULL, 16u, out, 16u) ==
               AEAD_ERR_NULL_PTR);
    AEAD_CHECK(aead_seed_ecb_encrypt(&ctx, pt, 16u, NULL, 16u) ==
               AEAD_ERR_NULL_PTR);

    /* Key length: only 16 is legal. */
    AEAD_CHECK(aead_seed_init(&ctx, key, 0u) == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_seed_init(&ctx, key, 15u) == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_seed_init(&ctx, key, 24u) == AEAD_ERR_KEY_LEN);
    AEAD_CHECK(aead_seed_init(&ctx, key, 32u) == AEAD_ERR_KEY_LEN);
    /* A failed init zeroises the context, so the next call must reject it. */
    AEAD_CHECK(aead_seed_encrypt_block(&ctx, pt, out) == AEAD_ERR_CTX_CORRUPT);

    /* Uninitialised / cleared context. */
    AEAD_CHECK(aead_seed_encrypt_block(&zero_ctx, pt, out) ==
               AEAD_ERR_CTX_CORRUPT);
    AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);
    aead_seed_clear(&ctx);
    AEAD_CHECK(aead_seed_encrypt_block(&ctx, pt, out) == AEAD_ERR_CTX_CORRUPT);
    aead_seed_clear(NULL); /* must not crash */
    aead_seed_clear(&ctx); /* safe twice */

    AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);

    /* Partial overlap must be refused and must leave `out` untouched. */
    memset(buf, 0x5a, sizeof(buf));
    memcpy(before, buf, sizeof(buf));
    AEAD_CHECK(aead_seed_encrypt_block(&ctx, buf, buf + 1) == AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, before, sizeof(buf));
    AEAD_CHECK(aead_seed_encrypt_block(&ctx, buf + 1, buf) == AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, before, sizeof(buf));
    AEAD_CHECK(aead_seed_decrypt_block(&ctx, buf, buf + 8) == AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, before, sizeof(buf));

    /* The bulk and ECB forms reject partial overlap before writing anything. */
    AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, buf, buf + 1, 2u) ==
               AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, before, sizeof(buf));
    AEAD_CHECK(aead_seed_ecb_encrypt(&ctx, buf, 32u, buf + 16, 32u) ==
               AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, before, sizeof(buf));
    AEAD_CHECK(aead_seed_decrypt_blocks(&ctx, buf, buf + 16, 2u) ==
               AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, before, sizeof(buf));

    /* ECB validation order and codes. */
    AEAD_CHECK(aead_seed_ecb_encrypt(&ctx, pt, 0u, out, sizeof(out)) ==
               AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_seed_ecb_decrypt(&ctx, pt, 0u, out, sizeof(out)) ==
               AEAD_ERR_INVALID_ARG);
    AEAD_CHECK(aead_seed_ecb_encrypt(&ctx, pt, 15u, out, sizeof(out)) ==
               AEAD_ERR_INCOMPLETE_BLOCK);
    AEAD_CHECK(aead_seed_ecb_encrypt(&ctx, pt, 17u, out, sizeof(out)) ==
               AEAD_ERR_INCOMPLETE_BLOCK);
    AEAD_CHECK(aead_seed_ecb_encrypt(&ctx, pt, 16u, out, 15u) ==
               AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK(aead_seed_ecb_decrypt(&ctx, pt, 16u, out, 0u) ==
               AEAD_ERR_BUFFER_TOO_SMALL);
    /* out_cap == len is accepted. */
    AEAD_CHECK(aead_seed_ecb_encrypt(&ctx, pt, 16u, out, 16u) == AEAD_OK);
}

AEAD_TEST(seed_zero_blocks_is_noop)
{
    uint8_t key[AEAD_SEED_KEY_SIZE];
    uint8_t pt[AEAD_SEED_BLOCK_SIZE];
    uint8_t out[AEAD_SEED_BLOCK_SIZE];
    aead_seed_key ctx;
    aead_seed_key zero_ctx;

    memset(key, 0x33, sizeof(key));
    memset(pt, 0x44, sizeof(pt));
    memset(out, 0x77, sizeof(out));
    memset(&zero_ctx, 0, sizeof(zero_ctx));
    AEAD_CHECK(aead_seed_init(&ctx, key, sizeof(key)) == AEAD_OK);

    /* nblocks == 0 succeeds and touches nothing, even with NULL buffers. */
    AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, NULL, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_seed_decrypt_blocks(&ctx, NULL, NULL, 0u) == AEAD_OK);
    AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, pt, out, 0u) == AEAD_OK);
    AEAD_CHECK_EQ_U64(out[0], 0x77u);
    AEAD_CHECK_EQ_U64(out[15], 0x77u);

    /* But the context is still validated: an uninitialised one is an error. */
    AEAD_CHECK(aead_seed_encrypt_blocks(&zero_ctx, NULL, NULL, 0u) ==
               AEAD_ERR_CTX_CORRUPT);
    /* A NULL context is NULL_PTR, matching AES/SM4. */
    AEAD_CHECK(aead_seed_decrypt_blocks(NULL, NULL, NULL, 0u) ==
               AEAD_ERR_NULL_PTR);

    /* nblocks * 16 must not wrap size_t (aead_seed.h). */
    AEAD_CHECK(aead_seed_encrypt_blocks(&ctx, pt, out, ((size_t)-1) / 8u) ==
               AEAD_ERR_LENGTH_LIMIT);
    AEAD_CHECK(aead_seed_decrypt_blocks(&ctx, pt, out, (size_t)-1) ==
               AEAD_ERR_LENGTH_LIMIT);
}
