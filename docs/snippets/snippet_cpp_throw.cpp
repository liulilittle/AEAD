/*
 * snippet_cpp_throw.cpp -- the optional exception mode.
 *
 * Define AEAD_CPP_THROW before including <aead/aead.hpp> and every failing
 * call throws aead::error.  The class carries the exact aead_status in
 * code(), so an authentication failure stays distinguishable from a
 * programming error.
 *
 * In a -fno-exceptions translation unit the macro is ignored and every call
 * returns aead_status instead.
 */
#define AEAD_CPP_THROW 1
#include <aead/aead.hpp>

#include <cstdio>
#include <cstdint>
#include <cstring>

int main()
{
    std::uint8_t key_bytes[16];
    std::uint8_t nonce[12];
    std::uint8_t plaintext[32];
    std::uint8_t ciphertext[32];
    std::uint8_t tag[16];

    std::memset(key_bytes, 0x11, sizeof(key_bytes));
    std::memset(nonce, 0x22, sizeof(nonce));
    std::memset(plaintext, 0x44, sizeof(plaintext));

    try {
        aead::key key;
        aead::key_init(key, AEAD_CIPHER_AES_128, key_bytes, sizeof(key_bytes));

        aead::aead_cipher gcm = aead::aead_cipher::of(key, AEAD_MODE_GCM, 16);
        gcm.seal(nonce, sizeof(nonce), nullptr, 0, plaintext,
                 sizeof(plaintext), ciphertext, sizeof(ciphertext), tag,
                 sizeof(tag));

        /* Tamper: this must throw with AEAD_ERR_AUTH_FAILED. */
        tag[0] ^= 0x01u;
        std::uint8_t recovered[32];
        gcm.open(nonce, sizeof(nonce), nullptr, 0, ciphertext,
                 sizeof(ciphertext), recovered, sizeof(recovered), tag,
                 sizeof(tag));
        std::puts("unreachable: tampered tag accepted");
        return 1;
    } catch (const aead::error &e) {
        std::printf("caught: %s (code %d)\n", e.what(), (int)e.code());
        if (e.code() != AEAD_ERR_AUTH_FAILED) {
            return 1;
        }
    }

    /* A programming error is a different code on the same exception type. */
    try {
        aead::key bad;
        std::uint8_t short_key[8] = { 0 };
        aead::key_init(bad, AEAD_CIPHER_AES_256, short_key, sizeof(short_key));
        std::puts("unreachable: short key accepted");
        return 1;
    } catch (const aead::error &e) {
        std::printf("caught: %s (code %d)\n", e.what(), (int)e.code());
        if (e.code() != AEAD_ERR_KEY_LEN) {
            return 1;
        }
    }

    /* error derives from std::runtime_error, so a generic handler works. */
    try {
        aead::hash h;
        h.init(AEAD_DIGEST_NONE);
        return 1;
    } catch (const std::runtime_error &e) {
        std::printf("generic handler: %s\n", e.what());
    }
    return 0;
}
