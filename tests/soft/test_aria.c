/*
 * test_aria.c -- ARIA (RFC 5794) known-answer and property tests.
 *
 * Vector provenance:
 *   - RFC 5794 Appendix A.1/A.2/A.3: one vector per key size, including the
 *     W0..W3 round-key generators and e1..e13 for the 128-bit key.  The
 *     generators and the 128-bit round keys are checked directly, because a
 *     single-block KAT can be passed by a schedule that is wrong in a way the
 *     round function hides.
 *   - The ARIA test-vector document distributed with OpenSSL 3.0.13
 *     (test/recipes/30-test_evp_data/evpciph_aria.txt, titled "ARIA test
 *     vectors from RFC5794 (and others)" and attributed there to
 *     http://210.104.33.10/ARIA/doc/ARIA-testvector-e.pdf): 160-byte ECB
 *     vectors for each key size, so each key size has two independent vectors
 *     rather than one.
 *
 * Everything expected is a hex string decoded at run time; nothing is
 * hard-coded as bytes.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include <aead/aead_aria.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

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

typedef struct aria_vec {
    const char *id;
    const char *key;
    const char *pt;
    const char *ct;
} aria_vec;

/* RFC 5794 Appendix A: one vector per key size. */
static const aria_vec kat_rfc5794[] = {
    { "RFC 5794 A.1 (128-bit key)",
      "000102030405060708090a0b0c0d0e0f",
      "00112233445566778899aabbccddeeff",
      "d718fbd6ab644c739da95f3be6451778" },
    { "RFC 5794 A.2 (192-bit key)",
      "000102030405060708090a0b0c0d0e0f1011121314151617",
      "00112233445566778899aabbccddeeff",
      "26449c1805dbe7aa25a468ce263a9e79" },
    { "RFC 5794 A.3 (256-bit key)",
      "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",
      "00112233445566778899aabbccddeeff",
      "f92bd7c79fb72e2f2b8f80c1972d24fc" }
};

/*
 * The 160-byte ECB vectors from the ARIA test-vector document (as shipped in
 * OpenSSL's evpciph_aria.txt).  Ten blocks each, so these also exercise the
 * bulk path and the ECB entry point over more than one block.
 */
static const aria_vec kat_ecb_multi[] = {
    { "ARIA-testvector-e.pdf ARIA-128-ECB (10 blocks)",
      "00112233445566778899aabbccddeeff",
      "11111111aaaaaaaa11111111bbbbbbbb11111111cccccccc11111111dddddddd"
      "22222222aaaaaaaa22222222bbbbbbbb22222222cccccccc22222222dddddddd"
      "33333333aaaaaaaa33333333bbbbbbbb33333333cccccccc33333333dddddddd"
      "44444444aaaaaaaa44444444bbbbbbbb44444444cccccccc44444444dddddddd"
      "55555555aaaaaaaa55555555bbbbbbbb55555555cccccccc55555555dddddddd",
      "c6ecd08e22c30abdb215cf74e2075e6e29ccaac63448708d331b2f816c51b17d"
      "9e133d1528dbf0af5787c7f3a3f5c2bf6b6f345907a3055612ce072ff54de7d7"
      "88424da6e8ccfe8172b391be499354165665ba7864917000a6eeb2ecb4a698ed"
      "fc7887e7f556377614ab0a282293e6d884dbb84206cdb16ed1754e77a1f243fd"
      "086953f752cc1e46c7c794ae85537dcaec8dd721f55c93b6edfe2adea43873e8" },
    { "ARIA-testvector-e.pdf ARIA-192-ECB (10 blocks)",
      "00112233445566778899aabbccddeeff0011223344556677",
      "11111111aaaaaaaa11111111bbbbbbbb11111111cccccccc11111111dddddddd"
      "22222222aaaaaaaa22222222bbbbbbbb22222222cccccccc22222222dddddddd"
      "33333333aaaaaaaa33333333bbbbbbbb33333333cccccccc33333333dddddddd"
      "44444444aaaaaaaa44444444bbbbbbbb44444444cccccccc44444444dddddddd"
      "55555555aaaaaaaa55555555bbbbbbbb55555555cccccccc55555555dddddddd",
      "8d1470625f59ebacb0e55b534b3e462b5f23d33bff78f46c3c15911f4a21809a"
      "accad80b4bda915aa9dae6bcebe06a6c83f77fd5391acfe61de2f646b5d447ed"
      "bfd5bb49b12fbb9145b227895a757b2af1f7188734863d7b8b6ede5a5b2f06a0"
      "a233c8523d2db778fb31b0e311f32700152f33861e9d040c83b5eb40cd88ea49"
      "975709dc629365a189f78a3ec40345fc6a5a307a8f9a4413091e007eca5645a0" },
    { "ARIA-testvector-e.pdf ARIA-256-ECB (10 blocks)",
      "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff",
      "11111111aaaaaaaa11111111bbbbbbbb11111111cccccccc11111111dddddddd"
      "22222222aaaaaaaa22222222bbbbbbbb22222222cccccccc22222222dddddddd"
      "33333333aaaaaaaa33333333bbbbbbbb33333333cccccccc33333333dddddddd"
      "44444444aaaaaaaa44444444bbbbbbbb44444444cccccccc44444444dddddddd"
      "55555555aaaaaaaa55555555bbbbbbbb55555555cccccccc55555555dddddddd",
      "58a875e6044ad7fffa4f58420f7f442d8e191016f28e79aefc01e204773280d7"
      "018e5f7a938ec30711719953bae86542cd7ebc752474c1a5f6eaaace2a7e2946"
      "2ee7dfa5afdb84177ead95ccd4b4bb6e1ed17b9534cff0a5fc2941429cfee2ee"
      "49c7adbeb7e9d1b0d2a8531d942079596a27ed79f5b1dd13ecd604b07a48885a"
      "3afa0627a0e4e60a3c703af292f1baa77b702f16c54aa74bc727ea95c7468b00" }
};

/* ------------------------------------------------------------------ */
/* Key schedule: W0..W3 and e1..e13 from RFC 5794 Appendix A.1         */
/* ------------------------------------------------------------------ */

/*
 * RFC 5794 Appendix A.1 publishes the encryption round keys e1..e13 for the
 * 128-bit key.  Comparing them byte for byte is the only check that catches a
 * schedule which is wrong in a way a single-block KAT hides (a wrong rotation
 * in ek4..ek12 can still cancel out in the final round for one plaintext).
 */
static const char *const rfc5794_a1_ek[13] = {
    "d415a75c794b85c5e0d2a0b3cb793bf6",
    "369c65e4b11777ab713a3e1e6601b8f4",
    "0368d4f13d14497b6529ad7ac809e7d0",
    "c644552b549a263fb8d0b50906229eec",
    "5f9c434951f2d2ef342787b1a781794c",
    "afea2c0ce71db6de42a47461f4323c54",
    "324286db44ba4db6c44ac306f2a84b2c",
    "7f9fa93574d842b9101a58063771eb7b",
    "aab9c57731fcd213ad5677458fcfe6d4",
    "2f4423bb06465abada5694a19eb88459",
    "9f8772808f5d580d810ef8ddac13abeb",
    "8684946a155be77ef810744847e35fad",
    "0f0aa16daee61bd7dfee5a599970fb35"
};

/* RFC 5794 Appendix A.1's W0..W3, the output of the 3-round Feistel. */
static const char *const rfc5794_a1_w[4] = {
    "000102030405060708090a0b0c0d0e0f",
    "2afbea741e1746dd55c63ba1afcea0a5",
    "7c8578018bb127e02dfe4e78c288e33c",
    "6785b52b74da46bf181054082763ff6d"
};

/* Right-rotate a 16-byte big-endian value by `n` bits, one bit at a time.
 * Deliberately written differently from the library's word-based helper so the
 * two cannot share a bug.  With bit 0 being the most significant bit, a right
 * rotation by n sends input bit j to output bit j+n, so output bit i comes
 * from input bit (i - n) mod 128. */
static void test_ror128(uint8_t out[16], const uint8_t in[16], unsigned n)
{
    unsigned i;

    for (i = 0u; i < 128u; i++) {
        unsigned src = (i + 128u - (n % 128u)) % 128u;
        unsigned sb = 7u - (src % 8u);
        unsigned db = 7u - (i % 8u);

        if ((((unsigned)in[src / 8u] >> sb) & 1u) != 0u) {
            out[i / 8u] = (uint8_t)((unsigned)out[i / 8u] |
                                    (unsigned)(1u << db));
        }
    }
}

AEAD_TEST(aria_rfc5794_round_keys)
{
    uint8_t key[16];
    uint8_t want[16];
    unsigned i;
    aead_aria_key k;

    AEAD_CHECK(decode("000102030405060708090a0b0c0d0e0f", key, sizeof(key)) == 16u);
    AEAD_CHECK(aead_aria_init(&k, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK_EQ_U64(k.rounds, 12u);
    AEAD_CHECK_EQ_U64(k.key_len, 16u);
    AEAD_CHECK_EQ_U64(k.magic, AEAD_ARIA_KEY_MAGIC);

    for (i = 0u; i < 13u; i++) {
        AEAD_CHECK_MSG(decode(rfc5794_a1_ek[i], want, sizeof(want)) == 16u,
                       rfc5794_a1_ek[i]);
        AEAD_CHECK_MSG(memcmp(k.ek + 16u * i, want, 16u) == 0,
                       rfc5794_a1_ek[i]);
    }

    aead_aria_clear(&k);
    AEAD_CHECK_EQ_U64(k.rounds, 0u);
    AEAD_CHECK_EQ_U64(k.key_len, 0u);
    AEAD_CHECK_EQ_U64(k.magic, 0u);
}

/*
 * Independent re-derivation of ek1..ek17 from the RFC's W0..W3 using the
 * literal RFC formulas, compared with what the library produced.  This pins the
 * rotation directions (>>>19, >>>31, <<<61, <<<31, <<<19) rather than trusting
 * that the library's own helper agrees with itself.
 */
/* A, the diffusion layer, transcribed independently from RFC 5794 2.4.3. */
static void test_a(uint8_t x[16])
{
    static const uint8_t idx[16][7] = {
        { 3, 4, 6, 8, 9, 13, 14 },
        { 2, 5, 7, 8, 9, 12, 15 },
        { 1, 4, 6, 10, 11, 12, 15 },
        { 0, 5, 7, 10, 11, 13, 14 },
        { 0, 2, 5, 8, 11, 14, 15 },
        { 1, 3, 4, 9, 10, 14, 15 },
        { 0, 2, 7, 9, 10, 12, 13 },
        { 1, 3, 6, 8, 11, 12, 13 },
        { 0, 1, 4, 7, 10, 13, 15 },
        { 0, 1, 5, 6, 11, 12, 14 },
        { 2, 3, 5, 6, 8, 13, 15 },
        { 2, 3, 4, 7, 9, 12, 14 },
        { 1, 2, 6, 7, 9, 11, 12 },
        { 0, 3, 6, 7, 8, 10, 13 },
        { 0, 3, 4, 5, 9, 11, 14 },
        { 1, 2, 4, 5, 8, 10, 15 }
    };
    uint8_t t[16];
    unsigned i;
    unsigned j;

    for (i = 0u; i < 16u; i++) {
        t[i] = 0u;
        for (j = 0u; j < 7u; j++) {
            t[i] = (uint8_t)(t[i] ^ x[idx[i][j]]);
        }
    }
    memcpy(x, t, sizeof(t));
}

/*
 * Independent re-derivation of ek1..ek(rounds+1) from the RFC's W0..W3 using
 * the literal RFC formulas, compared with what the library produced.  This pins
 * the rotation directions (>>>19, >>>31, <<<61, <<<31, <<<19) rather than
 * trusting that the library's own helper agrees with itself.
 *
 * Only rounds+1 keys exist for a given key size (13/15/17).  The library zeroes
 * the unused tail of the 17-key array, and this test asserts that too: a
 * leftover key from a longer schedule would be a context-hygiene bug.
 */
static void schedule_check(const char *const *whex, const uint8_t *key,
                           size_t klen, unsigned rounds)
{
    uint8_t w[4][16];
    uint8_t ek[16];
    uint8_t r[16];
    aead_aria_key k;
    unsigned g;
    unsigned j;
    unsigned idx = 0u;
    /* The RFC's rotation schedule per group, as bit counts to rotate RIGHT:
     * >>>19, >>>31, <<<61 (= >>>67), <<<31 (= >>>97), <<<19 (= >>>109). */
    static const unsigned ror[5] = { 19u, 31u, 67u, 97u, 109u };

    for (g = 0u; g < 4u; g++) {
        AEAD_CHECK(decode(whex[g], w[g], 16u) == 16u);
    }
    AEAD_CHECK(aead_aria_init(&k, key, klen) == AEAD_OK);
    AEAD_CHECK_EQ_U64(k.rounds, rounds);

    for (g = 0u; g < 5u; g++) {
        /* Four keys per rotation for the first four rotations, then the single
         * ek(4g+1) = W0 ^ (W1 <<< 19).  A 12-round schedule stops at ek13, so
         * groups beyond that are not present. */
        unsigned count = (g < 4u) ? 4u : 1u;

        for (j = 0u; j < count && idx <= rounds; j++) {
            unsigned i;

            memset(r, 0, sizeof(r));
            if (j < 3u) {
                test_ror128(r, w[j + 1u], ror[g]);
                for (i = 0u; i < 16u; i++) {
                    ek[i] = (uint8_t)(r[i] ^ w[j][i]);
                }
            } else {
                test_ror128(r, w[0], ror[g]);
                for (i = 0u; i < 16u; i++) {
                    ek[i] = (uint8_t)(r[i] ^ w[3][i]);
                }
            }
            AEAD_CHECK_EQ_MEM(k.ek + 16u * idx, ek, 16u);
            idx++;
        }
    }
    AEAD_CHECK_EQ_U64(idx, rounds + 1u);

    /* The tail beyond rounds+1 must be zero. */
    for (g = rounds + 1u; g < 17u; g++) {
        uint8_t zero[16];

        memset(zero, 0, sizeof(zero));
        AEAD_CHECK_EQ_MEM(k.ek + 16u * g, zero, 16u);
        AEAD_CHECK_EQ_MEM(k.dk + 16u * g, zero, 16u);
    }

    /* dk1 = ek(n+1), dk(n+1) = ek1 (RFC 5794 2.2). */
    AEAD_CHECK_EQ_MEM(k.dk, k.ek + 16u * rounds, 16u);
    AEAD_CHECK_EQ_MEM(k.dk + 16u * rounds, k.ek, 16u);

    /*
     * dk2 = A(ek(n)): apply the independently transcribed A layer to dk2 and
     * require ek(n) back (A is an involution, so A(dk2) = A(A(ek(n))) = ek(n)).
     * This checks that the A layer really is in the decryption schedule, which
     * a plain "reverse the keys" implementation would get wrong while still
     * passing a naive single-block round trip.
     */
    {
        uint8_t back[16];

        memcpy(back, k.dk + 16u, 16u);
        test_a(back);
        AEAD_CHECK_EQ_MEM(back, k.ek + 16u * (rounds - 1u), 16u);
    }

    aead_aria_clear(&k);
}

AEAD_TEST(aria_w_schedule_identity)
{
    uint8_t key[32];

    /* W0..W3 for the 128-bit key are published (RFC 5794 A.1). */
    AEAD_CHECK(decode("000102030405060708090a0b0c0d0e0f", key, 16u) == 16u);
    schedule_check(rfc5794_a1_w, key, 16u, 12u);

    /*
     * The 192- and 256-bit W values are not published in the RFC, so the
     * schedule for those sizes is pinned by the byte-exact KATs and by the
     * OpenSSL differential instead.  Their round counts are still checked here
     * because that is cheap and catches a key-size/rounds mix-up.
     */
    AEAD_CHECK(decode("000102030405060708090a0b0c0d0e0f"
                      "1011121314151617", key, sizeof(key)) == 24u);
    {
        aead_aria_key k;

        AEAD_CHECK(aead_aria_init(&k, key, 24u) == AEAD_OK);
        AEAD_CHECK_EQ_U64(k.rounds, 14u);
        AEAD_CHECK_EQ_U64(k.key_len, 24u);
        aead_aria_clear(&k);
    }
    AEAD_CHECK(decode("000102030405060708090a0b0c0d0e0f"
                      "101112131415161718191a1b1c1d1e1f",
                      key, sizeof(key)) == 32u);
    {
        aead_aria_key k;

        AEAD_CHECK(aead_aria_init(&k, key, 32u) == AEAD_OK);
        AEAD_CHECK_EQ_U64(k.rounds, 16u);
        AEAD_CHECK_EQ_U64(k.key_len, 32u);
        aead_aria_clear(&k);
    }
}

/* ------------------------------------------------------------------ */
/* KATs                                                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(aria_rfc5794_kat)
{
    size_t v;

    for (v = 0u; v < sizeof(kat_rfc5794) / sizeof(kat_rfc5794[0]); v++) {
        const aria_vec *t = &kat_rfc5794[v];
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t got[16];
        uint8_t back[16];
        size_t klen;
        aead_aria_key k;

        klen = decode(t->key, key, sizeof(key));
        AEAD_CHECK_MSG(klen != (size_t)-1, t->id);
        AEAD_CHECK_MSG(decode(t->pt, pt, sizeof(pt)) == 16u, t->id);
        AEAD_CHECK_MSG(decode(t->ct, want, sizeof(want)) == 16u, t->id);
        AEAD_CHECK_MSG(aead_aria_init(&k, key, klen) == AEAD_OK, t->id);

        AEAD_CHECK_MSG(aead_aria_encrypt_block(&k, pt, got) == AEAD_OK, t->id);
        AEAD_CHECK_EQ_MEM(got, want, 16u);

        AEAD_CHECK_MSG(aead_aria_decrypt_block(&k, want, back) == AEAD_OK,
                       t->id);
        AEAD_CHECK_EQ_MEM(back, pt, 16u);

        aead_aria_clear(&k);
    }
}

AEAD_TEST(aria_ecb_multi_block_kat)
{
    size_t v;

    for (v = 0u; v < sizeof(kat_ecb_multi) / sizeof(kat_ecb_multi[0]); v++) {
        const aria_vec *t = &kat_ecb_multi[v];
        uint8_t key[32];
        uint8_t pt[160];
        uint8_t want[160];
        uint8_t got[160];
        uint8_t back[160];
        size_t klen;
        aead_aria_key k;

        klen = decode(t->key, key, sizeof(key));
        AEAD_CHECK_MSG(klen != (size_t)-1, t->id);
        AEAD_CHECK_MSG(decode(t->pt, pt, sizeof(pt)) == 160u, t->id);
        AEAD_CHECK_MSG(decode(t->ct, want, sizeof(want)) == 160u, t->id);
        AEAD_CHECK_MSG(aead_aria_init(&k, key, klen) == AEAD_OK, t->id);

        AEAD_CHECK_MSG(aead_aria_ecb_encrypt(&k, pt, 160u, got, sizeof(got))
                       == AEAD_OK, t->id);
        AEAD_CHECK_EQ_MEM(got, want, 160u);

        AEAD_CHECK_MSG(aead_aria_ecb_decrypt(&k, want, 160u, back,
                                             sizeof(back)) == AEAD_OK, t->id);
        AEAD_CHECK_EQ_MEM(back, pt, 160u);

        /* The bulk entry point must agree with ECB byte for byte. */
        memset(got, 0, sizeof(got));
        AEAD_CHECK_MSG(aead_aria_encrypt_blocks(&k, pt, got, 10u) == AEAD_OK,
                       t->id);
        AEAD_CHECK_EQ_MEM(got, want, 160u);

        aead_aria_clear(&k);
    }
}

/* ------------------------------------------------------------------ */
/* Randomized round trips                                              */
/* ------------------------------------------------------------------ */

AEAD_TEST(aria_roundtrip_random)
{
    aead_prng prng;
    unsigned trial;

    aead_prng_seed(&prng, 0xA71A2026u);

    for (trial = 0u; trial < 100u; trial++) {
        static const size_t klen_choices[3] = { 16u, 24u, 32u };
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t ct[16];
        uint8_t back[16];
        size_t klen = klen_choices[trial % 3u];
        aead_aria_key k;

        aead_prng_bytes(&prng, key, klen);
        aead_prng_bytes(&prng, pt, sizeof(pt));

        AEAD_CHECK(aead_aria_init(&k, key, klen) == AEAD_OK);
        AEAD_CHECK(aead_aria_encrypt_block(&k, pt, ct) == AEAD_OK);
        AEAD_CHECK(aead_aria_decrypt_block(&k, ct, back) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back, pt, 16u);

        /* A single-bit plaintext change must change the ciphertext (no
         * accidentally identity-like round). */
        pt[trial % 16u] ^= 0x01u;
        AEAD_CHECK(aead_aria_encrypt_block(&k, pt, back) == AEAD_OK);
        AEAD_CHECK(memcmp(back, ct, 16u) != 0);

        aead_aria_clear(&k);
    }
}

/* ------------------------------------------------------------------ */
/* In-place, overlap, NULL, zero-length                                */
/* ------------------------------------------------------------------ */

AEAD_TEST(aria_inplace_matches_out_of_place)
{
    aead_prng prng;
    unsigned trial;

    aead_prng_seed(&prng, 0x1417A2026u);

    for (trial = 0u; trial < 50u; trial++) {
        uint8_t key[32];
        uint8_t pt[64];
        uint8_t out[64];
        uint8_t inplace[64];
        size_t klen = (trial % 3u == 0u) ? 16u : ((trial % 3u == 1u) ? 24u : 32u);
        aead_aria_key k;

        aead_prng_bytes(&prng, key, klen);
        aead_prng_bytes(&prng, pt, sizeof(pt));
        AEAD_CHECK(aead_aria_init(&k, key, klen) == AEAD_OK);

        AEAD_CHECK(aead_aria_encrypt_blocks(&k, pt, out, 4u) == AEAD_OK);
        memcpy(inplace, pt, sizeof(pt));
        AEAD_CHECK(aead_aria_encrypt_blocks(&k, inplace, inplace, 4u) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(inplace, out, sizeof(out));

        AEAD_CHECK(aead_aria_decrypt_blocks(&k, out, inplace, 4u) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(inplace, pt, sizeof(pt));

        /* single block in place */
        memcpy(inplace, pt, 16u);
        AEAD_CHECK(aead_aria_encrypt_block(&k, inplace, inplace) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(inplace, out, 16u);

        aead_aria_clear(&k);
    }
}

AEAD_TEST(aria_partial_overlap_rejected)
{
    uint8_t key[16];
    uint8_t buf[64];
    uint8_t want[64];
    aead_aria_key k;

    memset(key, 0x11, sizeof(key));
    memset(buf, 0x22, sizeof(buf));
    memcpy(want, buf, sizeof(buf));
    AEAD_CHECK(aead_aria_init(&k, key, sizeof(key)) == AEAD_OK);

    /* one block, shifted by one byte: illegal */
    AEAD_CHECK_EQ_U64(aead_aria_encrypt_block(&k, buf, buf + 1),
                      AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_U64(aead_aria_decrypt_block(&k, buf, buf + 1),
                      AEAD_ERR_OVERLAP);
    /* the whole buffer must be untouched after a rejected call */
    AEAD_CHECK_EQ_MEM(buf, want, sizeof(buf));

    /* bulk: shifted by one byte */
    AEAD_CHECK_EQ_U64(aead_aria_encrypt_blocks(&k, buf, buf + 1, 2u),
                      AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, want, sizeof(buf));
    AEAD_CHECK_EQ_U64(aead_aria_decrypt_blocks(&k, buf + 1, buf, 2u),
                      AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, want, sizeof(buf));

    /* ECB: same */
    AEAD_CHECK_EQ_U64(aead_aria_ecb_encrypt(&k, buf, 32u, buf + 1, 32u),
                      AEAD_ERR_OVERLAP);
    AEAD_CHECK_EQ_MEM(buf, want, sizeof(buf));

    /* disjoint ranges that merely touch are legal */
    AEAD_CHECK(aead_aria_encrypt_blocks(&k, buf, buf + 32, 2u) == AEAD_OK);

    aead_aria_clear(&k);
}

AEAD_TEST(aria_null_and_length_errors)
{
    uint8_t key[16];
    uint8_t block[16];
    uint8_t out[32];
    aead_aria_key k;
    aead_aria_key zero;

    memset(key, 0x33, sizeof(key));
    memset(block, 0x44, sizeof(block));
    memset(out, 0, sizeof(out));
    memset(&zero, 0, sizeof(zero));

    /* NULL context / buffers */
    AEAD_CHECK_EQ_U64(aead_aria_init(NULL, key, 16u), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aria_init(&k, NULL, 16u), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aria_encrypt_block(NULL, block, out),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aria_encrypt_block(&zero, block, out),
                      AEAD_ERR_STATE);
    AEAD_CHECK_EQ_U64(aead_aria_decrypt_block(&zero, block, out),
                      AEAD_ERR_STATE);

    AEAD_CHECK(aead_aria_init(&k, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_aria_encrypt_block(&k, NULL, out), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aria_encrypt_block(&k, block, NULL), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aria_decrypt_block(&k, NULL, out), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aria_encrypt_blocks(&k, NULL, out, 1u),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_aria_encrypt_blocks(&k, block, NULL, 1u),
                      AEAD_ERR_NULL_PTR);

    /* bad key lengths */
    AEAD_CHECK_EQ_U64(aead_aria_init(&k, key, 0u), AEAD_ERR_KEY_LEN);
    AEAD_CHECK_EQ_U64(aead_aria_init(&k, key, 15u), AEAD_ERR_KEY_LEN);
    AEAD_CHECK_EQ_U64(aead_aria_init(&k, key, 17u), AEAD_ERR_KEY_LEN);
    AEAD_CHECK_EQ_U64(aead_aria_init(&k, key, 31u), AEAD_ERR_KEY_LEN);
    AEAD_CHECK_EQ_U64(aead_aria_init(&k, key, 33u), AEAD_ERR_KEY_LEN);
    /* a failed init leaves the context unusable, not half-built */
    AEAD_CHECK_EQ_U64(aead_aria_encrypt_block(&k, block, out), AEAD_ERR_STATE);

    /* ECB length rules */
    AEAD_CHECK(aead_aria_init(&k, key, sizeof(key)) == AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_aria_ecb_encrypt(&k, block, 0u, out, sizeof(out)),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_aria_ecb_encrypt(&k, block, 15u, out, sizeof(out)),
                      AEAD_ERR_INCOMPLETE_BLOCK);
    AEAD_CHECK_EQ_U64(aead_aria_ecb_encrypt(&k, block, 17u, out, sizeof(out)),
                      AEAD_ERR_INCOMPLETE_BLOCK);
    AEAD_CHECK_EQ_U64(aead_aria_ecb_encrypt(&k, block, 32u, out, 31u),
                      AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK_EQ_U64(aead_aria_ecb_decrypt(&k, block, 32u, out, 16u),
                      AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK_EQ_U64(aead_aria_ecb_encrypt(&k, NULL, 16u, out, sizeof(out)),
                      AEAD_ERR_NULL_PTR);

    /* nblocks == 0 is a successful no-op, even with NULL buffers */
    AEAD_CHECK_EQ_U64(aead_aria_encrypt_blocks(&k, NULL, NULL, 0u), AEAD_OK);
    AEAD_CHECK_EQ_U64(aead_aria_decrypt_blocks(&k, NULL, NULL, 0u), AEAD_OK);

    /* clear is safe twice and on NULL */
    aead_aria_clear(&k);
    aead_aria_clear(&k);
    aead_aria_clear(NULL);
}

/* ------------------------------------------------------------------ */
/* Context copy and schedule independence                              */
/* ------------------------------------------------------------------ */

AEAD_TEST(aria_context_copy_and_distinct_keys)
{
    uint8_t key_a[16];
    uint8_t key_b[16];
    uint8_t pt[16];
    uint8_t ct_a[16];
    uint8_t ct_b[16];
    uint8_t back[16];
    aead_aria_key ka;
    aead_aria_key kb;
    aead_aria_key copy;

    memset(key_a, 0x01, sizeof(key_a));
    memset(key_b, 0x02, sizeof(key_b));
    memset(pt, 0x03, sizeof(pt));

    AEAD_CHECK(aead_aria_init(&ka, key_a, sizeof(key_a)) == AEAD_OK);
    AEAD_CHECK(aead_aria_init(&kb, key_b, sizeof(key_b)) == AEAD_OK);
    AEAD_CHECK(aead_aria_encrypt_block(&ka, pt, ct_a) == AEAD_OK);
    AEAD_CHECK(aead_aria_encrypt_block(&kb, pt, ct_b) == AEAD_OK);
    AEAD_CHECK(memcmp(ct_a, ct_b, 16u) != 0);

    /* A context may be memcpy'd and used at the new address (invariant I2). */
    memcpy(&copy, &ka, sizeof(copy));
    AEAD_CHECK(aead_aria_decrypt_block(&copy, ct_a, back) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, 16u);

    aead_aria_clear(&ka);
    aead_aria_clear(&kb);
    aead_aria_clear(&copy);
}
