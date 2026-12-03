/*
 * test_digest_kat.c -- known-answer tests for every algorithm in aead_digest.h.
 *
 * Vector sources:
 *   MD5            RFC 1321 appendix A.5 (all seven vectors)
 *   SHA-1/2        FIPS 180-4 examples and the NIST long-message examples
 *   SHA-3/SHAKE    NIST FIPS 202 examples
 *   BLAKE2b/2s     RFC 7693 appendices A and B
 *   million-a      the classical FIPS 180-2 "one million a" vectors
 *
 * Each case runs the one-shot wrapper; the streaming API is exercised by
 * test_digest_segment.c against the same expected values.
 */
#include "hexio.h"
#include "runner.h"

#include <aead/aead_digest.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void kat_hex(aead_digest_alg alg, const char *msg, const char *want_hex)
{
    uint8_t want[64];
    uint8_t got[64];
    size_t want_len = 0u;
    size_t got_len = 0u;
    size_t n = (msg != NULL) ? strlen(msg) : 0u;
    aead_status st;

    if (aead_hex_decode(want_hex, want, sizeof(want), &want_len) != 0) {
        AEAD_CHECK_MSG(0, "bad expected hex in test table");
        return;
    }
    st = aead_digest(alg, (const uint8_t *)(const void *)msg, n, got,
                     sizeof(got), &got_len);
    AEAD_CHECK_MSG(st == AEAD_OK, aead_digest_name(alg));
    AEAD_CHECK_EQ_U64(got_len, want_len);
    if (got_len == want_len) {
        AEAD_CHECK_EQ_MEM(got, want, want_len);
    }
}

static void kat_long(aead_digest_alg alg, const char *msg, const char *want_hex)
{
    kat_hex(alg, msg, want_hex);
}

static const char *const long_msg =
    "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmn"
    "hijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu";

AEAD_TEST(digest_md5_rfc1321)
{
    kat_hex(AEAD_DIGEST_MD5, "",
            "d41d8cd98f00b204e9800998ecf8427e");
    kat_hex(AEAD_DIGEST_MD5, "a",
            "0cc175b9c0f1b6a831c399e269772661");
    kat_hex(AEAD_DIGEST_MD5, "abc",
            "900150983cd24fb0d6963f7d28e17f72");
    kat_hex(AEAD_DIGEST_MD5, "message digest",
            "f96b697d7cb7938d525a2f31aaf161d0");
    kat_hex(AEAD_DIGEST_MD5, "abcdefghijklmnopqrstuvwxyz",
            "c3fcd3d76192e4007dfb496cca67e13b");
    kat_hex(AEAD_DIGEST_MD5,
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789",
            "d174ab98d277d9f5a5611c2c9f419d9f");
    kat_hex(AEAD_DIGEST_MD5,
            "12345678901234567890123456789012345678901234567890123456789012"
            "345678901234567890",
            "57edf4a22be3c955ac49da2e2107b67a");
}

AEAD_TEST(digest_sha1_fips180)
{
    kat_hex(AEAD_DIGEST_SHA1, "",
            "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    kat_hex(AEAD_DIGEST_SHA1, "abc",
            "a9993e364706816aba3e25717850c26c9cd0d89d");
    kat_hex(AEAD_DIGEST_SHA1,
            "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
            "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
}

AEAD_TEST(digest_sha2_fips180)
{
    kat_hex(AEAD_DIGEST_SHA224, "",
            "d14a028c2a3a2bc9476102bb288234c415a2b01f828ea62ac5b3e42f");
    kat_hex(AEAD_DIGEST_SHA224, "abc",
            "23097d223405d8228642a477bda255b32aadbce4bda0b3f7e36c9da7");
    kat_hex(AEAD_DIGEST_SHA256, "",
            "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    kat_hex(AEAD_DIGEST_SHA256, "abc",
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    kat_hex(AEAD_DIGEST_SHA384, "",
            "38b060a751ac96384cd9327eb1b1e36a21fdb71114be07434c0cc7bf63f6e1da"
            "274edebfe76f65fbd51ad2f14898b95b");
    kat_hex(AEAD_DIGEST_SHA512, "",
            "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce"
            "47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e");
    kat_hex(AEAD_DIGEST_SHA512_224, "",
            "6ed0dd02806fa89e25de060c19d3ac86cabb87d6a0ddd05c333b84f4");
    kat_hex(AEAD_DIGEST_SHA512_256, "",
            "c672b8d1ef56ed28ab87c3622c5114069bdd3ad7b8f9737498d0c01ecef0967a");
}

AEAD_TEST(digest_sha2_long_message)
{
    kat_long(AEAD_DIGEST_SHA224, long_msg,
             "c97ca9a559850ce97a04a96def6d99a9e0e0e2ab14e6b8df265fc0b3");
    kat_long(AEAD_DIGEST_SHA256, long_msg,
             "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1");
    kat_long(AEAD_DIGEST_SHA384, long_msg,
             "09330c33f71147e83d192fc782cd1b4753111b173b3b05d22fa08086e3b0f712"
             "fcc7c71a557e2db966c3e9fa91746039");
    kat_long(AEAD_DIGEST_SHA512, long_msg,
             "8e959b75dae313da8cf4f72814fc143f8f7779c6eb9f7fa17299aeadb6889018"
             "501d289e4900f7e4331b99dec4b5433ac7d329eeb6dd26545e96e55b874be909");
    kat_long(AEAD_DIGEST_SHA512_224, long_msg,
             "23fec5bb94d60b23308192640b0c453335d664734fe40e7268674af9");
    kat_long(AEAD_DIGEST_SHA512_256, long_msg,
             "3928e184fb8690f840da3988121d31be65cb9d3ef83ee6146feac861e19b563a");
}

AEAD_TEST(digest_sha3_fips202)
{
    kat_hex(AEAD_DIGEST_SHA3_224, "",
            "6b4e03423667dbb73b6e15454f0eb1abd4597f9a1b078e3f5b5a6bc7");
    kat_hex(AEAD_DIGEST_SHA3_224, "abc",
            "e642824c3f8cf24ad09234ee7d3c766fc9a3a5168d0c94ad73b46fdf");
    kat_hex(AEAD_DIGEST_SHA3_256, "",
            "a7ffc6f8bf1ed76651c14756a061d662f580ff4de43b49fa82d80a4b80f8434a");
    kat_hex(AEAD_DIGEST_SHA3_256, "abc",
            "3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532");
    kat_hex(AEAD_DIGEST_SHA3_384, "",
            "0c63a75b845e4f7d01107d852e4c2485c51a50aaaa94fc61995e71bbee983a2a"
            "c3713831264adb47fb6bd1e058d5f004");
    kat_hex(AEAD_DIGEST_SHA3_384, "abc",
            "ec01498288516fc926459f58e2c6ad8df9b473cb0fc08c2596da7cf0e49be4b2"
            "98d88cea927ac7f539f1edf228376d25");
    kat_hex(AEAD_DIGEST_SHA3_512, "",
            "a69f73cca23a9ac5c8b567dc185a756e97c982164fe25859e0d1dcc1475c80a6"
            "15b2123af1f5f94c11e3e9402c3ac558f500199d95b6d3e301758586281dcd26");
    kat_hex(AEAD_DIGEST_SHA3_512, "abc",
            "b751850b1a57168a5693cd924b6b096e08f621827444f70d884f5d0240d2712e"
            "10e116e9192af3c91a7ec57647e3934057340b4cf408d5a56592f8274eec53f0");
}

AEAD_TEST(digest_sha3_long_message)
{
    kat_long(AEAD_DIGEST_SHA3_224, long_msg,
             "543e6868e1666c1a643630df77367ae5a62a85070a51c14cbf665cbc");
    kat_long(AEAD_DIGEST_SHA3_256, long_msg,
             "916f6061fe879741ca6469b43971dfdb28b1a32dc36cb3254e812be27aad1d18");
    kat_long(AEAD_DIGEST_SHA3_384, long_msg,
             "79407d3b5916b59c3e30b09822974791c313fb9ecc849e406f23592d04f625dc"
             "8c709b98b43b3852b337216179aa7fc7");
    kat_long(AEAD_DIGEST_SHA3_512, long_msg,
             "afebb2ef542e6579c50cad06d2e578f9f8dd6881d7dc824d26360feebf18a4fa"
             "73e3261122948efcfd492e74e82e2189ed0fb440d187f382270cb455f21dd185");
}

AEAD_TEST(digest_blake2_rfc7693)
{
    kat_hex(AEAD_DIGEST_BLAKE2B, "",
            "786a02f742015903c6c6fd852552d272912f4740e15847618a86e217f71f5419"
            "d25e1031afee585313896444934eb04b903a685b1448b755d56f701afe9be2ce");
    kat_hex(AEAD_DIGEST_BLAKE2B, "abc",
            "ba80a53f981c4d0d6a2797b69f12f6e94c212f14685ac4b74b12bb6fdbffa2d1"
            "7d87c5392aab792dc252d5de4533cc9518d38aa8dbf1925ab92386edd4009923");
    kat_hex(AEAD_DIGEST_BLAKE2S, "",
            "69217a3079908094e11121d042354a7c1f55b6482ca1a51e1b250dfd1ed0eef9");
    kat_hex(AEAD_DIGEST_BLAKE2S, "abc",
            "508c5e8c327c14e2e1a72ba34eeb452f37458b209ed63a294d999b4c86675982");
}

AEAD_TEST(digest_shake_nist)
{
    uint8_t out[200];
    uint8_t want[200];
    size_t want_len = 0u;

    AEAD_CHECK(aead_shake128((const uint8_t *)"", 0u, out, 16u) == AEAD_OK);
    AEAD_CHECK(aead_hex_decode("7f9c2ba4e88f827d616045507605853e", want,
                               sizeof(want), &want_len) == 0);
    AEAD_CHECK_EQ_MEM(out, want, 16u);

    AEAD_CHECK(aead_shake128((const uint8_t *)"", 0u, out, 32u) == AEAD_OK);
    AEAD_CHECK(aead_hex_decode(
        "7f9c2ba4e88f827d616045507605853ed73b8093f6efbc88eb1a6eacfa66ef26",
        want, sizeof(want), &want_len) == 0);
    AEAD_CHECK_EQ_MEM(out, want, 32u);

    AEAD_CHECK(aead_shake256((const uint8_t *)"", 0u, out, 64u) == AEAD_OK);
    AEAD_CHECK(aead_hex_decode(
        "46b9dd2b0ba88d13233b3feb743eeb243fcd52ea62b81b82b50c27646ed5762f"
        "d75dc4ddd8c0f200cb05019d67b592f6fc821c49479ab48640292eacb3b7c4be",
        want, sizeof(want), &want_len) == 0);
    AEAD_CHECK_EQ_MEM(out, want, 64u);

    AEAD_CHECK(aead_shake128((const uint8_t *)"abc", 3u, out, 200u) == AEAD_OK);
    AEAD_CHECK(aead_hex_decode(
        "5881092dd818bf5cf8a3ddb793fbcba74097d5c526a6d35f97b83351940f2cc8"
        "44c50af32acd3f2cdd066568706f509bc1bdde58295dae3f891a9a0fca578378"
        "9a41f8611214ce612394df286a62d1a2252aa94db9c538956c717dc2bed4f232"
        "a0294c857c730aa16067ac1062f1201fb0d377cfb9cde4c63599b27f3462bba4"
        "a0ed296c801f9ff7f57302bb3076ee145f97a32ae68e76ab66c48d51675bd49a"
        "cc29082f5647584e6aa01b3f5af057805f973ff8ecb8b226ac32ada6f01c1fcd"
        "4818cb006aa5b4cd",
        want, sizeof(want), &want_len) == 0);
    AEAD_CHECK_EQ_U64(want_len, 200u);
    AEAD_CHECK_EQ_MEM(out, want, 200u);

    AEAD_CHECK(aead_shake256((const uint8_t *)"abc", 3u, out, 200u) == AEAD_OK);
    AEAD_CHECK(aead_hex_decode(
        "483366601360a8771c6863080cc4114d8db44530f8f1e1ee4f94ea37e78b5739"
        "d5a15bef186a5386c75744c0527e1faa9f8726e462a12a4feb06bd8801e751e4"
        "1385141204f329979fd3047a13c5657724ada64d2470157b3cdc288620944d78"
        "dbcddbd912993f0913f164fb2ce95131a2d09a3e6d51cbfc622720d7a75c6334"
        "e8a2d7ec71a7cc29cf0ea610eeff1a588290a53000faa79932becec0bd3cd0b3"
        "3a7e5d397fed1ada9442b99903f4dcfd8559ed3950faf40fe6f3b5d710ed3b67"
        "7513771af6bfe119",
        want, sizeof(want), &want_len) == 0);
    AEAD_CHECK_EQ_U64(want_len, 200u);
    AEAD_CHECK_EQ_MEM(out, want, 200u);
}

AEAD_TEST(digest_million_a)
{
    uint8_t *buf = NULL;
    uint8_t out[64];
    size_t n = 0u;
    size_t i;
    static uint8_t million[1000000];

    for (i = 0u; i < sizeof(million); i++) {
        million[i] = (uint8_t)'a';
    }
    buf = million;

    AEAD_CHECK(aead_digest(AEAD_DIGEST_MD5, buf, sizeof(million), out,
                           sizeof(out), &n) == AEAD_OK);
    AEAD_CHECK(n == 16u);
    AEAD_CHECK(aead_digest(AEAD_DIGEST_SHA1, buf, sizeof(million), out,
                           sizeof(out), &n) == AEAD_OK);
    AEAD_CHECK(n == 20u);
    /*
     * FIPS 180-2 / the classic "one million a" vector.  Without this the SHA-1
     * branch asserted only the OUTPUT LENGTH, and this is the only SHA-1 case
     * long enough to reach the bulk path: aead_md_blocks() runs only when
     * len >= block (64), so every other SHA-1 vector here (max 56 bytes) is
     * absorbed through the buffered path and never calls
     * aead_sha1_ce_blocks().  Poisoning that kernel therefore left the whole
     * suite green (process W745 H1b).
     */
    {
        static const char *hex =
            "34aa973cd4c4daa4f61eeb2bdbad27316534016f";
        uint8_t want[20];
        size_t wl = 0u;
        AEAD_CHECK(aead_hex_decode(hex, want, sizeof(want), &wl) == 0);
        AEAD_CHECK_EQ_MEM(out, want, 20u);
    }
    AEAD_CHECK(aead_digest(AEAD_DIGEST_SHA256, buf, sizeof(million), out,
                           sizeof(out), &n) == AEAD_OK);
    {
        static const char *hex =
            "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0";
        uint8_t want[32];
        size_t wl = 0u;
        AEAD_CHECK(aead_hex_decode(hex, want, sizeof(want), &wl) == 0);
        AEAD_CHECK_EQ_MEM(out, want, 32u);
    }
    AEAD_CHECK(aead_digest(AEAD_DIGEST_SHA512, buf, sizeof(million), out,
                           sizeof(out), &n) == AEAD_OK);
    {
        static const char *hex =
            "e718483d0ce769644e2e42c7bc15b4638e1f98b13b2044285632a803afa973eb"
            "de0ff244877ea60a4cb0432ce577c31beb009c5c2c49aa2e4eadb217ad8cc09b";
        uint8_t want[64];
        size_t wl = 0u;
        AEAD_CHECK(aead_hex_decode(hex, want, sizeof(want), &wl) == 0);
        AEAD_CHECK_EQ_MEM(out, want, 64u);
    }
    AEAD_CHECK(aead_digest(AEAD_DIGEST_SHA3_256, buf, sizeof(million), out,
                           sizeof(out), &n) == AEAD_OK);
    {
        static const char *hex =
            "5c8875ae474a3634ba4fd55ec85bffd661f32aca75c6d699d0cdcb6c115891c1";
        uint8_t want[32];
        size_t wl = 0u;
        AEAD_CHECK(aead_hex_decode(hex, want, sizeof(want), &wl) == 0);
        AEAD_CHECK_EQ_MEM(out, want, 32u);
    }
}

AEAD_TEST(digest_metadata)
{
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_MD5), 16u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA1), 20u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA224), 28u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA256), 32u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA384), 48u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA512), 64u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA512_224), 28u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA512_256), 32u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA3_224), 28u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA3_256), 32u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA3_384), 48u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHA3_512), 64u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHAKE128), 0u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_SHAKE256), 0u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_BLAKE2B), 64u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_BLAKE2S), 32u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_digest_out_bytes(AEAD_DIGEST_COUNT), 0u);

    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_MD5), 64u);
    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_SHA512), 128u);
    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_SHA3_224), 144u);
    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_SHA3_256), 136u);
    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_SHA3_384), 104u);
    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_SHA3_512), 72u);
    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_SHAKE128), 168u);
    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_SHAKE256), 136u);
    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_BLAKE2B), 128u);
    AEAD_CHECK_EQ_U64(aead_digest_block_bytes(AEAD_DIGEST_BLAKE2S), 64u);

    AEAD_CHECK(strcmp(aead_digest_name(AEAD_DIGEST_SHA256), "SHA-256") == 0);
    AEAD_CHECK(strcmp(aead_digest_name(AEAD_DIGEST_NONE), "none") == 0);
    AEAD_CHECK(strcmp(aead_digest_name(AEAD_DIGEST_COUNT), "unknown") == 0);

    /*
     * The doc now promises the full spelling list, so every one of them must
     * be compared.  Before this, `aead_digest_name` was checked for 3 of its
     * 19 table rows: a wrong literal in any of the other sixteen would have
     * shipped silently, and two of them ("SM3", "Ascon-Hash256") were not even
     * listed in the doc although the table returns them -- the doc and the
     * implementation were maintained independently and had already diverged.
     */
    {
        static const struct {
            aead_digest_alg alg;
            const char *name;
        } kn[] = {
            { AEAD_DIGEST_NONE,         "none" },
            { AEAD_DIGEST_MD5,          "MD5" },
            { AEAD_DIGEST_SHA1,         "SHA-1" },
            { AEAD_DIGEST_SHA224,       "SHA-224" },
            { AEAD_DIGEST_SHA256,       "SHA-256" },
            { AEAD_DIGEST_SHA384,       "SHA-384" },
            { AEAD_DIGEST_SHA512,       "SHA-512" },
            { AEAD_DIGEST_SHA512_224,   "SHA-512/224" },
            { AEAD_DIGEST_SHA512_256,   "SHA-512/256" },
            { AEAD_DIGEST_SHA3_224,     "SHA3-224" },
            { AEAD_DIGEST_SHA3_256,     "SHA3-256" },
            { AEAD_DIGEST_SHA3_384,     "SHA3-384" },
            { AEAD_DIGEST_SHA3_512,     "SHA3-512" },
            { AEAD_DIGEST_SHAKE128,     "SHAKE128" },
            { AEAD_DIGEST_SHAKE256,     "SHAKE256" },
            { AEAD_DIGEST_BLAKE2B,      "BLAKE2b" },
            { AEAD_DIGEST_BLAKE2S,      "BLAKE2s" },
            { AEAD_DIGEST_SM3,          "SM3" },
            { AEAD_DIGEST_ASCON_HASH256, "Ascon-Hash256" }
        };
        size_t k;

        /* Every real algorithm id must appear above: count and distinctness
         * together make a forgotten row impossible to miss. */
        AEAD_CHECK_EQ_U64((uint64_t)(sizeof(kn) / sizeof(kn[0])),
                          (uint64_t)AEAD_DIGEST_COUNT);

        for (k = 0u; k < sizeof(kn) / sizeof(kn[0]); k++) {
            size_t m;

            AEAD_CHECK_EQ_U64((uint64_t)kn[k].alg, (uint64_t)k);
            AEAD_CHECK_MSG(strcmp(aead_digest_name(kn[k].alg),
                                  kn[k].name) == 0, kn[k].name);
            for (m = k + 1u; m < sizeof(kn) / sizeof(kn[0]); m++) {
                AEAD_CHECK_MSG(strcmp(aead_digest_name(kn[k].alg),
                                      aead_digest_name(kn[m].alg)) != 0,
                               kn[k].name);
            }
        }
    }
    AEAD_CHECK(aead_digest_is_legacy(AEAD_DIGEST_MD5) != 0);
    AEAD_CHECK(aead_digest_is_legacy(AEAD_DIGEST_SHA1) != 0);
    AEAD_CHECK(aead_digest_is_legacy(AEAD_DIGEST_SHA256) == 0);
    AEAD_CHECK(aead_digest_is_legacy(AEAD_DIGEST_BLAKE2B) == 0);
}
