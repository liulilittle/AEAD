#include <aead/aead.hpp>

#include <cstdint>
#include <cstdio>
#include <cstring>

int main()
{
    std::uint8_t material[16];
    aead_status st = AEAD_OK;

    std::memset(material, 0x11, sizeof(material));

    /* The C++ wrapper is a factory-based RAII layer, not a constructor API. */
    aead::key k = aead::make_key(AEAD_CIPHER_AES_128, material,
                                 sizeof(material), &st);
    if (st != AEAD_OK) {
        std::printf("make_key failed: %d\n", (int)st);
        return 1;
    }
    std::printf("cxx consumer ok, version %s, rounds %u\n",
                aead_version_string(), aead_key_rounds(k.get()));
    return 0;
}
