/*
 * snippet_cpp_quickstart.cpp -- minimal C++ example, compiled by
 * scripts/check-doc-snippets.sh with -std=c++11.
 *
 * Referenced from docs/guide/quickstart.zh.md and .en.md.
 */
#include <aead/aead.hpp>

#include <cstdio>
#include <cstdint>
#include <cstring>

int main()
{
    std::uint8_t key_bytes[16];
    std::uint8_t nonce[12];
    std::uint8_t aad[16];
    std::uint8_t plaintext[64];
    std::uint8_t ciphertext[64];
    std::uint8_t recovered[64];
    std::uint8_t tag[16];

    std::memset(key_bytes, 0x11, sizeof(key_bytes));
    std::memset(nonce, 0x22, sizeof(nonce));
    std::memset(aad, 0x33, sizeof(aad));
    std::memset(plaintext, 0x44, sizeof(plaintext));

    aead::key key;
    aead_status st =
        aead::key_init(key, AEAD_CIPHER_AES_128, key_bytes, sizeof(key_bytes));
    if (st != AEAD_OK) {
        std::fprintf(stderr, "key_init: %s\n", aead::status_str(st));
        return 1;
    }

    aead::aead_cipher gcm = aead::aead_cipher::of(key, AEAD_MODE_GCM, 16);

    st = gcm.seal(nonce, sizeof(nonce), aad, sizeof(aad), plaintext,
                  sizeof(plaintext), ciphertext, sizeof(ciphertext), tag,
                  sizeof(tag));
    if (st != AEAD_OK) {
        std::fprintf(stderr, "seal: %s\n", aead::status_str(st));
        return 1;
    }

    st = gcm.open(nonce, sizeof(nonce), aad, sizeof(aad), ciphertext,
                  sizeof(ciphertext), recovered, sizeof(recovered), tag,
                  sizeof(tag));
    if (st != AEAD_OK) {
        std::fprintf(stderr, "open: %s\n", aead::status_str(st));
        return 1;
    }

    if (std::memcmp(recovered, plaintext, sizeof(plaintext)) != 0) {
        std::fputs("round trip mismatch\n", stderr);
        return 1;
    }

    std::printf("ok: %zu bytes\n", sizeof(plaintext));
    return 0; /* aead::key zeroises itself here */
}
