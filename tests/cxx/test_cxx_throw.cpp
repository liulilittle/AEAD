/*
 * test_cxx_throw.cpp -- AEAD_CPP_THROW behaviour.
 *
 * Compiled with -DAEAD_CPP_THROW in its own translation unit so the throwing
 * path is exercised for real.  Every check asserts the exact aead_status, not
 * merely "something was thrown": a wrapper that throws the wrong code turns an
 * authentication failure into an indistinguishable "internal error".
 */
#include "runner.h"

#define AEAD_CPP_THROW 1
#include <aead/aead.hpp>

#include <cstring>
#include <vector>

namespace {

void fill_pattern(uint8_t *p, std::size_t n, uint8_t seed)
{
    for (std::size_t i = 0; i < n; i++) {
        p[i] = static_cast<uint8_t>(seed + i * 7u + (i >> 3));
    }
}

} /* namespace */

/* A failing key_init must throw with the exact code. */
AEAD_TEST(cxx_throw_key_init)
{
    uint8_t too_short[8] = { 0 };
    aead::key k;
    bool threw = false;
    aead_status caught = AEAD_OK;

    try {
        (void)aead::key_init(k, AEAD_CIPHER_AES_256, too_short,
                             sizeof(too_short));
    } catch (const aead::error &e) {
        threw = true;
        caught = e.code();
    }
    AEAD_CHECK(threw);
    AEAD_CHECK(caught == AEAD_ERR_KEY_LEN);

    /* The message is the stable English status string. */
    aead::key k2;
    try {
        (void)aead::key_init(k2, AEAD_CIPHER_AES_256, too_short,
                             sizeof(too_short));
    } catch (const aead::error &e) {
        AEAD_CHECK(std::strcmp(e.what(),
                              aead_status_str(AEAD_ERR_KEY_LEN)) == 0);
    }

    /* error is a std::runtime_error, so a generic handler catches it. */
    bool generic = false;
    try {
        (void)aead::key_init(k2, AEAD_CIPHER_AES_256, too_short,
                             sizeof(too_short));
    } catch (const std::runtime_error &) {
        generic = true;
    }
    AEAD_CHECK(generic);
}

/* A tampered tag must throw AEAD_ERR_AUTH_FAILED, not a generic error. */
AEAD_TEST(cxx_throw_auth_failed)
{
    uint8_t keybuf[16];
    fill_pattern(keybuf, sizeof(keybuf), 0x11);
    aead::key k;
    AEAD_CHECK(aead::key_init(k, AEAD_CIPHER_AES_128, keybuf, 16) == AEAD_OK);
    aead::aead_cipher c = aead::aead_cipher::of(k, AEAD_MODE_GCM, 16);

    std::vector<uint8_t> pt(128), nonce(12), ct(128), back(128), tag(16);
    fill_pattern(pt.data(), pt.size(), 0x5a);
    fill_pattern(nonce.data(), nonce.size(), 0x33);

    AEAD_CHECK(c.seal(nonce.data(), nonce.size(), nullptr, 0, pt.data(),
                      pt.size(), ct.data(), ct.size(), tag.data(),
                      tag.size()) == AEAD_OK);

    tag[0] ^= 1u;
    bool threw = false;
    aead_status caught = AEAD_OK;
    try {
        (void)c.open(nonce.data(), nonce.size(), nullptr, 0, ct.data(),
                     ct.size(), back.data(), back.size(), tag.data(),
                     tag.size());
    } catch (const aead::error &e) {
        threw = true;
        caught = e.code();
    }
    AEAD_CHECK(threw);
    AEAD_CHECK(caught == AEAD_ERR_AUTH_FAILED);
}

/* Wrapper-level argument checks throw too. */
AEAD_TEST(cxx_throw_wrapper_checks)
{
    uint8_t keybuf[16];
    fill_pattern(keybuf, sizeof(keybuf), 0x21);
    aead::key k;
    AEAD_CHECK(aead::key_init(k, AEAD_CIPHER_AES_128, keybuf, 16) == AEAD_OK);
    aead::aead_cipher c = aead::aead_cipher::of(k, AEAD_MODE_GCM, 16);

    uint8_t nonce[12] = { 0 };
    uint8_t pt[16] = { 0 };
    uint8_t out[16];
    uint8_t tag[16];

    bool threw = false;
    aead_status caught = AEAD_OK;
    try {
        (void)c.open(nonce, sizeof(nonce), nullptr, 0, pt, sizeof(pt), out,
                     sizeof(out), tag, 8);
    } catch (const aead::error &e) {
        threw = true;
        caught = e.code();
    }
    AEAD_CHECK(threw);
    AEAD_CHECK(caught == AEAD_ERR_TAG_LEN);
}

/* The success path returns AEAD_OK and throws nothing. */
AEAD_TEST(cxx_throw_success_path)
{
    uint8_t keybuf[32];
    fill_pattern(keybuf, sizeof(keybuf), 0x41);
    aead::key k;
    AEAD_CHECK(aead::key_init(k, AEAD_CIPHER_AES_256, keybuf, 32) == AEAD_OK);

    aead::hash h;
    AEAD_CHECK(h.init(AEAD_DIGEST_SHA256) == AEAD_OK);
    AEAD_CHECK(h.update(keybuf, sizeof(keybuf)) == AEAD_OK);
    uint8_t out[32];
    std::size_t n = 0;
    AEAD_CHECK(h.final(out, sizeof(out), &n) == AEAD_OK);
    AEAD_CHECK_EQ_U64(n, 32);
}
