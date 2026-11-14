/*
 * snippet_cpp_streaming.cpp -- fragmented AEAD through the C++ facade.
 *
 * Uses aead::aead_stream, which dispatches on the mode at run time and still
 * costs only AEAD_ANY_STREAM_BYTES (576 bytes).
 */
#include <aead/aead.hpp>

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>

int main()
{
    std::uint8_t key_bytes[32];
    std::uint8_t nonce[12];
    std::uint8_t aad[24];
    std::memset(key_bytes, 0x11, sizeof(key_bytes));
    std::memset(nonce, 0x22, sizeof(nonce));
    std::memset(aad, 0x33, sizeof(aad));

    std::vector<std::uint8_t> plaintext(1000);
    for (std::size_t i = 0; i < plaintext.size(); i++) {
        plaintext[i] = static_cast<std::uint8_t>(i * 7u);
    }

    aead::key key;
    aead_status st =
        aead::key_init(key, AEAD_CIPHER_AES_256, key_bytes, sizeof(key_bytes));
    if (st != AEAD_OK) {
        return 1;
    }

    aead::aead_cipher cipher = aead::aead_cipher::of(key, AEAD_MODE_OCB, 16);

    /* ---- encrypt ---- */
    aead::aead_stream enc;
    st = cipher.init_stream(enc, nonce, sizeof(nonce), sizeof(aad), true,
                            plaintext.size(), true);
    if (st != AEAD_OK) {
        return 1;
    }
    if (enc.aad(aad, sizeof(aad)) != AEAD_OK) {
        return 1;
    }

    std::vector<std::uint8_t> ciphertext;
    std::vector<std::uint8_t> scratch(128);
    for (std::size_t off = 0; off < plaintext.size();) {
        std::size_t n = plaintext.size() - off < 41 ? plaintext.size() - off
                                                    : 41;
        std::size_t produced = 0;
        st = enc.update(plaintext.data() + off, n, scratch.data(),
                        scratch.size(), &produced);
        if (st != AEAD_OK) {
            return 1;
        }
        ciphertext.insert(ciphertext.end(), scratch.data(),
                          scratch.data() + produced);
        off += n;
    }
    std::uint8_t tag[16];
    std::size_t produced = 0;
    st = enc.final_encrypt(scratch.data(), scratch.size(), &produced, tag,
                           sizeof(tag));
    if (st != AEAD_OK) {
        return 1;
    }
    ciphertext.insert(ciphertext.end(), scratch.data(),
                      scratch.data() + produced);

    /* ---- decrypt ---- */
    aead::aead_stream dec;
    st = cipher.init_stream_decrypt(dec, nonce, sizeof(nonce), sizeof(aad),
                                    true, ciphertext.size(), true);
    if (st != AEAD_OK) {
        return 1;
    }
    if (dec.aad(aad, sizeof(aad)) != AEAD_OK) {
        return 1;
    }

    std::vector<std::uint8_t> recovered;
    for (std::size_t off = 0; off < ciphertext.size();) {
        std::size_t n = ciphertext.size() - off < 41 ? ciphertext.size() - off
                                                     : 41;
        std::size_t got = 0;
        st = dec.update(ciphertext.data() + off, n, scratch.data(),
                        scratch.size(), &got);
        if (st != AEAD_OK) {
            return 1;
        }
        recovered.insert(recovered.end(), scratch.data(), scratch.data() + got);
        off += n;
    }
    produced = 0;
    st = dec.final_decrypt(scratch.data(), scratch.size(), &produced, tag,
                           sizeof(tag));
    if (st != AEAD_OK) {
        /* Everything above was tentative; throw it away. */
        std::fprintf(stderr, "auth failed: %s\n", aead::status_str(st));
        return 1;
    }
    recovered.insert(recovered.end(), scratch.data(),
                     scratch.data() + produced);

    if (recovered != plaintext) {
        std::fputs("round trip mismatch\n", stderr);
        return 1;
    }
    std::printf("OCB streamed %zu bytes\n", recovered.size());
    return 0;
}
