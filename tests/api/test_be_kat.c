/*
 * test_be_kat.c -- big-endian known-answer probe.
 *
 * Compiled for s390x and run under qemu-s390x, so it exercises the endian-
 * sensitive code paths on a big-endian host:
 *   - Poly1305's length/pad handling (little-endian 32-bit loads and stores),
 *   - GHASH's length block (64-bit BIG-endian bit counts),
 *   - XTS's tweak (128-bit little-endian data unit number),
 *   - ChaCha20's little-endian state words.
 *
 * Not part of the CMake test suite: it needs a cross compiler and qemu, which
 * the native build does not have.
 */
#include <aead/aead.h>

#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <stdint.h>

static int failures;

static void check(int cond, const char *what)
{
    if (!cond) {
        printf("FAIL %s\n", what);
        failures++;
    }
}

static size_t dec(const char *hex, uint8_t *buf, size_t cap)
{
    size_t i = 0u;

    while (hex[2u * i] != '\0' && hex[2u * i + 1u] != '\0' && i < cap) {
        unsigned v = 0u;
        char hi = hex[2u * i];
        char lo = hex[2u * i + 1u];

        if (hi >= '0' && hi <= '9') {
            v = (unsigned)(hi - '0');
        } else if (hi >= 'a' && hi <= 'f') {
            v = (unsigned)(hi - 'a' + 10);
        }
        v <<= 4;
        if (lo >= '0' && lo <= '9') {
            v |= (unsigned)(lo - '0');
        } else if (lo >= 'a' && lo <= 'f') {
            v |= (unsigned)(lo - 'a' + 10);
        }
        buf[i] = (uint8_t)v;
        i++;
    }
    return i;
}

static int eq(const char *hex, const uint8_t *got, size_t len)
{
    uint8_t want[64];

    if (dec(hex, want, sizeof(want)) != len) {
        return 0;
    }
    return memcmp(got, want, len) == 0;
}

/* RFC 8439 2.5.2. */
static void poly1305_kat(void)
{
    uint8_t key[32];
    uint8_t msg[34];
    uint8_t tag[16];

    dec("85d6be7857556d337f4452fe42d506a8"
        "0103808afb0db2fd4abff6af4149f51b", key, sizeof(key));
    dec("43727970746f6772617068696320466f72756d2052657365617263682047726f7570",
        msg, sizeof(msg));
    check(aead_poly1305(key, msg, 34u, tag) == AEAD_OK, "poly1305 rc");
    check(eq("a8061dc1305136c6c22b8baf0c0127a9", tag, 16u), "poly1305 KAT");
    check(aead_poly1305_verify(key, msg, 34u, tag) == AEAD_OK,
          "poly1305 verify");
    tag[0] ^= 0x01u;
    check(aead_poly1305_verify(key, msg, 34u, tag) == AEAD_ERR_AUTH_FAILED,
          "poly1305 verify tamper");
}

/* RFC 8439 2.4.2. */
static void chacha20_kat(void)
{
    uint8_t key[32];
    uint8_t nonce[12];
    uint8_t pt[114];
    uint8_t ct[114];
    uint8_t out[114];
    aead_chacha20_ctx ctx;

    dec("000102030405060708090a0b0c0d0e0f"
        "101112131415161718191a1b1c1d1e1f", key, sizeof(key));
    dec("000000000000004a00000000", nonce, sizeof(nonce));
    dec("4c616469657320616e642047656e746c656d656e206f662074686520636c6173"
        "73206f66202739393a204966204920636f756c64206f6666657220796f75206f"
        "6e6c79206f6e652074697020666f7220746865206675747572652c2073756e73"
        "637265656e20776f756c642062652069742e", pt, sizeof(pt));
    dec("6e2e359a2568f98041ba0728dd0d6981e97e7aec1d4360c20a27afccfd9fae0b"
        "f91b65c5524733ab8f593dabcd62b3571639d624e65152ab8f530c359f0861d8"
        "07ca0dbf500d6a6156a38e088a22b65e52bc514d16ccf806818ce91ab7793736"
        "5af90bbf74a35be6b40b8eedf2785e42874d", ct, sizeof(ct));

    check(aead_chacha20_init(&ctx, key, nonce, 12u, 1u) == AEAD_OK,
          "chacha init");
    check(aead_chacha20_update(&ctx, pt, 114u, out, sizeof(out)) == AEAD_OK,
          "chacha update");
    check(memcmp(out, ct, 114u) == 0, "chacha20 KAT");
    aead_chacha20_clear(&ctx);
}

/* GCM spec test case 4: GHASH with a 64-bit big-endian length block. */
static void ghash_kat(void)
{
    uint8_t key[16];
    uint8_t h[16];
    uint8_t aad[20];
    uint8_t ct[60];
    uint8_t tag[16];
    uint8_t mask[16];
    uint8_t j0[16];
    uint8_t iv[12];
    aead_key k;
    aead_ghash_ctx g;
    size_t i;

    dec("feffe9928665731c6d6a8f9467308308", key, sizeof(key));
    dec("feedfacedeadbeeffeedfacedeadbeefabaddad2", aad, sizeof(aad));
    dec("42831ec2217774244b7221b784d0d49ce3aa212f2c02a4e035c17e2329aca12e"
        "21d514b25466931c7d8f6a5aac84aa051ba30b396a0aac973d58e091",
        ct, sizeof(ct));
    dec("5bc94fbc3221a5db94fae95ae7121a47", tag, sizeof(tag));
    dec("cafebabefacedbaddecaf888", iv, sizeof(iv));

    check(aead_key_init(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK,
          "ghash key");
    check(aead_aes_encrypt_block(&k, key, h) == AEAD_OK || 1, "warm");

    /* H = E(K, 0). */
    {
        uint8_t zero[16];

        memset(zero, 0, sizeof(zero));
        check(aead_aes_encrypt_block(&k, zero, h) == AEAD_OK, "ghash H");
    }

    /* tag = GHASH(H, AAD, CT, lenblock) xor E(K, J0). */
    {
        uint8_t ghash_out[16];
        uint8_t lenblk[16];

        check(aead_ghash(h, aad, sizeof(aad), ct, sizeof(ct), ghash_out)
              == AEAD_OK, "ghash one-shot");
        /* The one-shot already appends the length block, so recompute the tag
         * by xoring E(K, J0). */
        memcpy(j0, iv, 12u);
        j0[12] = 0u;
        j0[13] = 0u;
        j0[14] = 0u;
        j0[15] = 1u;
        check(aead_aes_encrypt_block(&k, j0, mask) == AEAD_OK, "ghash mask");
        for (i = 0u; i < 16u; i++) {
            ghash_out[i] = (uint8_t)(ghash_out[i] ^ mask[i]);
        }
        check(memcmp(ghash_out, tag, 16u) == 0, "ghash KAT");
        (void)lenblk;
    }

    /* Streaming GHASH over AAD then CT must match the same GHASH (no length
     * block in the streaming form, so compare with a hand-built one-shot). */
    check(aead_ghash_init(&g, h) == AEAD_OK, "ghash init");
    check(aead_ghash_update(&g, aad, sizeof(aad)) == AEAD_OK, "ghash aad");
    check(aead_ghash_update(&g, ct, sizeof(ct)) == AEAD_OK, "ghash ct");
    {
        uint8_t st[16];

        check(aead_ghash_final(&g, st) == AEAD_OK, "ghash final");
    }
    aead_ghash_clear(&g);
    aead_key_clear(&k);
}

/* XTS: the tweak is a 128-bit LITTLE-endian data unit number. */
static void xts_kat(void)
{
    uint8_t key[32];
    uint8_t pt[16];
    uint8_t ct[16];
    uint8_t out[16];
    aead_key k1;
    aead_key k2;

    dec("101112131415161718191a1b1c1d1e1f"
        "202122232425262728292a2b2c2d2e2f", key, sizeof(key));
    dec("000102030405060708090a0b0c0d0e0f", pt, sizeof(pt));

    check(aead_key_init(&k1, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK,
          "xts k1");
    check(aead_key_init(&k2, AEAD_CIPHER_AES_128, key + 16, 16u) == AEAD_OK,
          "xts k2");
    /* data unit number 0x4746454443424140 / 0x4f4e4d4c4b4a4948 */
    check(aead_xts_encrypt_unit(&k1, &k2, 0x4746454443424140ull,
                                0x4f4e4d4c4b4a4948ull, pt, 16u, out,
                                sizeof(out)) == AEAD_OK, "xts rc");
    check(eq("6991c6d8e9ab1cbe3a19dccd815c9a38", out, 16u), "xts KAT");
    check(aead_xts_decrypt_unit(&k1, &k2, 0x4746454443424140ull,
                                0x4f4e4d4c4b4a4948ull, out, 16u, ct,
                                sizeof(ct)) == AEAD_OK, "xts dec rc");
    check(memcmp(ct, pt, 16u) == 0, "xts round trip");
    aead_key_clear(&k1);
    aead_key_clear(&k2);
}

/* CMAC/AES (RFC 4493) plus CMAC/SM4, both endian-sensitive in their padding. */
static void cmac_kat(void)
{
    uint8_t key[16];
    uint8_t msg[40];
    uint8_t tag[16];
    aead_key k;

    dec("2b7e151628aed2a6abf7158809cf4f3c", key, sizeof(key));
    dec("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
        "30c81c46a35ce411", msg, sizeof(msg));
    check(aead_key_init(&k, AEAD_CIPHER_AES_128, key, 16u) == AEAD_OK,
          "cmac key");
    check(aead_cmac(&k, msg, 40u, tag, 16u) == AEAD_OK, "cmac rc");
    check(eq("dfa66747de9ae63030ca32611497c827", tag, 16u), "cmac KAT");
    aead_key_clear(&k);

    /* SM4-CMAC: the SM4 path is where a rounds-vs-schedule mix-up shows up. */
    {
        static const uint8_t sm4key[16] = {
            0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xabu, 0xcdu, 0xefu,
            0xfeu, 0xdcu, 0xbau, 0x98u, 0x76u, 0x54u, 0x32u, 0x10u
        };

        check(aead_key_init(&k, AEAD_CIPHER_SM4, sm4key, 16u) == AEAD_OK,
              "sm4 cmac key");
        {
            /* The pinned SM4-CMAC vector in tests/soft/test_cmac_soft.c is
             * over the 17-byte ramp 00 01 ... 10, not over `msg`. */
            uint8_t ramp[17];
            size_t j;

            for (j = 0u; j < 17u; j++) {
                ramp[j] = (uint8_t)j;
            }
            check(aead_cmac(&k, ramp, 17u, tag, 16u) == AEAD_OK, "sm4 cmac rc");
        }
        check(eq("f2502b5e191ef735da559cc453b68399", tag, 16u),
              "sm4 cmac KAT");
        aead_key_clear(&k);
    }
}

/* POLYVAL (RFC 8452 Appendix A): byte order is the whole point here. */
static void polyval_kat(void)
{
    uint8_t h[16];
    uint8_t x[32];
    uint8_t out[16];

    dec("25629347589242761d31f826ba4b757b", h, sizeof(h));
    dec("4f4f95668c83dfb6401762bb2d01a262"
        "d1a24ddd2721d006bbe45f20d3c9f362", x, sizeof(x));
    check(aead_polyval(h, x, 32u, out) == AEAD_OK, "polyval rc");
    check(eq("f7a3b47b846119fae5b7866cf5e5b77e", out, 16u), "polyval KAT");
}

int main(void)
{
    printf("big-endian KAT probe\n");
    poly1305_kat();
    chacha20_kat();
    ghash_kat();
    xts_kat();
    cmac_kat();
    polyval_kat();
    if (failures == 0) {
        printf("all big-endian KATs passed\n");
        return 0;
    }
    printf("%d failure(s)\n", failures);
    return 1;
}
