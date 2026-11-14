/*
 * snippet_digests.c -- digests, XOF and MACs.
 *
 * Covers the generic 16-algorithm context, a fixed-size convenience wrapper,
 * SHAKE squeezing in two parts, and the three MAC constructions.
 */
#include <aead/aead.h>
#include <aead/aead_digest.h>
#include <aead/aead_kdf.h>

#include <stdio.h>
#include <string.h>

static void print_hex(const char *label, const uint8_t *p, size_t n)
{
    size_t i;
    printf("%s", label);
    for (i = 0; i < n; i++) {
        printf("%02x", (unsigned)p[i]);
    }
    printf("\n");
}

int main(void)
{
    uint8_t data[64];
    uint8_t digest[64];
    uint8_t shake_out[64];
    size_t digest_len = 0;
    aead_digest_ctx ctx;
    aead_status st;

    memset(data, 0x5a, sizeof(data));

    /* Generic streaming context: the algorithm is a run-time value. */
    st = aead_digest_init(&ctx, AEAD_DIGEST_SHA256);
    if (st != AEAD_OK) {
        return 1;
    }
    if (aead_digest_update(&ctx, data, 32) != AEAD_OK) {
        return 1;
    }
    if (aead_digest_update(&ctx, data + 32, 32) != AEAD_OK) {
        return 1;
    }
    st = aead_digest_final(&ctx, digest, sizeof(digest), &digest_len);
    if (st != AEAD_OK) {
        return 1;
    }
    print_hex("SHA-256      ", digest, digest_len);
    aead_digest_clear(&ctx);

    /* Fixed-size convenience wrapper: no out_cap argument. */
    if (aead_sha512(data, sizeof(data), digest) != AEAD_OK) {
        return 1;
    }
    print_hex("SHA-512      ", digest, 64);

    /* BLAKE2b, which is the one digest where this library is faster than
     * OpenSSL on the reference machine. */
    if (aead_blake2b(data, sizeof(data), digest) != AEAD_OK) {
        return 1;
    }
    print_hex("BLAKE2b      ", digest, 64);

    /* XOF: squeeze in two parts; concatenation equals one 64-byte squeeze. */
    if (aead_xof_init(&ctx, AEAD_DIGEST_SHAKE256) != AEAD_OK) {
        return 1;
    }
    if (aead_xof_update(&ctx, data, sizeof(data)) != AEAD_OK) {
        return 1;
    }
    if (aead_xof_squeeze(&ctx, shake_out, 32) != AEAD_OK) {
        return 1;
    }
    if (aead_xof_squeeze(&ctx, shake_out + 32, 32) != AEAD_OK) {
        return 1;
    }
    print_hex("SHAKE256 x64 ", shake_out, 64);
    aead_digest_clear(&ctx);

    /* HMAC-SHA256 */
    {
        uint8_t mac[AEAD_SHA256_DIGEST_BYTES];
        if (aead_hmac_sha256(data, 32, data, sizeof(data), mac) != AEAD_OK) {
            return 1;
        }
        print_hex("HMAC-SHA256  ", mac, sizeof(mac));
        if (aead_hmac_sha256_verify(data, 32, data, sizeof(data), mac) !=
            AEAD_OK) {
            return 1;
        }
    }

    /* CMAC-AES-128 */
    {
        uint8_t kb[16];
        uint8_t mac[16];
        aead_key key;
        memset(kb, 0x11, sizeof(kb));
        if (aead_key_init(&key, AEAD_CIPHER_AES_128, kb, sizeof(kb)) !=
            AEAD_OK) {
            return 1;
        }
        if (aead_cmac(&key, data, sizeof(data), mac, sizeof(mac)) != AEAD_OK) {
            return 1;
        }
        print_hex("CMAC-AES-128 ", mac, sizeof(mac));
        aead_key_clear(&key);
    }

    /* Poly1305: a one-time key.  Reusing it destroys authenticity. */
    {
        uint8_t poly_key[AEAD_POLY1305_KEY_SIZE];
        uint8_t mac[AEAD_POLY1305_TAG_SIZE];
        memset(poly_key, 0x77, sizeof(poly_key));
        if (aead_poly1305(poly_key, data, sizeof(data), mac) != AEAD_OK) {
            return 1;
        }
        print_hex("Poly1305     ", mac, sizeof(mac));
    }

    /* HKDF-SHA256: extract then expand. */
    {
        uint8_t prk[AEAD_HKDF_SHA256_PRK_BYTES];
        uint8_t okm[42];
        if (aead_hkdf_sha256_extract(NULL, 0, data, sizeof(data), prk) !=
            AEAD_OK) {
            return 1;
        }
        if (aead_hkdf_sha256_expand(prk, (const uint8_t *)"ctx", 3, okm,
                                    sizeof(okm)) != AEAD_OK) {
            return 1;
        }
        print_hex("HKDF OKM     ", okm, sizeof(okm));
    }
    return 0;
}
