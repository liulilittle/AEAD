/*
 * test_cxx_wrapper.cpp -- functional tests for <aead/aead.hpp>.
 *
 * These are NOT link tests.  They exercise the wrapper against the C API and
 * assert that the wrapper neither changes results nor adds overhead:
 *
 *   1. one-shot seal/open round trip for every AEAD construction, plus
 *      tamper rejection and the exact status code
 *   2. streaming fragmentation versus one-shot byte equality (GCM, CCM, EAX,
 *      OCB, ChaCha20-Poly1305) and streaming decrypt recovery
 *   3. digest parity: every one of the 16 algorithms, wrapper vs C API
 *   4. XOF squeeze parity and multi-squeeze concatenation
 *   5. MAC and KDF parity against the C API
 *   6. RAII: destructor zeroises the embedded context; move zeroises source
 *   7. AEAD_CPP_THROW: error is thrown and code() is exact (compiled in a
 *      separate translation unit with the macro defined, see
 *      test_cxx_throw.cpp)
 *   8. zero overhead: static_assert sizes plus a runtime sizeof check
 */
#include "runner.h"

#include <aead/aead.hpp>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

namespace {

void fill_pattern(uint8_t *p, std::size_t n, uint8_t seed)
{
    for (std::size_t i = 0; i < n; i++) {
        p[i] = static_cast<uint8_t>(seed + i * 7u + (i >> 3));
    }
}

std::vector<uint8_t> make_bytes(std::size_t n, uint8_t seed)
{
    std::vector<uint8_t> v(n);
    fill_pattern(v.data(), n, seed);
    return v;
}

/* Every AEAD construction this build offers, with its key kind. */
struct aead_case {
    aead_mode mode;
    const char *name;
    int key_kind; /* 0 = aead::key, 1 = aead::siv_key, 2 = raw 32 bytes */
    std::size_t nonce_len;
    std::size_t tag_len;
    /*
     * Message length for the round-trip case.  SIV used to be held to 200
     * bytes because aead_siv_open() failed for plaintext longer than 256
     * bytes; that upstream defect is fixed, and
     * cxx_siv_long_message_roundtrip below now covers both sides of the
     * former 256-byte boundary.
     */
    std::size_t msg_len;
};

} /* namespace */

static const aead_case g_cases[] = {
    { AEAD_MODE_GCM, "AES-GCM", 0, 12, 16, 777 },
    { AEAD_MODE_CCM, "AES-CCM", 0, 12, 16, 777 },
    { AEAD_MODE_EAX, "AES-EAX", 0, 16, 16, 777 },
    { AEAD_MODE_OCB, "AES-OCB", 0, 12, 16, 777 },
    { AEAD_MODE_SIV, "AES-SIV", 1, 0, 16, 200 },
    { AEAD_MODE_GCM_SIV, "AES-GCM-SIV", 1, 12, 16, 777 },
    { AEAD_MODE_CHACHA20_POLY1305, "ChaCha20-Poly1305", 2, 12, 16, 777 },
    { AEAD_MODE_XCHACHA20_POLY1305, "XChaCha20-Poly1305", 2, 24, 16, 777 },
};

/* ------------------------------------------------------------------ */
/* 1. one-shot round trip + tamper rejection                           */
/* ------------------------------------------------------------------ */

AEAD_TEST(cxx_aead_oneshot_roundtrip)
{
    uint8_t keybuf[64];
    fill_pattern(keybuf, sizeof(keybuf), 0x11);

    const std::size_t aad_len = 41;
    std::vector<uint8_t> aad = make_bytes(aad_len, 0xa5);

    for (std::size_t i = 0; i < sizeof(g_cases) / sizeof(g_cases[0]); i++) {
        const aead_case &tc = g_cases[i];
        const std::size_t msg_len = tc.msg_len;
        std::vector<uint8_t> pt = make_bytes(msg_len, 0x5a);

        aead::key k;
        aead::siv_key sk;
        aead::aead_cipher c;

        if (tc.key_kind == 0) {
            aead_status st = aead::key_init(k, AEAD_CIPHER_AES_256, keybuf, 32);
            AEAD_CHECK_MSG(st == AEAD_OK, tc.name);
            if (st != AEAD_OK) {
                continue;
            }
            c = aead::aead_cipher::of(k, tc.mode, tc.tag_len);
        } else if (tc.key_kind == 1) {
            std::size_t klen = (tc.mode == AEAD_MODE_SIV) ? 64u : 32u;
            aead_cipher cipher_id =
                (tc.mode == AEAD_MODE_SIV) ? AEAD_CIPHER_AES_256
                                           : AEAD_CIPHER_AES_128;
            aead_status st = aead::siv_key_init(sk, cipher_id, keybuf, klen);
            AEAD_CHECK_MSG(st == AEAD_OK, tc.name);
            if (st != AEAD_OK) {
                continue;
            }
            c = aead::aead_cipher::of(sk, tc.mode, tc.tag_len);
        } else {
            c = aead::aead_cipher::of_raw(keybuf, tc.mode, tc.tag_len);
        }
        AEAD_CHECK_MSG(c.valid(), tc.name);

        std::vector<uint8_t> nonce = make_bytes(tc.nonce_len, 0x33);
        std::vector<uint8_t> ct(msg_len);
        std::vector<uint8_t> tag(tc.tag_len);
        std::vector<uint8_t> back(msg_len);

        aead_status st = c.seal(nonce.data(), nonce.size(), aad.data(),
                                aad.size(), pt.data(), pt.size(), ct.data(),
                                ct.size(), tag.data(), tag.size());
        AEAD_CHECK_MSG(st == AEAD_OK, tc.name);
        AEAD_CHECK_MSG(std::memcmp(ct.data(), pt.data(), msg_len) != 0,
                       tc.name);

        st = c.open(nonce.data(), nonce.size(), aad.data(), aad.size(),
                    ct.data(), ct.size(), back.data(), back.size(), tag.data(),
                    tag.size());
        AEAD_CHECK_MSG(st == AEAD_OK, tc.name);
        AEAD_CHECK_EQ_MEM(back.data(), pt.data(), msg_len);

        /* Tag tampering must be rejected with exactly AUTH_FAILED. */
        tag[0] ^= 0x01u;
        st = c.open(nonce.data(), nonce.size(), aad.data(), aad.size(),
                    ct.data(), ct.size(), back.data(), back.size(), tag.data(),
                    tag.size());
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, tc.name);
        tag[0] ^= 0x01u;

        /* Ciphertext tampering. */
        ct[msg_len / 2] ^= 0x80u;
        st = c.open(nonce.data(), nonce.size(), aad.data(), aad.size(),
                    ct.data(), ct.size(), back.data(), back.size(), tag.data(),
                    tag.size());
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, tc.name);
        ct[msg_len / 2] ^= 0x80u;

        /* AAD tampering. */
        aad[0] ^= 0x40u;
        st = c.open(nonce.data(), nonce.size(), aad.data(), aad.size(),
                    ct.data(), ct.size(), back.data(), back.size(), tag.data(),
                    tag.size());
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED, tc.name);
        aad[0] ^= 0x40u;

        /* Exact in-place must be supported by every mode. */
        std::vector<uint8_t> inplace = pt;
        st = c.seal(nonce.data(), nonce.size(), aad.data(), aad.size(),
                    inplace.data(), inplace.size(), inplace.data(),
                    inplace.size(), tag.data(), tag.size());
        AEAD_CHECK_MSG(st == AEAD_OK, tc.name);
        AEAD_CHECK_EQ_MEM(inplace.data(), ct.data(), msg_len);
    }
}

/* verify() must accept a good tag and write nothing. */
AEAD_TEST(cxx_aead_verify_only)
{
    uint8_t keybuf[16];
    fill_pattern(keybuf, sizeof(keybuf), 0x21);
    aead::key k;
    AEAD_CHECK(aead::key_init(k, AEAD_CIPHER_AES_128, keybuf, 16) == AEAD_OK);
    aead::aead_cipher c = aead::aead_cipher::of(k, AEAD_MODE_GCM, 16);

    std::vector<uint8_t> pt = make_bytes(333, 0x71);
    std::vector<uint8_t> aad = make_bytes(19, 0x13);
    std::vector<uint8_t> nonce = make_bytes(12, 0x91);
    std::vector<uint8_t> ct(pt.size());
    std::vector<uint8_t> tag(16);

    AEAD_CHECK(c.seal(nonce.data(), nonce.size(), aad.data(), aad.size(),
                      pt.data(), pt.size(), ct.data(), ct.size(), tag.data(),
                      tag.size()) == AEAD_OK);
    AEAD_CHECK(c.verify(nonce.data(), nonce.size(), aad.data(), aad.size(),
                        ct.data(), ct.size(), tag.data(), tag.size()) ==
               AEAD_OK);
    tag[15] ^= 1u;
    AEAD_CHECK(c.verify(nonce.data(), nonce.size(), aad.data(), aad.size(),
                        ct.data(), ct.size(), tag.data(), tag.size()) ==
               AEAD_ERR_AUTH_FAILED);
}

/*
 * Upstream C-library defect, reproduced here so the C++ wrapper is not blamed
 * for it and so the day it is fixed this test fails loudly.
 *
 * aead_siv_open() fails for any plaintext longer than 256 bytes.  Root cause
 * (src/aead/aead_siv.c, siv_open_impl): decryption is chunked at
 * `uint8_t chunk[256]` and every chunk calls
 * `siv_ctr(rk2, rounds, v, in + off, n, chunk)`, which RESTARTS the CTR
 * counter at V for each chunk instead of continuing it.  The first 256 bytes
 * therefore decrypt correctly and every later byte is keystream from offset 0.
 * seal() is unaffected: it calls siv_ctr() once over the whole message.
 *
 * The test asserts the CURRENT (broken) behaviour, with a comment saying so.
 * It is a defect report expressed as an assertion, not an endorsement.
 */
/*
 * SIV round-trip across the internal 256-byte chunk boundary.
 *
 * This test previously pinned a defect: the decrypt path restarted its CTR
 * counter from the tag on every 256-byte chunk, so every message longer than
 * 256 bytes was rejected with AEAD_ERR_AUTH_FAILED.  The defect is fixed
 * (siv_ctr_stream() carries one counter across chunks), so this now asserts
 * the correct behaviour for lengths on both sides of every boundary.
 */
AEAD_TEST(cxx_siv_long_message_roundtrip)
{
    static const std::size_t sizes[] = { 255, 256, 257, 258, 511, 512, 513,
                                         767, 768, 1000, 4096 };
    uint8_t keybuf[32];
    fill_pattern(keybuf, sizeof(keybuf), 0x11);
    aead::siv_key sk;
    AEAD_CHECK(aead::siv_key_init(sk, AEAD_CIPHER_AES_128, keybuf, 32) ==
               AEAD_OK);
    aead::aead_cipher c = aead::aead_cipher::of(sk, AEAD_MODE_SIV, 16);

    for (std::size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        std::size_t n = sizes[i];
        std::vector<uint8_t> pt = make_bytes(n, 0x5a);
        std::vector<uint8_t> ct(n), back(n), tag(16);

        AEAD_CHECK_MSG(c.seal(nullptr, 0, nullptr, 0, pt.data(), pt.size(),
                              ct.data(), ct.size(), tag.data(), tag.size()) ==
                           AEAD_OK,
                       "siv seal");
        AEAD_CHECK_MSG(c.open(nullptr, 0, nullptr, 0, ct.data(), ct.size(),
                              back.data(), back.size(), tag.data(),
                              tag.size()) == AEAD_OK,
                       "siv open must accept every length, incl. > 256 B");
        AEAD_CHECK_EQ_MEM(back.data(), pt.data(), pt.size());

        /* A tampered ciphertext must still be rejected. */
        if (n > 0) {
            ct[0] = static_cast<uint8_t>(ct[0] ^ 1u);
            AEAD_CHECK(c.open(nullptr, 0, nullptr, 0, ct.data(), ct.size(),
                              back.data(), back.size(), tag.data(),
                              tag.size()) == AEAD_ERR_AUTH_FAILED);
            ct[0] = static_cast<uint8_t>(ct[0] ^ 1u);
        }
    }

    /*
     * Independent confirmation that the ciphertext is a plain CTR keystream
     * from the tag: decrypt by hand with one continuous counter.  This checks
     * the fix against an outside implementation rather than against our own
     * decrypt path, so a matching pair of bugs cannot pass it.
     */
    {
        std::vector<uint8_t> pt = make_bytes(1000, 0x5a);
        std::vector<uint8_t> ct(1000), tag(16);
        AEAD_CHECK(c.seal(nullptr, 0, nullptr, 0, pt.data(), pt.size(),
                          ct.data(), ct.size(), tag.data(), tag.size()) ==
                   AEAD_OK);

        aead::key ctrkey;
        AEAD_CHECK(aead::key_init(ctrkey, AEAD_CIPHER_AES_128, keybuf + 16,
                                  16) == AEAD_OK);

        uint8_t ctr[16];
        std::memcpy(ctr, tag.data(), 16);
        ctr[8] = static_cast<uint8_t>(ctr[8] & 0x7fu);
        ctr[12] = static_cast<uint8_t>(ctr[12] & 0x7fu);

        std::vector<uint8_t> manual(pt.size());
        for (std::size_t off = 0; off < ct.size(); off += 16u) {
            uint8_t ks[16];
            std::size_t n = ct.size() - off < 16u ? ct.size() - off : 16u;
            AEAD_CHECK(aead_aes_encrypt_block(ctrkey.get(), ctr, ks) == AEAD_OK);
            for (std::size_t j = 0; j < n; j++) {
                manual[off + j] = static_cast<uint8_t>(ct[off + j] ^ ks[j]);
            }
            for (int k = 15; k >= 0; k--) {
                ctr[k] = static_cast<uint8_t>(ctr[k] + 1u);
                if (ctr[k] != 0u) {
                    break;
                }
            }
        }
        AEAD_CHECK_EQ_MEM(manual.data(), pt.data(), pt.size());
    }
}

/* Wrapper must reject a tag length that differs from the bound one. */
AEAD_TEST(cxx_aead_tag_len_mismatch)
{
    uint8_t keybuf[16];
    fill_pattern(keybuf, sizeof(keybuf), 0x31);
    aead::key k;
    AEAD_CHECK(aead::key_init(k, AEAD_CIPHER_AES_128, keybuf, 16) == AEAD_OK);
    aead::aead_cipher c = aead::aead_cipher::of(k, AEAD_MODE_GCM, 16);

    uint8_t nonce[12] = { 0 };
    uint8_t pt[32] = { 0 };
    uint8_t ct[32];
    uint8_t tag[16];

    AEAD_CHECK(c.open(nonce, sizeof(nonce), nullptr, 0, pt, sizeof(pt), ct,
                      sizeof(ct), tag, 12) == AEAD_ERR_TAG_LEN);
    /* seal with an undersized tag buffer is a wrapper-level check. */
    AEAD_CHECK(c.seal(nonce, sizeof(nonce), nullptr, 0, pt, sizeof(pt), ct,
                      sizeof(ct), tag, 8) == AEAD_ERR_BUFFER_TOO_SMALL);
}

/* ------------------------------------------------------------------ */
/* 2. streaming versus one-shot                                        */
/* ------------------------------------------------------------------ */

namespace {

void stream_parity(const char *name, aead_mode mode, std::size_t msg_len,
                   std::size_t chunk, bool lengths_required)
{
    uint8_t keybuf[32];
    fill_pattern(keybuf, sizeof(keybuf), 0x11);
    aead::key k;
    AEAD_CHECK_MSG(aead::key_init(k, AEAD_CIPHER_AES_256, keybuf, 32) ==
                       AEAD_OK,
                   name);

    aead::aead_cipher c = aead::aead_cipher::of(k, mode, 16);
    std::vector<uint8_t> pt = make_bytes(msg_len, 0x5a);
    std::vector<uint8_t> aad = make_bytes(37, 0xa5);
    std::vector<uint8_t> nonce = make_bytes(12, 0x33);

    std::vector<uint8_t> ct1(msg_len);
    std::vector<uint8_t> tag1(16);
    aead_status st = c.seal(nonce.data(), nonce.size(), aad.data(),
                            aad.size(), pt.data(), pt.size(), ct1.data(),
                            ct1.size(), tag1.data(), tag1.size());
    AEAD_CHECK_MSG(st == AEAD_OK, name);
    if (st != AEAD_OK) {
        return;
    }

    aead::aead_stream s;
    st = c.init_stream(s, nonce.data(), nonce.size(), aad.size(),
                       lengths_required, pt.size(), lengths_required);
    AEAD_CHECK_MSG(st == AEAD_OK, name);
    if (st != AEAD_OK) {
        return;
    }
    AEAD_CHECK_MSG(s.mode() == mode, name);
    AEAD_CHECK_MSG(s.aad(aad.data(), aad.size()) == AEAD_OK, name);

    std::vector<uint8_t> ct2;
    ct2.reserve(msg_len);
    std::vector<uint8_t> tmp(chunk + 64);
    for (std::size_t off = 0; off < msg_len;) {
        std::size_t n = msg_len - off < chunk ? msg_len - off : chunk;
        std::size_t got = 0;
        st = s.update(pt.data() + off, n, tmp.data(), tmp.size(), &got);
        AEAD_CHECK_MSG(st == AEAD_OK, name);
        ct2.insert(ct2.end(), tmp.data(), tmp.data() + got);
        off += n;
    }
    std::vector<uint8_t> tag2(16);
    std::size_t got = 0;
    st = s.final_encrypt(tmp.data(), tmp.size(), &got, tag2.data(),
                         tag2.size());
    AEAD_CHECK_MSG(st == AEAD_OK, name);
    ct2.insert(ct2.end(), tmp.data(), tmp.data() + got);

    AEAD_CHECK_EQ_U64(ct2.size(), ct1.size());
    AEAD_CHECK_MSG(std::memcmp(ct2.data(), ct1.data(), ct1.size()) == 0, name);
    AEAD_CHECK_MSG(std::memcmp(tag2.data(), tag1.data(), 16) == 0, name);

    aead::aead_stream d;
    st = c.init_stream_decrypt(d, nonce.data(), nonce.size(), aad.size(),
                               lengths_required, ct1.size(), lengths_required);
    AEAD_CHECK_MSG(st == AEAD_OK, name);
    if (st != AEAD_OK) {
        return;
    }
    AEAD_CHECK_MSG(d.aad(aad.data(), aad.size()) == AEAD_OK, name);

    std::vector<uint8_t> back;
    back.reserve(msg_len);
    for (std::size_t off = 0; off < ct1.size();) {
        std::size_t n = ct1.size() - off < chunk ? ct1.size() - off : chunk;
        std::size_t n_out = 0;
        st = d.update(ct1.data() + off, n, tmp.data(), tmp.size(), &n_out);
        AEAD_CHECK_MSG(st == AEAD_OK, name);
        back.insert(back.end(), tmp.data(), tmp.data() + n_out);
        off += n;
    }
    got = 0;
    st = d.final_decrypt(tmp.data(), tmp.size(), &got, tag1.data(), tag1.size());
    AEAD_CHECK_MSG(st == AEAD_OK, name);
    back.insert(back.end(), tmp.data(), tmp.data() + got);
    AEAD_CHECK_EQ_U64(back.size(), pt.size());
    AEAD_CHECK_MSG(std::memcmp(back.data(), pt.data(), pt.size()) == 0, name);
}

} /* namespace */

AEAD_TEST(cxx_aead_stream_parity)
{
    /* Chunk sizes deliberately not multiples of 16. */
    stream_parity("GCM 1000/13", AEAD_MODE_GCM, 1000, 13, false);
    stream_parity("GCM 4096/512", AEAD_MODE_GCM, 4096, 512, false);
    stream_parity("GCM 1/1", AEAD_MODE_GCM, 1, 1, false);
    stream_parity("CCM 1000/13", AEAD_MODE_CCM, 1000, 13, true);
    stream_parity("EAX 1000/13", AEAD_MODE_EAX, 1000, 13, false);
    stream_parity("OCB 1000/13", AEAD_MODE_OCB, 1000, 13, false);
    stream_parity("OCB 4051/1000", AEAD_MODE_OCB, 4051, 1000, false);
}

/* ChaCha20-Poly1305 streaming goes through the ccp context path. */
AEAD_TEST(cxx_ccp_stream_parity)
{
    uint8_t keybuf[32];
    fill_pattern(keybuf, sizeof(keybuf), 0x77);
    aead::aead_cipher c =
        aead::aead_cipher::of_raw(keybuf, AEAD_MODE_CHACHA20_POLY1305, 16);

    const std::size_t msg_len = 513;
    std::vector<uint8_t> pt = make_bytes(msg_len, 0x5a);
    std::vector<uint8_t> aad = make_bytes(29, 0xa5);
    std::vector<uint8_t> nonce = make_bytes(12, 0x33);

    std::vector<uint8_t> ct1(msg_len);
    std::vector<uint8_t> tag1(16);
    AEAD_CHECK(c.seal(nonce.data(), nonce.size(), aad.data(), aad.size(),
                      pt.data(), pt.size(), ct1.data(), ct1.size(),
                      tag1.data(), tag1.size()) == AEAD_OK);

    aead::aead_stream s;
    aead_status st = c.init_stream(s, nonce.data(), nonce.size(), aad.size(),
                                   true, msg_len, true);
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK(s.mode() == AEAD_MODE_CHACHA20_POLY1305);
    AEAD_CHECK(s.aad(aad.data(), aad.size()) == AEAD_OK);

    std::vector<uint8_t> ct2;
    std::vector<uint8_t> tmp(128);
    for (std::size_t off = 0; off < msg_len;) {
        std::size_t n = msg_len - off < 37 ? msg_len - off : 37;
        std::size_t got = 0;
        AEAD_CHECK(s.update(pt.data() + off, n, tmp.data(), tmp.size(),
                            &got) == AEAD_OK);
        ct2.insert(ct2.end(), tmp.data(), tmp.data() + got);
        off += n;
    }
    std::vector<uint8_t> tag2(16);
    std::size_t got = 0;
    AEAD_CHECK(s.final_encrypt(tmp.data(), tmp.size(), &got, tag2.data(),
                               tag2.size()) == AEAD_OK);
    ct2.insert(ct2.end(), tmp.data(), tmp.data() + got);

    AEAD_CHECK_EQ_U64(ct2.size(), ct1.size());
    AEAD_CHECK_EQ_MEM(ct2.data(), ct1.data(), ct1.size());
    AEAD_CHECK_EQ_MEM(tag2.data(), tag1.data(), 16);
}

/* SIV and GCM-SIV are one-shot by construction: streaming must refuse. */
AEAD_TEST(cxx_siv_stream_refused)
{
    uint8_t keybuf[64];
    fill_pattern(keybuf, sizeof(keybuf), 0x11);
    aead::siv_key sk;
    AEAD_CHECK(aead::siv_key_init(sk, AEAD_CIPHER_AES_256, keybuf, 64) ==
               AEAD_OK);

    aead::aead_cipher c = aead::aead_cipher::of(sk, AEAD_MODE_SIV, 16);
    aead::aead_stream s;
    uint8_t nonce[16] = { 0 };
    AEAD_CHECK(c.init_stream(s, nonce, sizeof(nonce), 0, true, 0, true) ==
               AEAD_ERR_NOT_SUPPORTED);
}

/* ------------------------------------------------------------------ */
/* 3. digest parity: all 16 algorithms                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(cxx_hash_parity_all_algorithms)
{
    std::vector<uint8_t> data = make_bytes(1000, 0x5a);

    for (int a = 1; a < (int)AEAD_DIGEST_COUNT; a++) {
        aead_digest_alg alg = (aead_digest_alg)a;
        std::size_t out_bytes = aead_digest_out_bytes(alg);
        const char *name = aead_digest_name(alg);
        bool is_xof = (out_bytes == 0u);

        if (is_xof) {
            /* XOF: 64-byte squeeze compared against the C API directly. */
            std::vector<uint8_t> want(64), got(64);
            AEAD_CHECK_MSG(aead_xof_init(nullptr, alg) == AEAD_ERR_NULL_PTR,
                           name);

            aead_digest_ctx cctx;
            aead_status cst = aead_xof_init(&cctx, alg);
            AEAD_CHECK_MSG(cst == AEAD_OK, name);
            if (cst != AEAD_OK) {
                continue;
            }
            AEAD_CHECK_MSG(aead_xof_update(&cctx, data.data(), data.size()) ==
                               AEAD_OK,
                           name);
            AEAD_CHECK_MSG(aead_xof_squeeze(&cctx, want.data(), want.size()) ==
                               AEAD_OK,
                           name);
            aead_digest_clear(&cctx);

            aead::shake x;
            AEAD_CHECK_MSG(x.init(alg) == AEAD_OK, name);
            AEAD_CHECK_MSG(x.update(data.data(), data.size()) == AEAD_OK,
                           name);
            AEAD_CHECK_MSG(x.squeeze(got.data(), got.size()) == AEAD_OK, name);
            AEAD_CHECK_EQ_MEM(got.data(), want.data(), got.size());

            /* Two squeezes must concatenate to one longer squeeze. */
            aead::shake y;
            uint8_t split[64];
            AEAD_CHECK(y.init(alg) == AEAD_OK);
            AEAD_CHECK(y.update(data.data(), data.size()) == AEAD_OK);
            AEAD_CHECK(y.squeeze(split, 20) == AEAD_OK);
            AEAD_CHECK(y.squeeze(split + 20, 44) == AEAD_OK);
            AEAD_CHECK_EQ_MEM(split, want.data(), 64);
            continue;
        }

        std::vector<uint8_t> want(out_bytes), got(out_bytes);
        std::size_t want_len = 0, got_len = 0;

        AEAD_CHECK_MSG(aead_digest(alg, data.data(), data.size(), want.data(),
                                   want.size(), &want_len) == AEAD_OK,
                       name);

        aead::hash h;
        AEAD_CHECK_MSG(h.init(alg) == AEAD_OK, name);
        AEAD_CHECK_MSG(h.update(data.data(), data.size()) == AEAD_OK, name);
        AEAD_CHECK_MSG(h.final(got.data(), got.size(), &got_len) == AEAD_OK,
                       name);
        AEAD_CHECK_MSG(want_len == got_len, name);
        AEAD_CHECK_EQ_MEM(got.data(), want.data(), out_bytes);

        /* final() with a NULL out_len is legal per the C API. */
        aead::hash h2;
        AEAD_CHECK(h2.init(alg) == AEAD_OK);
        AEAD_CHECK(h2.update(data.data(), data.size()) == AEAD_OK);
        std::vector<uint8_t> got2(out_bytes);
        AEAD_CHECK(h2.final(got2.data(), got2.size()) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(got2.data(), want.data(), out_bytes);

        /* hexdigest must agree byte for byte with a local encoding. */
        aead::hash h3;
        AEAD_CHECK(h3.init(alg) == AEAD_OK);
        AEAD_CHECK(h3.update(data.data(), data.size()) == AEAD_OK);
        std::vector<char> hex(out_bytes * 2u + 1u);
        AEAD_CHECK_MSG(h3.hexdigest(hex.data(), hex.size()) == AEAD_OK, name);
        for (std::size_t i = 0; i < out_bytes; i++) {
            char pair[3];
            aead::hash::hex_encode(want.data() + i, 1, pair);
            AEAD_CHECK_MSG(hex[2u * i] == pair[0] &&
                               hex[2u * i + 1u] == pair[1],
                           name);
        }
        AEAD_CHECK_MSG(hex[out_bytes * 2u] == '\0', name);

        AEAD_CHECK_MSG(std::strcmp(aead::hash::name(alg), name) == 0, name);
        AEAD_CHECK_MSG(aead::hash::out_bytes(alg) == out_bytes, name);
    }
}

/* Streaming fragmentation must not change a digest. */
AEAD_TEST(cxx_hash_segment_parity)
{
    std::vector<uint8_t> data = make_bytes(4099, 0x1f);
    aead_digest_alg algs[] = { AEAD_DIGEST_SHA256, AEAD_DIGEST_SHA512,
                               AEAD_DIGEST_SHA3_256, AEAD_DIGEST_BLAKE2B,
                               AEAD_DIGEST_SHA1, AEAD_DIGEST_MD5 };

    for (std::size_t i = 0; i < sizeof(algs) / sizeof(algs[0]); i++) {
        std::size_t n = aead_digest_out_bytes(algs[i]);
        std::vector<uint8_t> want(n), got(n);

        AEAD_CHECK(aead_digest(algs[i], data.data(), data.size(), want.data(),
                               want.size(), nullptr) == AEAD_OK);
        aead::hash h;
        AEAD_CHECK(h.init(algs[i]) == AEAD_OK);
        for (std::size_t off = 0; off < data.size();) {
            std::size_t c = data.size() - off < 37 ? data.size() - off : 37;
            AEAD_CHECK(h.update(data.data() + off, c) == AEAD_OK);
            off += c;
        }
        AEAD_CHECK(h.final(got.data(), got.size(), nullptr) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(got.data(), want.data(), n);
    }
}

/* ------------------------------------------------------------------ */
/* 4. MAC and KDF parity                                               */
/* ------------------------------------------------------------------ */

AEAD_TEST(cxx_mac_parity)
{
    std::vector<uint8_t> key = make_bytes(48, 0x91);
    std::vector<uint8_t> data = make_bytes(700, 0x42);

    /* HMAC-SHA256 */
    uint8_t want[32];
    uint8_t got[32];
    AEAD_CHECK(aead_hmac_sha256(key.data(), key.size(), data.data(),
                                data.size(), want) == AEAD_OK);
    AEAD_CHECK(aead::mac::hmac_sha256(key.data(), key.size(), data.data(),
                                       data.size(), got) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(got, want, 32);
    AEAD_CHECK(aead::mac::hmac_sha256_verify(key.data(), key.size(),
                                             data.data(), data.size(),
                                             want) == AEAD_OK);
    want[0] ^= 1u;
    AEAD_CHECK(aead::mac::hmac_sha256_verify(key.data(), key.size(),
                                             data.data(), data.size(),
                                             want) == AEAD_ERR_AUTH_FAILED);

    /* Streaming HMAC. */
    {
        aead::mac m;
        AEAD_CHECK(m.init_hmac(key.data(), key.size()) == AEAD_OK);
        AEAD_CHECK(m.update(data.data(), 300) == AEAD_OK);
        AEAD_CHECK(m.update(aead::bytes(data.data() + 300,
                                        data.size() - 300)) == AEAD_OK);
        uint8_t out[32];
        AEAD_CHECK(m.final(out, sizeof(out)) == AEAD_OK);
        std::memcpy(want, out, 32);
        uint8_t ref[32];
        AEAD_CHECK(aead_hmac_sha256(key.data(), key.size(), data.data(),
                                    data.size(), ref) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(want, ref, 32);
        /* Wrong tag length is refused by the wrapper. */
        AEAD_CHECK(m.final(out, 16) == AEAD_ERR_TAG_LEN);
    }

    /* CMAC-AES-128 */
    {
        uint8_t kbuf[16];
        fill_pattern(kbuf, sizeof(kbuf), 0x55);
        aead::key k;
        AEAD_CHECK(aead::key_init(k, AEAD_CIPHER_AES_128, kbuf, 16) == AEAD_OK);

        uint8_t ref[16];
        uint8_t out[16];
        AEAD_CHECK(aead_cmac(k.get(), data.data(), data.size(), ref, 16) ==
                   AEAD_OK);
        AEAD_CHECK(aead::mac::cmac(k, data.data(), data.size(), out, 16) ==
                   AEAD_OK);
        AEAD_CHECK_EQ_MEM(out, ref, 16);

        aead::mac m;
        AEAD_CHECK(m.init_cmac(k) == AEAD_OK);
        AEAD_CHECK(m.update(data.data(), 100) == AEAD_OK);
        AEAD_CHECK(m.update(data.data() + 100, data.size() - 100) == AEAD_OK);
        AEAD_CHECK(m.final(out, 16) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out, ref, 16);
    }

    /* Poly1305 */
    {
        uint8_t polykey[32];
        fill_pattern(polykey, sizeof(polykey), 0x77);
        uint8_t ref[16];
        uint8_t out[16];
        AEAD_CHECK(aead_poly1305(polykey, data.data(), data.size(), ref) ==
                   AEAD_OK);
        AEAD_CHECK(aead::mac::poly1305(polykey, data.data(), data.size(),
                                       out) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out, ref, 16);
        AEAD_CHECK(aead::mac::poly1305_verify(polykey, data.data(),
                                              data.size(), ref) == AEAD_OK);

        aead::mac m;
        AEAD_CHECK(m.init_poly1305(polykey) == AEAD_OK);
        AEAD_CHECK(m.update(data.data(), data.size()) == AEAD_OK);
        AEAD_CHECK(m.final(out, 16) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(out, ref, 16);
    }
}

AEAD_TEST(cxx_kdf_parity)
{
    std::vector<uint8_t> salt = make_bytes(13, 0x1a);
    std::vector<uint8_t> ikm = make_bytes(40, 0x2b);
    std::vector<uint8_t> info = make_bytes(9, 0x3c);

    uint8_t prk_ref[32];
    uint8_t prk[32];
    AEAD_CHECK(aead_hkdf_sha256_extract(salt.data(), salt.size(), ikm.data(),
                                        ikm.size(), prk_ref) == AEAD_OK);
    AEAD_CHECK(aead::kdf::extract(salt.data(), salt.size(), ikm.data(),
                                  ikm.size(), prk) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(prk, prk_ref, 32);

    std::vector<uint8_t> okm_ref(120);
    std::vector<uint8_t> okm(120);
    AEAD_CHECK(aead_hkdf_sha256_expand(prk_ref, info.data(), info.size(),
                                       okm_ref.data(), okm_ref.size()) ==
               AEAD_OK);
    AEAD_CHECK(aead::kdf::expand(prk, info.data(), info.size(), okm.data(),
                                 okm.size()) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(okm.data(), okm_ref.data(), okm.size());

    /* Streaming expand in unequal chunks. */
    aead::kdf d;
    AEAD_CHECK(d.expand_init(prk, info.data(), info.size()) == AEAD_OK);
    std::vector<uint8_t> streamed(120);
    AEAD_CHECK(d.expand_update(streamed.data(), 7) == AEAD_OK);
    AEAD_CHECK(d.expand_update(streamed.data() + 7, 33) == AEAD_OK);
    AEAD_CHECK(d.expand_update(streamed.data() + 40, 80) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(streamed.data(), okm_ref.data(), 120);

    /* One-shot derive must equal extract+expand. */
    std::vector<uint8_t> direct(120);
    AEAD_CHECK(aead::kdf::derive(salt.data(), salt.size(), ikm.data(),
                                 ikm.size(), info.data(), info.size(),
                                 direct.data(), direct.size()) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(direct.data(), okm_ref.data(), 120);

    /* Length limit is enforced. */
    std::vector<uint8_t> too_long(aead::kdf::max_output() + 1u);
    AEAD_CHECK(aead::kdf::expand(prk, nullptr, 0, too_long.data(),
                                 too_long.size()) == AEAD_ERR_LENGTH_LIMIT);
}

/* ------------------------------------------------------------------ */
/* 5. RAII: destructor zeroises, move zeroises the source               */
/* ------------------------------------------------------------------ */

namespace {

/* Placement-new into a byte buffer, inspect the bytes after destruction. */
template <typename T>
bool destroyed_bytes_are_zero()
{
    /*
     * The buffer must satisfy T's alignment, which for a context owner is the
     * strictest context alignment (64).  The previous union of `uint64_t[]` and
     * `unsigned char[]` only guaranteed 8-byte alignment, so the placement new
     * -- and therefore every `this` inside the destructor -- was misaligned.
     * UBSan caught it as "member call on misaligned address ... for type
     * 'struct ctx_owner', which requires 64 byte alignment".  A plain
     * alignas(T) array is the correct way to say this.
     */
    alignas(T) unsigned char raw[sizeof(T)];
    unsigned char *const buf = raw;

    std::memset(buf, 0xAA, sizeof(T));
    T *obj = new (static_cast<void *>(buf)) T();
    /* Fill the owned context with a known non-secret pattern through the
     * public accessor, then destroy.  A destructor that only calls clear()
     * passes; one that forgets to zeroise the raw bytes still leaves the
     * pattern behind. */
    fill_pattern(reinterpret_cast<uint8_t *>(obj), sizeof(T), 0x5a);
    obj->~T();

    for (std::size_t i = 0; i < sizeof(T); i++) {
        /* Read through a volatile pointer: GCC vectorises a plain byte loop
         * into a __vector(32) load and, because the bytes were written through
         * the placement-new `obj` pointer, loses the alias chain back to
         * `buf` and reports "used uninitialized" under -Werror.  The buffer is
         * fully initialised by the memset above; volatile only forces the
         * byte-at-a-time read that reflects the actual contract being tested.
         */
        const volatile unsigned char *p = buf + i;
        if (*p != 0u) {
            return false;
        }
    }
    return true;
}

} /* namespace */

AEAD_TEST(cxx_raii_zeroises_on_destruction)
{
    AEAD_CHECK(destroyed_bytes_are_zero<aead::key>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::siv_key>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::mode_stream>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::xts>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::cmac>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::ghash>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::polyval>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::chacha20>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::poly1305>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::sha256>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::hmac_sha256>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::hkdf_sha256>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::hash>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::shake>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::mac>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::kdf>());
    AEAD_CHECK(destroyed_bytes_are_zero<aead::aead_stream>());
}

AEAD_TEST(cxx_raii_move_zeroises_source)
{
    uint8_t keybuf[32];
    fill_pattern(keybuf, sizeof(keybuf), 0x11);
    aead::key a;
    AEAD_CHECK(aead::key_init(a, AEAD_CIPHER_AES_256, keybuf, 32) == AEAD_OK);

    std::vector<uint8_t> before(reinterpret_cast<const uint8_t *>(a.get()),
                                reinterpret_cast<const uint8_t *>(a.get()) +
                                    sizeof(aead_key));
    bool nonzero = false;
    for (std::size_t i = 0; i < before.size(); i++) {
        if (before[i] != 0u) {
            nonzero = true;
            break;
        }
    }
    AEAD_CHECK(nonzero);

    aead::key b(static_cast<aead::key &&>(a));
    /* The source must be all zero after the move. */
    const uint8_t *src = reinterpret_cast<const uint8_t *>(a.get());
    bool src_zero = true;
    for (std::size_t i = 0; i < sizeof(aead_key); i++) {
        if (src[i] != 0u) {
            src_zero = false;
            break;
        }
    }
    AEAD_CHECK(src_zero);
    AEAD_CHECK_EQ_MEM(b.get(), before.data(), sizeof(aead_key));

    /* A moved-from key is safe to re-initialise. */
    AEAD_CHECK(aead::key_init(a, AEAD_CIPHER_AES_128, keybuf, 16) == AEAD_OK);
    AEAD_CHECK(b.get() != nullptr);
}

/* A default-constructed owner is "not initialised" and must behave as such. */
AEAD_TEST(cxx_raii_default_is_uninitialised)
{
    aead::key k;
    AEAD_CHECK(aead_key_cipher(k.get()) == AEAD_CIPHER_NONE);
    AEAD_CHECK(aead_key_backend(k.get()) == AEAD_BACKEND_AUTO);

    /* A zeroed context is not a valid AES key: the block API reports
     * AEAD_ERR_CTX_CORRUPT (magic mismatch), a different code from
     * AEAD_ERR_STATE (wrong cipher for the entry point).  Pinning the exact
     * code here is the point: the C header documents CTX_CORRUPT for
     * "context magic/kind mismatch". */
    uint8_t block[16] = { 0 };
    AEAD_CHECK(aead_aes_encrypt_block(k.get(), block, block) ==
               AEAD_ERR_CTX_CORRUPT);

    aead::aead_stream s;
    AEAD_CHECK(s.mode() == AEAD_MODE_NONE);
    AEAD_CHECK(s.aad(block, 16) == AEAD_ERR_STATE);

    aead::hash h;
    AEAD_CHECK(h.update(block, 16) == AEAD_ERR_CTX_CORRUPT);
}

/* ------------------------------------------------------------------ */
/* 6. Zero-overhead evidence at run time                               */
/* ------------------------------------------------------------------ */

AEAD_TEST(cxx_sizeof_matches_c)
{
    AEAD_CHECK_EQ_U64(sizeof(aead::key), AEAD_KEY_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::siv_key), AEAD_SIV_KEY_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::mode_stream), AEAD_STREAM_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::xts), AEAD_XTS_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::cmac), AEAD_CMAC_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::ghash), AEAD_GHASH_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::polyval), AEAD_POLYVAL_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::chacha20), AEAD_CHACHA20_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::poly1305), AEAD_POLY1305_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::gcm_stream), AEAD_GCM_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::ccm_stream), AEAD_CCM_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::eax_stream), AEAD_EAX_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::ocb_stream), AEAD_OCB_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::ccp_stream), AEAD_CCP_STREAM_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::sha256), AEAD_SHA256_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::hmac_sha256), AEAD_HMAC_SHA256_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::hkdf_sha256), AEAD_HKDF_SHA256_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::hash), AEAD_DIGEST_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::shake), AEAD_DIGEST_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::mac), AEAD_HMAC_SHA256_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::kdf), AEAD_HKDF_SHA256_CTX_BYTES);
    AEAD_CHECK_EQ_U64(sizeof(aead::aead_stream), AEAD_ANY_STREAM_BYTES);
}

/* The facade holds no context, so it cannot be the source of an allocation. */
AEAD_TEST(cxx_facade_is_trivially_copyable)
{
    static_assert(std::is_trivially_copyable<aead::aead_cipher>::value,
                  "aead_cipher must be trivially copyable");
    static_assert(!std::is_copy_constructible<aead::key>::value,
                  "owners are move-only");
    static_assert(std::is_nothrow_move_constructible<aead::key>::value,
                  "owners must move without throwing");
    AEAD_CHECK(sizeof(aead::aead_cipher) <= 5u * sizeof(void *));
    AEAD_CHECK(true);
}

/* ------------------------------------------------------------------ */
/* 7. Backend and CPU introspection                                     */
/* ------------------------------------------------------------------ */

AEAD_TEST(cxx_backend_introspection)
{
    aead_backend best = aead::backend::best();
    AEAD_CHECK(best != AEAD_BACKEND_AUTO);
    AEAD_CHECK(aead::backend::available(best));
    AEAD_CHECK(aead::backend::compiled(best));

    const char *name = aead::backend::name(best);
    AEAD_CHECK(name != nullptr);
    aead_backend parsed = AEAD_BACKEND_AUTO;
    AEAD_CHECK(aead::backend::from_name(name, &parsed) == AEAD_OK);
    AEAD_CHECK(parsed == best);

    /* AEAD_BACKEND_SOFT is always available and always compiled. */
    AEAD_CHECK(aead::backend::available(AEAD_BACKEND_SOFT));
    AEAD_CHECK(aead::backend::compiled(AEAD_BACKEND_SOFT));

    /* cpu::has(mask) with an empty mask is true by contract. */
    AEAD_CHECK(aead::cpu::has(0u));
    /*
     * features() is a raw bitmask, so ZERO is a legitimate value: a CPU with no
     * AES-NI, no PCLMUL, no AVX and no AArch64 extensions reports no bits, and
     * the library then dispatches to the portable backend.  Asserting "!= 0"
     * here was a test bug that only showed up under `qemu-x86_64 -cpu qemu64`,
     * the one model in the QEMU matrix with no extensions at all.  What the
     * contract actually guarantees is that the mask contains only defined bits
     * and agrees with aead_cpu_has() for every one of them.
     */
    {
        uint32_t f = aead::cpu::features();
        const uint32_t known = AEAD_CPU_AESNI | AEAD_CPU_PCLMUL
                             | AEAD_CPU_SSSE3 | AEAD_CPU_SSE41
                             | AEAD_CPU_AVX | AEAD_CPU_AVX2
                             | AEAD_CPU_VAES | AEAD_CPU_VPCLMUL
                             | AEAD_CPU_GFNI | AEAD_CPU_AVX512F
                             | AEAD_CPU_AVX512VL | AEAD_CPU_AVX512BW
                             | AEAD_CPU_SHA | AEAD_CPU_BMI
                              | AEAD_CPU_BMI2
                               | AEAD_CPU_NEON
                               | AEAD_CPU_ARM_AES | AEAD_CPU_ARM_PMULL
                               | AEAD_CPU_ARM_SHA2
                               /* SP4 new-ISA feature bits (src/core/aead_cpu.c) */
                               | AEAD_CPU_RISCV_RVV
                               | AEAD_CPU_PPC_VSX | AEAD_CPU_PPC_CRYPTO
                               | AEAD_CPU_S390X_VX | AEAD_CPU_S390X_KDSA
                               | AEAD_CPU_MIPS_MSA
                               | AEAD_CPU_LOONG_LSX | AEAD_CPU_LOONG_LASX;

        AEAD_CHECK((f & ~known) == 0u);
        AEAD_CHECK(aead::cpu::has(f));
        /* Every bit that is set must also be reported by has(). */
        AEAD_CHECK(aead::cpu::has(AEAD_CPU_AESNI) ==
                   ((f & AEAD_CPU_AESNI) != 0u));
        AEAD_CHECK(aead::cpu::has(AEAD_CPU_PCLMUL) ==
                   ((f & AEAD_CPU_PCLMUL) != 0u));
    }
}

/* Forcing SOFT must produce a context that reports SOFT. */
AEAD_TEST(cxx_backend_force_soft)
{
    aead_backend saved = aead::backend::forced();
    aead_status st = aead::backend::force(AEAD_BACKEND_SOFT);
    AEAD_CHECK(st == AEAD_OK);
    if (st == AEAD_OK) {
        uint8_t kb[16];
        fill_pattern(kb, sizeof(kb), 0x11);
        aead::key k;
        AEAD_CHECK(aead::key_init(k, AEAD_CIPHER_AES_128, kb, 16) == AEAD_OK);
        AEAD_CHECK(aead_key_backend(k.get()) == AEAD_BACKEND_SOFT);

        /* A soft-only key must still produce a correct GCM tag. */
        aead::aead_cipher c = aead::aead_cipher::of(k, AEAD_MODE_GCM, 16);
        std::vector<uint8_t> pt = make_bytes(64, 0x22);
        std::vector<uint8_t> nonce = make_bytes(12, 0x44);
        std::vector<uint8_t> ct(64), back(64), tag(16);
        AEAD_CHECK(c.seal(nonce.data(), nonce.size(), nullptr, 0, pt.data(),
                          pt.size(), ct.data(), ct.size(), tag.data(),
                          tag.size()) == AEAD_OK);
        AEAD_CHECK(c.open(nonce.data(), nonce.size(), nullptr, 0, ct.data(),
                          ct.size(), back.data(), back.size(), tag.data(),
                          tag.size()) == AEAD_OK);
        AEAD_CHECK_EQ_MEM(back.data(), pt.data(), 64);
    }
    AEAD_CHECK(aead::backend::force(saved) == AEAD_OK);
}

/* ------------------------------------------------------------------ */
/* 8. Miscellaneous wrapper behaviour                                  */
/* ------------------------------------------------------------------ */

AEAD_TEST(cxx_version_and_abi)
{
    AEAD_CHECK(aead::check_abi() == AEAD_OK);
    AEAD_CHECK(std::strcmp(aead::version_string(), AEAD_VERSION_STRING) == 0);
    AEAD_CHECK_EQ_U64(aead::version_number(), AEAD_VERSION_NUMBER);
    AEAD_CHECK_EQ_U64(aead::abi_version(), AEAD_ABI_VERSION);
    AEAD_CHECK(std::strcmp(aead::status_str(AEAD_ERR_AUTH_FAILED),
                           aead_status_str(AEAD_ERR_AUTH_FAILED)) == 0);
}

/* aead::span must not lose the null/zero distinction of the C API. */
AEAD_TEST(cxx_span_roundtrip)
{
    uint8_t data[4] = { 1, 2, 3, 4 };
    aead::span s = aead::bytes(data, sizeof(data));
    AEAD_CHECK(s.ptr == data);
    AEAD_CHECK_EQ_U64(s.len, 4);
    aead_buf b = s.to_buf();
    AEAD_CHECK(b.ptr == data);
    AEAD_CHECK_EQ_U64(b.len, 4);

    aead::span empty;
    AEAD_CHECK(empty.ptr == nullptr);
    AEAD_CHECK_EQ_U64(empty.len, 0);
    AEAD_CHECK(aead::span(aead_buf()).len == 0);
}

/* Algorithms registry is reachable through free functions. */
AEAD_TEST(cxx_alg_registry)
{
    std::size_t n = aead::alg_count();
    AEAD_CHECK(n > 0u);
    bool saw_gcm = false;
    for (std::size_t i = 0; i < n; i++) {
        aead_alg_info info;
        AEAD_CHECK(aead::alg_get(i, &info) == AEAD_OK);
        if (info.mode == AEAD_MODE_GCM && info.cipher == AEAD_CIPHER_AES_256) {
            saw_gcm = true;
        }
    }
    AEAD_CHECK(saw_gcm);

    aead_alg_info found;
    AEAD_CHECK(aead::alg_find("AES-256-GCM", &found) == AEAD_OK);
    AEAD_CHECK(found.mode == AEAD_MODE_GCM);
    AEAD_CHECK(std::strcmp(aead::mode_name(AEAD_MODE_GCM), "GCM") == 0);
    AEAD_CHECK(std::strcmp(aead::cipher_name(AEAD_CIPHER_AES_256), "AES-256") ==
               0);
}
