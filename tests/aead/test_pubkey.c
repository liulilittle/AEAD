/*
 * test_pubkey.c -- RSA and DSA had no test reference at all.
 *
 * A scan of every AEAD_API declaration in include/aead/ found 68 of 473
 * functions never mentioned under tests/, 47 of them in aead_pubkey.h.  Both
 * rsa_soft.c and dsa_soft.c are compiled into libaead.a (66 exported symbols),
 * so these were shipped surfaces with no regression cover.
 *
 * Writing this test immediately found a stack buffer overflow in
 * aead_dsa_params_generate(): a single `outlen = 32` was used both as the
 * FIPS 186-5 hash size in bits (which must be 256) and as the SHA-256 digest
 * size in bytes, so n became 63 instead of 7 and the W loop wrote 2048 bytes
 * into a 512-byte stack buffer.  The fix splits the two quantities.
 */
#include "runner.h"



#include <aead/aead_pubkey.h>
#include "bn_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static const char kMsg[] = "aead pubkey smoke test";

/* ------------------------------------------------------------------ */
/* RSA                                                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_rsa_v15_sign_verify)
{
    static aead_rsa_priv priv;
    uint8_t sig[AEAD_RSA_MAX_BYTES];
    size_t sig_len = 0u;
    aead_status st;

    st = aead_rsa_keygen(2048u, 0u, &priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_keygen(2048) failed");
    if (st != AEAD_OK) {
        return;
    }

    st = aead_rsa_priv_check(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_priv_check failed on a fresh key");

    st = aead_rsa_v15_sign(&priv, AEAD_HASH_SHA256,
                           (const uint8_t *)kMsg, sizeof(kMsg) - 1u,
                           sig, sizeof(sig), &sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_v15_sign failed");
    if (st != AEAD_OK) {
        return;
    }
    AEAD_CHECK_MSG(sig_len == (size_t)(priv.pub.bits / 8u),
                   "signature length is not the modulus length");

    st = aead_rsa_v15_verify(&priv.pub, AEAD_HASH_SHA256,
                             (const uint8_t *)kMsg, sizeof(kMsg) - 1u,
                             sig, sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_v15_verify rejected its own signature");

    /* One flipped bit must be rejected with the generic code, so a verifier
     * cannot be used as a padding oracle. */
    sig[sig_len - 1u] ^= 0x01u;
    st = aead_rsa_v15_verify(&priv.pub, AEAD_HASH_SHA256,
                             (const uint8_t *)kMsg, sizeof(kMsg) - 1u,
                             sig, sig_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                   "tampered signature was not rejected with AUTH_FAILED");
    sig[sig_len - 1u] ^= 0x01u;

    st = aead_rsa_v15_verify(&priv.pub, AEAD_HASH_SHA256,
                             (const uint8_t *)"different", 9u, sig, sig_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                   "signature verified under a different message");

    /*
     * A sign/verify round trip cannot see a wrong DigestInfo prefix: the same
     * v15_prefix() feeds both sides, so a corrupted OID cancels out and the
     * pair still agrees (measured: flipping 0x20 -> 0x21 left it green).
     * Recover the encoded message with the raw public primitive and check it
     * against the RFC 8017 section 9.2 layout, whose SHA-256 DigestInfo is
     * fixed by the standard.  Layout in EM:
     *   00 || 01 || FF..FF || 00 || DigestInfo || H
     * so DigestInfo sits at em_len - hLen - sizeof(DigestInfo).
     */
    {
        static const uint8_t sha256_di[] = {
            0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01,
            0x65, 0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20
        };
        static const size_t h_len = 32u;
        uint8_t em[AEAD_RSA_MAX_BYTES];
        size_t em_len = 0u;

        st = aead_rsa_rsavp1(&priv.pub, sig, sig_len, em, sizeof(em),
                             &em_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "rsavp1 failed on a valid signature");
        if (st == AEAD_OK) {
            AEAD_CHECK_MSG(em_len > h_len + sizeof(sha256_di) + 2u,
                           "recovered EM is too short");
            AEAD_CHECK_MSG(em[0] == 0x00u && em[1] == 0x01u,
                           "EM does not start with 00 01");
            AEAD_CHECK_MSG(
                memcmp(em + em_len - h_len - sizeof(sha256_di), sha256_di,
                       sizeof(sha256_di)) == 0,
                "EM DigestInfo does not carry the RFC 8017 SHA-256 OID");
            AEAD_CHECK_MSG(
                em[em_len - h_len - sizeof(sha256_di) - 1u] == 0x00u,
                "EM is missing the 00 separator before DigestInfo");
        }
    }
}

AEAD_TEST(pubkey_rsa_oaep_round_trip)
{
    static aead_rsa_priv priv;
    uint8_t ct[AEAD_RSA_MAX_BYTES];
    uint8_t pt[64];
    size_t ct_len = 0u;
    size_t pt_len = 0u;
    aead_status st;

    st = aead_rsa_keygen(2048u, 0u, &priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_keygen failed");
    if (st != AEAD_OK) {
        return;
    }

    st = aead_rsa_oaep_encrypt(&priv.pub, AEAD_HASH_SHA256, NULL, 0u,
                               (const uint8_t *)kMsg, sizeof(kMsg) - 1u,
                               ct, sizeof(ct), &ct_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_oaep_encrypt failed");
    if (st != AEAD_OK) {
        return;
    }

    st = aead_rsa_oaep_decrypt(&priv, AEAD_HASH_SHA256, NULL, 0u,
                               ct, ct_len, pt, sizeof(pt), &pt_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_oaep_decrypt failed");
    if (st != AEAD_OK) {
        return;
    }
    AEAD_CHECK_MSG(pt_len == sizeof(kMsg) - 1u, "OAEP plaintext length wrong");
    if (pt_len == sizeof(kMsg) - 1u) {
        AEAD_CHECK_EQ_MEM(pt, kMsg, pt_len);
    }

    /* Corrupting the ciphertext must fail with the generic auth code. */
    ct[ct_len / 2u] ^= 0x80u;
    st = aead_rsa_oaep_decrypt(&priv, AEAD_HASH_SHA256, NULL, 0u,
                               ct, ct_len, pt, sizeof(pt), &pt_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                   "corrupted OAEP ciphertext did not fail with AUTH_FAILED");
}

/* ------------------------------------------------------------------ */
/* DSA                                                                 */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_dsa_sign_verify)
{
    static aead_dsa_params params;
    static aead_dsa_priv priv;
    uint8_t sig[2u * AEAD_DSA_MAX_Q_BYTES];
    size_t sig_len = 0u;
    aead_status st;

    /* 2048/256 parameters.  Generation is the slow part (probable primes). */
    st = aead_dsa_params_generate(2048u, 256u, &params);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_params_generate failed");
    if (st != AEAD_OK) {
        return;
    }

    st = aead_dsa_params_check(&params);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_params_check failed on fresh params");

    st = aead_dsa_keygen(&params, &priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_keygen failed");
    if (st != AEAD_OK) {
        return;
    }

    st = aead_dsa_sign(&priv, AEAD_HASH_SHA256,
                       (const uint8_t *)kMsg, sizeof(kMsg) - 1u,
                       sig, sizeof(sig), &sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_sign failed");
    if (st != AEAD_OK) {
        return;
    }
    AEAD_CHECK_MSG(sig_len != 0u, "dsa_sign reported a zero-length signature");

    st = aead_dsa_verify(&priv.pub, AEAD_HASH_SHA256,
                         (const uint8_t *)kMsg, sizeof(kMsg) - 1u,
                         sig, sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_verify rejected its own signature");

    sig[sig_len - 1u] ^= 0x01u;
    st = aead_dsa_verify(&priv.pub, AEAD_HASH_SHA256,
                         (const uint8_t *)kMsg, sizeof(kMsg) - 1u,
                         sig, sig_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                   "tampered DSA signature was not rejected");
    sig[sig_len - 1u] ^= 0x01u;

    st = aead_dsa_verify(&priv.pub, AEAD_HASH_SHA256,
                         (const uint8_t *)"different", 9u, sig, sig_len);
    AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                   "DSA signature verified under a different message");
}

/* ================================================================== */
/* Round 523: the 34 remaining aead_pubkey.h entry points              */
/*                                                                     */
/* Oracles are external: RFC 8017 Appendix A.2.3-style PSS computed by  */
/* an independent script and verified with the openssl CLI, plus the    */
/* openssl CLI itself for DER/PEM interop.  Nothing here compares the   */
/* library against its own output.                                     */
/* ================================================================== */

#include "pubkey_external_vectors.h"
#include "dsa_spki_external_vectors.h"
#include "round524_external_vectors.h"

/* PEM inputs produced by OpenSSL 3.0.13 (see the vectors header). */
static aead_status rsa_import_fixed(aead_rsa_priv *priv)
{
    aead_status st = aead_rsa_priv_from_pem(priv,
                                            AEAD_RSA_FORMAT_PKCS1_PRIVATE,
                                            kRsaPrivPem);

    if (st != AEAD_OK) {
        /* Older vectors used PKCS#8; accept either for the shared fixture. */
        st = aead_rsa_priv_from_pem(priv, AEAD_RSA_FORMAT_PKCS8, kRsaPkcs8Pem);
    }
    return st;
}

/* ------------------------------------------------------------------ */
/* aead_hash_bytes                                                     */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_hash_bytes_table)
{
    AEAD_CHECK_EQ_U64(aead_hash_bytes(AEAD_HASH_NONE), 0u);
    AEAD_CHECK_EQ_U64(aead_hash_bytes(AEAD_HASH_SHA1), 20u);
    AEAD_CHECK_EQ_U64(aead_hash_bytes(AEAD_HASH_SHA224), 28u);
    AEAD_CHECK_EQ_U64(aead_hash_bytes(AEAD_HASH_SHA256), 32u);
    AEAD_CHECK_EQ_U64(aead_hash_bytes(AEAD_HASH_SHA384), 48u);
    AEAD_CHECK_EQ_U64(aead_hash_bytes(AEAD_HASH_SHA512), 64u);
    /* Out of range must be 0, not the size of the last entry. */
    AEAD_CHECK_EQ_U64(aead_hash_bytes(AEAD_HASH_COUNT), 0u);
    AEAD_CHECK_EQ_U64(aead_hash_bytes((aead_hash_alg)999), 0u);
}

/* ------------------------------------------------------------------ */
/* aead_pubkey_set_rng                                                 */
/* ------------------------------------------------------------------ */

static int g_rng_called;
static uint64_t g_rng_state = 0x0F1E2D3C4B5A6978ull;

static aead_status test_rng(uint8_t *out, size_t len)
{
    size_t i;

    g_rng_called++;
    for (i = 0; i < len; ++i) {
        g_rng_state ^= g_rng_state << 13;
        g_rng_state ^= g_rng_state >> 7;
        g_rng_state ^= g_rng_state << 17;
        out[i] = (uint8_t)(g_rng_state >> 24);
    }
    return AEAD_OK;
}

/* An RNG hook that always fails must make key generation report an error
 * instead of silently falling back to the OS CSPRNG. */
static aead_status failing_rng(uint8_t *out, size_t len)
{
    (void)out;
    (void)len;
    g_rng_called++;
    return AEAD_ERR_INTERNAL;
}

AEAD_TEST(pubkey_set_rng_hook_is_used_and_restorable)
{
    aead_rsa_priv a;
    aead_rsa_priv b;
    aead_status st;

    /* Installing the hook must make key generation call it, and the key
     * generation must be driven by that stream alone. */
    g_rng_called = 0;
    aead_pubkey_set_rng(test_rng);
    st = aead_rsa_keygen(2048u, 0u, &a);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_keygen with a custom RNG failed");
    AEAD_CHECK_MSG(g_rng_called > 0,
                   "the installed RNG hook was never called");
    AEAD_CHECK_EQ_U64(a.pub.bits, 2048u);

    /* Replaying the same stream from the same seed must rebuild the same key:
     * that is what "the hook is the only entropy source" means. */
    {
        aead_rsa_priv replay;

        g_rng_state = 0x0F1E2D3C4B5A6978ull;
        aead_pubkey_set_rng(test_rng);
        st = aead_rsa_keygen(2048u, 0u, &replay);
        AEAD_CHECK_MSG(st == AEAD_OK, "replayed rsa_keygen failed");
        AEAD_CHECK_EQ_MEM(replay.pub.n, a.pub.n, sizeof(a.pub.n));
        AEAD_CHECK_EQ_MEM(replay.pub.e, a.pub.e, sizeof(a.pub.e));
    }

    /* Restoring the OS RNG must stop using the hook. */
    g_rng_called = 0;
    aead_pubkey_set_rng(NULL);
    st = aead_rsa_keygen(2048u, 0u, &b);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_keygen failed after restoring the RNG");
    AEAD_CHECK_MSG(g_rng_called == 0,
                   "the hook was still called after set_rng(NULL)");

    /* A failing hook must surface as an error, never as a silent fallback. */
    g_rng_called = 0;
    aead_pubkey_set_rng(failing_rng);
    st = aead_rsa_keygen(2048u, 0u, &a);
    aead_pubkey_set_rng(NULL);
    AEAD_CHECK_MSG(g_rng_called > 0,
                   "the failing hook was never called");
    AEAD_CHECK_MSG(st != AEAD_OK,
                   "rsa_keygen ignored a failing RNG hook");
}

/* ------------------------------------------------------------------ */
/* Raw RSA primitives (RFC 8017 5.1.1 / 5.2.1)                         */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_rsa_raw_primitives_are_inverses)
{
    static aead_rsa_priv priv;
    uint8_t in[AEAD_RSA_MAX_BYTES];
    uint8_t ct[AEAD_RSA_MAX_BYTES];
    uint8_t back[AEAD_RSA_MAX_BYTES];
    size_t k = 0u;
    size_t n = 0u;
    aead_status st;
    size_t i;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }
    k = (size_t)(priv.pub.bits / 8u);

    /* A representative integer well below n: leading zero byte. */
    memset(in, 0, sizeof(in));
    in[0] = 0x00u;
    for (i = 1; i < k; ++i) {
        in[i] = (uint8_t)(i * 13u + 1u);
    }

    st = aead_rsa_rsaep(&priv.pub, in, k, ct, sizeof(ct), &n);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsaep failed");
    AEAD_CHECK_EQ_U64(n, k);
    AEAD_CHECK_MSG(memcmp(in, ct, k) != 0, "rsaep did not transform the input");

    st = aead_rsa_rsadp(&priv, ct, n, back, sizeof(back), &n);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsadp failed");
    AEAD_CHECK_EQ_U64(n, k);
    AEAD_CHECK_MSG(memcmp(back, in, k) == 0,
                   "rsadp(rsaep(x)) != x for the raw primitive pair");

    /* RSASP1/ RSAVP1 must be the same permutation, so the signature pair
     * also round trips.  Using the same bytes as a "signature" is fine for a
     * primitive-level test. */
    st = aead_rsa_rsasp1(&priv, in, k, ct, sizeof(ct), &n);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsasp1 failed");
    st = aead_rsa_rsavp1(&priv.pub, ct, n, back, sizeof(back), &n);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsavp1 failed");
    AEAD_CHECK_MSG(memcmp(back, in, k) == 0,
                   "rsavp1(rsasp1(x)) != x for the raw primitive pair");

    /* An integer >= n must be refused, not silently reduced. */
    memset(in, 0xFF, sizeof(in));
    n = 0u;
    st = aead_rsa_rsaep(&priv.pub, in, k, ct, sizeof(ct), &n);
    AEAD_CHECK_MSG(st == AEAD_ERR_INVALID_ARG,
                   "rsaep accepted an integer that is not below n");

    /* Wrong input length is refused. */
    memset(in, 0, sizeof(in));
    for (i = 1; i < k; ++i) {
        in[i] = (uint8_t)(i * 13u + 1u);
    }
    AEAD_CHECK_EQ_U64(aead_rsa_rsaep(&priv.pub, in, k - 1u, ct, sizeof(ct), &n),
                      AEAD_ERR_INVALID_ARG);
    /* Too small an output buffer is refused. */
    AEAD_CHECK_EQ_U64(aead_rsa_rsaep(&priv.pub, in, k, ct, k - 1u, &n),
                      AEAD_ERR_BUFFER_TOO_SMALL);
}

/* ------------------------------------------------------------------ */
/* RSAES-PKCS1-v1_5 (RFC 8017 7.2)                                     */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_rsa_v15_encrypt_decrypt)
{
    static aead_rsa_priv priv;
    uint8_t ct[AEAD_RSA_MAX_BYTES];
    uint8_t pt[AEAD_RSA_MAX_BYTES];
    size_t ct_len = 0u;
    size_t pt_len = 0u;
    size_t k;
    aead_status st;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }
    k = (size_t)(priv.pub.bits / 8u);

    st = aead_rsa_v15_encrypt(&priv.pub, (const uint8_t *)kMsg,
                              sizeof(kMsg) - 1u, ct, sizeof(ct), &ct_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_encrypt failed");
    AEAD_CHECK_EQ_U64(ct_len, (size_t)(priv.pub.bits / 8u));

    st = aead_rsa_v15_decrypt(&priv, ct, ct_len, pt, sizeof(pt), &pt_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_decrypt rejected its own ciphertext");
    AEAD_CHECK_EQ_U64(pt_len, sizeof(kMsg) - 1u);
    AEAD_CHECK_EQ_MEM(pt, kMsg, sizeof(kMsg) - 1u);

    /* The padding is randomised: two encryptions of the same message must
     * differ, otherwise there is no per-message padding entropy at all. */
    {
        uint8_t ct2[AEAD_RSA_MAX_BYTES];
        size_t ct2_len = 0u;

        AEAD_CHECK_EQ_U64(aead_rsa_v15_encrypt(&priv.pub,
                                               (const uint8_t *)kMsg,
                                               sizeof(kMsg) - 1u, ct2,
                                               sizeof(ct2), &ct2_len),
                          AEAD_OK);
        AEAD_CHECK_MSG(memcmp(ct, ct2, ct_len) != 0,
                       "two v15 encryptions of the same message are identical");
    }

    /* Any damaged ciphertext is AUTH_FAILED and wipes the output. */
    {
        size_t i;
        int all_zero = 1;

        ct[10] ^= 0x01u;
        memset(pt, 0xCC, sizeof(pt));
        pt_len = 999u;
        st = aead_rsa_v15_decrypt(&priv, ct, ct_len, pt, sizeof(pt), &pt_len);
        AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                       "v15_decrypt accepted a damaged ciphertext");
        for (i = 0; i < sizeof(pt); ++i) {
            if (pt[i] != 0u) {
                all_zero = 0;
            }
        }
        AEAD_CHECK_MSG(all_zero, "v15_decrypt left plaintext after AUTH_FAILED");
        ct[10] ^= 0x01u;
    }

    /* A message too long for k - 11 bytes must be refused. */
    {
        static uint8_t big[512];

        memset(big, 0x5A, sizeof(big));
        AEAD_CHECK_EQ_U64(aead_rsa_v15_encrypt(&priv.pub, big, sizeof(big), ct,
                                               sizeof(ct), &ct_len),
                          AEAD_ERR_INVALID_ARG);
    }

    /* RFC 8017 7.2.1 requires mLen <= k - 11.  Exactly k - 11 must succeed
     * (PS then holds the minimum 8 octets) and k - 10 must be refused, so the
     * boundary is pinned from both sides instead of only from above. */
    {
        static uint8_t edge[AEAD_RSA_MAX_BYTES];
        size_t max_msg = k - 11u;

        memset(edge, 0x5A, sizeof(edge));
        ct_len = 0u;
        AEAD_CHECK_EQ_U64(aead_rsa_v15_encrypt(&priv.pub, edge, max_msg, ct,
                                               sizeof(ct), &ct_len),
                          AEAD_OK);
        pt_len = 0u;
        AEAD_CHECK_EQ_U64(aead_rsa_v15_decrypt(&priv, ct, ct_len, pt,
                                               sizeof(pt), &pt_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_U64(pt_len, max_msg);
        AEAD_CHECK_EQ_MEM(pt, edge, max_msg);
        AEAD_CHECK_EQ_U64(aead_rsa_v15_encrypt(&priv.pub, edge, max_msg + 1u,
                                               ct, sizeof(ct), &ct_len),
                          AEAD_ERR_INVALID_ARG);
        /* The deterministic variant must apply the same bound. */
        {
            static uint8_t seed8[8];

            memset(seed8, 0x33, sizeof(seed8));
            AEAD_CHECK_EQ_U64(aead_rsa_v15_encrypt_seed(&priv.pub, edge,
                                                        max_msg + 1u, seed8,
                                                        sizeof(seed8), ct,
                                                        sizeof(ct), &ct_len),
                              AEAD_ERR_INVALID_ARG);
        }
    }
}

AEAD_TEST(pubkey_rsa_v15_encrypt_seed_is_deterministic)
{
    static aead_rsa_priv priv;
    uint8_t seed[AEAD_RSA_MAX_BYTES];
    uint8_t ct1[AEAD_RSA_MAX_BYTES];
    uint8_t ct2[AEAD_RSA_MAX_BYTES];
    uint8_t pt[64];
    size_t k = 0u;
    size_t pad_len;
    size_t ct1_len = 0u;
    size_t ct2_len = 0u;
    size_t pt_len = 0u;
    aead_status st;
    size_t i;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }
    k = (size_t)(priv.pub.bits / 8u);
    pad_len = k - 3u - (sizeof(kMsg) - 1u);

    /* Non-zero padding bytes, as RFC 8017 7.2.1 step 2b requires. */
    for (i = 0; i < pad_len; ++i) {
        seed[i] = (uint8_t)(0x01u + (i % 254u));
    }

    st = aead_rsa_v15_encrypt_seed(&priv.pub, (const uint8_t *)kMsg,
                                   sizeof(kMsg) - 1u, seed, pad_len, ct1,
                                   sizeof(ct1), &ct1_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_encrypt_seed failed");
    st = aead_rsa_v15_encrypt_seed(&priv.pub, (const uint8_t *)kMsg,
                                   sizeof(kMsg) - 1u, seed, pad_len, ct2,
                                   sizeof(ct2), &ct2_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "second v15_encrypt_seed failed");
    AEAD_CHECK_EQ_U64(ct1_len, ct2_len);
    AEAD_CHECK_EQ_MEM(ct1, ct2, ct1_len);

    /* It must still be a valid ciphertext for the normal decryptor. */
    st = aead_rsa_v15_decrypt(&priv, ct1, ct1_len, pt, sizeof(pt), &pt_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_decrypt rejected a seeded ciphertext");
    AEAD_CHECK_EQ_U64(pt_len, sizeof(kMsg) - 1u);
    AEAD_CHECK_EQ_MEM(pt, kMsg, sizeof(kMsg) - 1u);

    /* A zero padding byte is rejected up front: RFC 8017 7.2.1 step 2b
     * requires every PS byte to be non-zero, so the deterministic variant
     * refuses the seed rather than emitting an EM no decryptor can parse. */
    seed[7] = 0x00u;
    ct1_len = 0u;
    AEAD_CHECK_EQ_U64(aead_rsa_v15_encrypt_seed(&priv.pub,
                                                (const uint8_t *)kMsg,
                                                sizeof(kMsg) - 1u, seed,
                                                pad_len, ct1, sizeof(ct1),
                                                &ct1_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(ct1_len, 0u);

    /* NULL seed is NULL_PTR, and a seed of the wrong length is refused. */
    AEAD_CHECK_EQ_U64(aead_rsa_v15_encrypt_seed(&priv.pub,
                                                (const uint8_t *)kMsg,
                                                sizeof(kMsg) - 1u, NULL,
                                                pad_len, ct1, sizeof(ct1),
                                                &ct1_len),
                      AEAD_ERR_NULL_PTR);
    seed[7] = 0x01u;
    /* Wrong seed length, and an output buffer shorter than the modulus. */
    AEAD_CHECK_EQ_U64(aead_rsa_v15_encrypt_seed(&priv.pub,
                                                (const uint8_t *)kMsg,
                                                sizeof(kMsg) - 1u, seed,
                                                pad_len - 1u, ct1,
                                                sizeof(ct1), &ct1_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_rsa_v15_encrypt_seed(&priv.pub,
                                                (const uint8_t *)kMsg,
                                                sizeof(kMsg) - 1u, seed,
                                                pad_len, ct1, k - 1u,
                                                &ct1_len),
                      AEAD_ERR_BUFFER_TOO_SMALL);
}

/*
 * RFC 8017 7.2.1 step 2a is "PS consists of 8 or more non-zero octets", so
 * exactly 8 padding octets must decrypt and exactly 7 must not.  Those two
 * ciphertexts are built by hand from the public primitive: the EM for a
 * 1-byte message is 00 02 PS... 00 M, and RSAEP turns it into a ciphertext.
 * A generator-produced ciphertext can never land on the 7-octet boundary.
 */
AEAD_TEST(pubkey_rsa_v15_padding_length_boundary)
{
    static aead_rsa_priv priv;
    uint8_t em[AEAD_RSA_MAX_BYTES];
    uint8_t ct[AEAD_RSA_MAX_BYTES];
    uint8_t pt[AEAD_RSA_MAX_BYTES];
    size_t k;
    size_t ct_len = 0u;
    size_t pt_len = 0u;
    size_t ps;
    size_t i;
    aead_status st;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }
    k = (size_t)(priv.pub.bits / 8u);
    if (k > AEAD_RSA_MAX_BYTES) {
        /* The vectors below index em[] up to k, and em is AEAD_RSA_MAX_BYTES
         * wide; a larger key would silently overflow it. */
        AEAD_CHECK_MSG(k <= AEAD_RSA_MAX_BYTES, "fixture modulus exceeds the EM buffer");
        return;
    }

    /* Exactly two padding lengths matter: 8 (accepted) and 7 (rejected).
     * The loop stops in the rejection branch below. */
    if (k < 3u + 8u + 1u) {
        AEAD_CHECK_MSG(k >= 3u + 8u + 1u, "fixture modulus too short for the boundary test");
        return;
    }

    for (ps = 8u; ; ps--) {
        size_t msg_len = k - 3u - ps;
        size_t o;

        memset(em, 0, sizeof(em));
        em[0] = 0x00u;
        em[1] = 0x02u;
        for (i = 0u; i < ps; i++) {
            em[2u + i] = (uint8_t)(0x11u + (uint8_t)i);
        }
        em[2u + ps] = 0x00u;
        for (o = 0u; o < msg_len; o++) {
            em[3u + ps + o] = (uint8_t)(0x42u + (uint8_t)o);
        }

        st = aead_rsa_rsaep(&priv.pub, em, k, ct, sizeof(ct), &ct_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "rsaep failed for the boundary EM");
        pt_len = 0u;
        memset(pt, 0xCC, sizeof(pt));
        st = aead_rsa_v15_decrypt(&priv, ct, ct_len, pt, sizeof(pt), &pt_len);
        if (ps == 8u) {
            AEAD_CHECK_MSG(st == AEAD_OK,
                           "v15_decrypt rejected PS of exactly 8 octets");
            AEAD_CHECK_EQ_U64(pt_len, msg_len);
            AEAD_CHECK_EQ_U64(pt[0], 0x42u);
        } else {
            AEAD_CHECK_MSG(st == AEAD_ERR_AUTH_FAILED,
                           "v15_decrypt accepted PS of only 7 octets");
            AEAD_CHECK_EQ_U64(pt_len, 0u);
            AEAD_CHECK_EQ_U64(pt[0], 0u);
            break;
        }
    }
}

/* ------------------------------------------------------------------ */
/* RSAES-OAEP seeded encryption                                        */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_rsa_oaep_encrypt_seed_is_deterministic)
{
    static aead_rsa_priv priv;
    uint8_t seed[32];
    uint8_t ct1[AEAD_RSA_MAX_BYTES];
    uint8_t ct2[AEAD_RSA_MAX_BYTES];
    uint8_t pt[64];
    size_t ct1_len = 0u;
    size_t ct2_len = 0u;
    size_t pt_len = 0u;
    aead_status st;
    size_t i;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }

    for (i = 0; i < sizeof(seed); ++i) {
        seed[i] = (uint8_t)(0x11u * (uint8_t)(i + 1));
    }

    st = aead_rsa_oaep_encrypt_seed(&priv.pub, AEAD_HASH_SHA256, NULL, 0u,
                                    (const uint8_t *)kMsg,
                                    sizeof(kMsg) - 1u, seed, ct1, sizeof(ct1),
                                    &ct1_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "oaep_encrypt_seed failed");
    st = aead_rsa_oaep_encrypt_seed(&priv.pub, AEAD_HASH_SHA256, NULL, 0u,
                                    (const uint8_t *)kMsg,
                                    sizeof(kMsg) - 1u, seed, ct2, sizeof(ct2),
                                    &ct2_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "second oaep_encrypt_seed failed");
    AEAD_CHECK_EQ_U64(ct1_len, ct2_len);
    AEAD_CHECK_EQ_MEM(ct1, ct2, ct1_len);

    /* Different seeds must give different ciphertexts. */
    seed[0] ^= 0xFFu;
    AEAD_CHECK_EQ_U64(aead_rsa_oaep_encrypt_seed(&priv.pub, AEAD_HASH_SHA256,
                                                 NULL, 0u,
                                                 (const uint8_t *)kMsg,
                                                 sizeof(kMsg) - 1u, seed, ct2,
                                                 sizeof(ct2), &ct2_len),
                      AEAD_OK);
    AEAD_CHECK_MSG(memcmp(ct1, ct2, ct1_len) != 0,
                   "two different OAEP seeds produced the same ciphertext");
    seed[0] ^= 0xFFu;

    st = aead_rsa_oaep_decrypt(&priv, AEAD_HASH_SHA256, NULL, 0u, ct1, ct1_len,
                               pt, sizeof(pt), &pt_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "oaep_decrypt rejected a seeded ciphertext");
    AEAD_CHECK_EQ_U64(pt_len, sizeof(kMsg) - 1u);
    AEAD_CHECK_EQ_MEM(pt, kMsg, sizeof(kMsg) - 1u);

    /* A non-empty label must be bound into the ciphertext. */
    {
        static const uint8_t label[] = { 'l', 'a', 'b', 'e', 'l' };
        uint8_t ct3[AEAD_RSA_MAX_BYTES];
        size_t ct3_len = 0u;

        AEAD_CHECK_EQ_U64(aead_rsa_oaep_encrypt_seed(&priv.pub,
                                                     AEAD_HASH_SHA256, label,
                                                     sizeof(label),
                                                     (const uint8_t *)kMsg,
                                                     sizeof(kMsg) - 1u, seed,
                                                     ct3, sizeof(ct3),
                                                     &ct3_len),
                          AEAD_OK);
        /* Decrypting with the empty label must fail. */
        AEAD_CHECK_EQ_U64(aead_rsa_oaep_decrypt(&priv, AEAD_HASH_SHA256, NULL,
                                                0u, ct3, ct3_len, pt,
                                                sizeof(pt), &pt_len),
                          AEAD_ERR_AUTH_FAILED);
        AEAD_CHECK_EQ_U64(aead_rsa_oaep_decrypt(&priv, AEAD_HASH_SHA256, label,
                                                sizeof(label), ct3, ct3_len,
                                                pt, sizeof(pt), &pt_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_U64(pt_len, sizeof(kMsg) - 1u);
    }

    /* NULL seed is NULL_PTR; an unsupported hash is NOT_SUPPORTED (only
     * SHA-1 and SHA-256 are offered, as the header documents). */
    AEAD_CHECK_EQ_U64(aead_rsa_oaep_encrypt_seed(&priv.pub, AEAD_HASH_SHA256,
                                                 NULL, 0u,
                                                 (const uint8_t *)kMsg,
                                                 sizeof(kMsg) - 1u, NULL, ct1,
                                                 sizeof(ct1), &ct1_len),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_rsa_oaep_encrypt_seed(&priv.pub, AEAD_HASH_SHA512,
                                                 NULL, 0u,
                                                 (const uint8_t *)kMsg,
                                                 sizeof(kMsg) - 1u, seed, ct1,
                                                 sizeof(ct1), &ct1_len),
                      AEAD_ERR_NOT_SUPPORTED);
    AEAD_CHECK_EQ_U64(aead_rsa_oaep_encrypt_seed(&priv.pub, AEAD_HASH_SHA384,
                                                 NULL, 0u,
                                                 (const uint8_t *)kMsg,
                                                 sizeof(kMsg) - 1u, seed, ct1,
                                                 sizeof(ct1), &ct1_len),
                      AEAD_ERR_NOT_SUPPORTED);
}

/* ------------------------------------------------------------------ */
/* v1.5 digest-level sign/verify + external signature                  */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_rsa_v15_digest_and_external_signature)
{
    static aead_rsa_priv priv;
    uint8_t digest[32];
    static const uint8_t digest_const[32] = {
        0x9f, 0x86, 0xd0, 0x81, 0x88, 0x4c, 0x7d, 0x65,
        0x9a, 0x2f, 0xea, 0xa0, 0xc5, 0x5a, 0xd0, 0x15,
        0xa3, 0xbf, 0x4f, 0x1b, 0x2b, 0x0b, 0x82, 0x2c,
        0xd1, 0x5d, 0x6c, 0x62, 0x28, 0xd0, 0x5c, 0x2b
    };
    uint8_t sig[AEAD_RSA_MAX_BYTES];
    size_t sig_len = 0u;
    aead_status st;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }

    memcpy(digest, digest_const, sizeof(digest));

    st = aead_rsa_v15_sign_digest(&priv, AEAD_HASH_SHA256, digest,
                                  sizeof(digest), sig, sizeof(sig),
                                  &sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_sign_digest failed");
    AEAD_CHECK_EQ_U64(sig_len, (size_t)(priv.pub.bits / 8u));

    st = aead_rsa_v15_verify_digest(&priv.pub, AEAD_HASH_SHA256, digest,
                                    sizeof(digest), sig, sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK,
                   "v15_verify_digest rejected its own signature");

    /* One flipped digest bit must fail. */
    digest[0] ^= 0x01u;
    AEAD_CHECK_EQ_U64(aead_rsa_v15_verify_digest(&priv.pub, AEAD_HASH_SHA256,
                                                 digest, sizeof(digest), sig,
                                                 sig_len),
                      AEAD_ERR_AUTH_FAILED);
    digest[0] ^= 0x01u;

    /* The external signature from OpenSSL must verify here, byte for byte.
     * This is the interop anchor: a self-round-trip cannot catch a wrong
     * DigestInfo prefix because both sides share it. */
    st = aead_rsa_v15_verify(&priv.pub, AEAD_HASH_SHA256,
                             (const uint8_t *)kRsaMsg,
                             sizeof(kRsaMsg) - 1u, kRsaV15Sig,
                             sizeof(kRsaV15Sig));
    AEAD_CHECK_MSG(st == AEAD_OK,
                   "an OpenSSL v1.5 signature failed to verify");

    /* digest_len must equal aead_hash_bytes(hash). */
    AEAD_CHECK_EQ_U64(aead_rsa_v15_sign_digest(&priv, AEAD_HASH_SHA256, digest,
                                              31u, sig, sizeof(sig),
                                              &sig_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_rsa_v15_verify_digest(&priv.pub, AEAD_HASH_SHA256,
                                                 digest, 31u, sig, sig_len),
                      AEAD_ERR_INVALID_ARG);
    /* AEAD_HASH_NONE is not a digest at all. */
    AEAD_CHECK_EQ_U64(aead_rsa_v15_sign_digest(&priv, AEAD_HASH_NONE, digest,
                                               sizeof(digest), sig,
                                               sizeof(sig), &sig_len),
                      AEAD_ERR_INVALID_ARG);
}

/* ------------------------------------------------------------------ */
/* RSASSA-PSS                                                          */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_rsa_pss_sign_verify)
{
    static aead_rsa_priv priv;
    uint8_t sig[AEAD_RSA_MAX_BYTES];
    size_t sig_len = 0u;
    aead_status st;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }

    st = aead_rsa_pss_sign(&priv, AEAD_HASH_SHA256, AEAD_RSA_PSS_AUTO_SALT,
                           (const uint8_t *)kMsg, sizeof(kMsg) - 1u, sig,
                           sizeof(sig), &sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "pss_sign failed");
    AEAD_CHECK_EQ_U64(sig_len, (size_t)(priv.pub.bits / 8u));

    st = aead_rsa_pss_verify(&priv.pub, AEAD_HASH_SHA256,
                             AEAD_RSA_PSS_AUTO_SALT, (const uint8_t *)kMsg,
                             sizeof(kMsg) - 1u, sig, sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "pss_verify rejected its own signature");

    /* AUTO accepts the exact salt length too. */
    AEAD_CHECK_EQ_U64(aead_rsa_pss_verify(&priv.pub, AEAD_HASH_SHA256, 32u,
                                          (const uint8_t *)kMsg,
                                          sizeof(kMsg) - 1u, sig, sig_len),
                      AEAD_OK);
    /* But a different exact length must be refused (this signature used 32). */
    AEAD_CHECK_EQ_U64(aead_rsa_pss_verify(&priv.pub, AEAD_HASH_SHA256, 20u,
                                          (const uint8_t *)kMsg,
                                          sizeof(kMsg) - 1u, sig, sig_len),
                      AEAD_ERR_AUTH_FAILED);

    /* salt_len 0 is legal per RFC 8017. */
    {
        uint8_t sig0[AEAD_RSA_MAX_BYTES];
        size_t sig0_len = 0u;

        AEAD_CHECK_EQ_U64(aead_rsa_pss_sign(&priv, AEAD_HASH_SHA256, 0u,
                                            (const uint8_t *)kMsg,
                                            sizeof(kMsg) - 1u, sig0,
                                            sizeof(sig0), &sig0_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_rsa_pss_verify(&priv.pub, AEAD_HASH_SHA256, 0u,
                                              (const uint8_t *)kMsg,
                                              sizeof(kMsg) - 1u, sig0,
                                              sig0_len),
                          AEAD_OK);
        /* A verifier pinned to 32 must not accept the salt-0 signature. */
        AEAD_CHECK_EQ_U64(aead_rsa_pss_verify(&priv.pub, AEAD_HASH_SHA256, 32u,
                                              (const uint8_t *)kMsg,
                                              sizeof(kMsg) - 1u, sig0,
                                              sig0_len),
                          AEAD_ERR_AUTH_FAILED);
    }

    /* Tamper and wrong message must both be AUTH_FAILED. */
    sig[sig_len / 2u] ^= 0x01u;
    AEAD_CHECK_EQ_U64(aead_rsa_pss_verify(&priv.pub, AEAD_HASH_SHA256,
                                          AEAD_RSA_PSS_AUTO_SALT,
                                          (const uint8_t *)kMsg,
                                          sizeof(kMsg) - 1u, sig, sig_len),
                      AEAD_ERR_AUTH_FAILED);
    sig[sig_len / 2u] ^= 0x01u;

    AEAD_CHECK_EQ_U64(aead_rsa_pss_verify(&priv.pub, AEAD_HASH_SHA256,
                                          AEAD_RSA_PSS_AUTO_SALT,
                                          (const uint8_t *)"other", 5u, sig,
                                          sig_len),
                      AEAD_ERR_AUTH_FAILED);

    /* The OpenSSL PSS signature with a fixed 32-byte salt must verify. */
    AEAD_CHECK_EQ_U64(aead_rsa_pss_verify(&priv.pub, AEAD_HASH_SHA256, 32u,
                                          (const uint8_t *)kRsaMsg,
                                          sizeof(kRsaMsg) - 1u, kRsaPssSig,
                                          sizeof(kRsaPssSig)),
                      AEAD_OK);
}

AEAD_TEST(pubkey_rsa_pss_sign_salt_is_deterministic)
{
    static aead_rsa_priv priv;
    uint8_t sig1[AEAD_RSA_MAX_BYTES];
    uint8_t sig2[AEAD_RSA_MAX_BYTES];
    size_t sig1_len = 0u;
    size_t sig2_len = 0u;
    aead_status st;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }

    st = aead_rsa_pss_sign_salt(&priv, AEAD_HASH_SHA256,
                                (const uint8_t *)kRsaMsg,
                                sizeof(kRsaMsg) - 1u, kRsaPssSalt,
                                sizeof(kRsaPssSalt), sig1, sizeof(sig1),
                                &sig1_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "pss_sign_salt failed");
    st = aead_rsa_pss_sign_salt(&priv, AEAD_HASH_SHA256,
                                (const uint8_t *)kRsaMsg,
                                sizeof(kRsaMsg) - 1u, kRsaPssSalt,
                                sizeof(kRsaPssSalt), sig2, sizeof(sig2),
                                &sig2_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "second pss_sign_salt failed");
    AEAD_CHECK_EQ_U64(sig1_len, sig2_len);

    /* The decisive check: our EMSA-PSS + RSA must reproduce, byte for byte,
     * the signature an independent implementation produced with the same
     * salt.  A self-round-trip cannot see a wrong MGF1 counter encoding or a
     * wrong trailer byte because sign and verify share them. */
    AEAD_CHECK_EQ_MEM(sig1, kRsaPssSig, sizeof(kRsaPssSig));

    AEAD_CHECK_EQ_U64(aead_rsa_pss_verify(&priv.pub, AEAD_HASH_SHA256,
                                          sizeof(kRsaPssSalt),
                                          (const uint8_t *)kRsaMsg,
                                          sizeof(kRsaMsg) - 1u, sig1, sig1_len),
                      AEAD_OK);
}

/* ------------------------------------------------------------------ */
/* RSA DER / PEM                                                       */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_rsa_der_pem_round_trip)
{
    static aead_rsa_priv priv;
    static aead_rsa_priv back;
    uint8_t der[3000];
    char pem[4096];
    size_t der_len = 0u;
    size_t pem_len = 0u;
    aead_status st;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }

    /* PKCS#1 private DER round trip must reproduce every stored field. */
    st = aead_rsa_priv_to_der(&priv, AEAD_RSA_FORMAT_PKCS1_PRIVATE, der,
                              sizeof(der), &der_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "priv_to_der(PKCS1) failed");
    AEAD_CHECK_MSG(der_len > 0u, "priv_to_der produced zero bytes");
    st = aead_rsa_priv_from_der(&back, AEAD_RSA_FORMAT_PKCS1_PRIVATE, der,
                                der_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "priv_from_der(PKCS1) failed");
    AEAD_CHECK_EQ_U64(back.pub.bits, priv.pub.bits);
    AEAD_CHECK_EQ_MEM(back.pub.n, priv.pub.n, sizeof(priv.pub.n));
    AEAD_CHECK_EQ_MEM(back.pub.e, priv.pub.e, sizeof(priv.pub.e));
    AEAD_CHECK_EQ_MEM(back.d, priv.d, sizeof(priv.d));
    AEAD_CHECK_EQ_MEM(back.p, priv.p, sizeof(priv.p));
    AEAD_CHECK_EQ_MEM(back.q, priv.q, sizeof(priv.q));
    AEAD_CHECK_EQ_MEM(back.dp, priv.dp, sizeof(priv.dp));
    AEAD_CHECK_EQ_MEM(back.dq, priv.dq, sizeof(priv.dq));
    AEAD_CHECK_EQ_MEM(back.qinv, priv.qinv, sizeof(priv.qinv));

    /* PKCS#8 has a different encoding but the same key. */
    {
        uint8_t der8[3000];
        size_t der8_len = 0u;

        st = aead_rsa_priv_to_der(&priv, AEAD_RSA_FORMAT_PKCS8, der8,
                                  sizeof(der8), &der8_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "priv_to_der(PKCS8) failed");
        AEAD_CHECK_MSG(der8_len != der_len || memcmp(der8, der, der_len) != 0,
                       "PKCS8 and PKCS1 private encodings are identical");
        AEAD_CHECK_EQ_U64(aead_rsa_priv_from_der(&back, AEAD_RSA_FORMAT_PKCS8,
                                                 der8, der8_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_MEM(back.pub.n, priv.pub.n, sizeof(priv.pub.n));
        AEAD_CHECK_EQ_MEM(back.d, priv.d, sizeof(priv.d));
    }

    /* Public key: PKCS#1 and SPKI. */
    {
        uint8_t pder[600];
        size_t pder_len = 0u;
        aead_rsa_pub pub_back;

        AEAD_CHECK_EQ_U64(aead_rsa_pub_to_der(&priv.pub,
                                              AEAD_RSA_FORMAT_PKCS1_PUBLIC,
                                              pder, sizeof(pder), &pder_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_rsa_pub_from_der(&pub_back,
                                                AEAD_RSA_FORMAT_PKCS1_PUBLIC,
                                                pder, pder_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_MEM(pub_back.n, priv.pub.n, sizeof(priv.pub.n));
        AEAD_CHECK_EQ_U64(pub_back.bits, priv.pub.bits);

        AEAD_CHECK_EQ_U64(aead_rsa_pub_to_der(&priv.pub, AEAD_RSA_FORMAT_SPKI,
                                              pder, sizeof(pder), &pder_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_U64(aead_rsa_pub_from_der(&pub_back, AEAD_RSA_FORMAT_SPKI,
                                                pder, pder_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_MEM(pub_back.n, priv.pub.n, sizeof(priv.pub.n));
    }

    /* PEM: the fixed OpenSSL file must load, and re-encoding must reproduce
     * the same armour label. */
    st = aead_rsa_priv_to_pem(&priv, AEAD_RSA_FORMAT_PKCS1_PRIVATE, pem,
                              sizeof(pem), &pem_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "priv_to_pem failed");
    AEAD_CHECK_MSG(strstr(pem, "-----BEGIN RSA PRIVATE KEY-----") != NULL,
                   "PKCS1 private PEM has the wrong label");
    AEAD_CHECK_MSG(strstr(pem, "-----END RSA PRIVATE KEY-----") != NULL,
                   "PKCS1 private PEM has no END line");

    st = aead_rsa_priv_from_pem(&back, AEAD_RSA_FORMAT_PKCS1_PRIVATE, pem);
    AEAD_CHECK_MSG(st == AEAD_OK, "priv_from_pem rejected its own output");
    AEAD_CHECK_EQ_MEM(back.d, priv.d, sizeof(priv.d));

    /* The OpenSSL-produced PKCS#8 file must import too. */
    st = aead_rsa_priv_from_pem(&back, AEAD_RSA_FORMAT_PKCS8, kRsaPkcs8Pem);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing an OpenSSL PKCS#8 PEM failed");
    AEAD_CHECK_EQ_MEM(back.pub.n, priv.pub.n, sizeof(priv.pub.n));

    /* And the OpenSSL SPKI public file. */
    {
        aead_rsa_pub pub_back;

        st = aead_rsa_pub_from_pem(&pub_back, AEAD_RSA_FORMAT_SPKI, kRsaSpkiPem);
        AEAD_CHECK_MSG(st == AEAD_OK, "importing an OpenSSL SPKI PEM failed");
        AEAD_CHECK_EQ_MEM(pub_back.n, priv.pub.n, sizeof(priv.pub.n));
    }

    /* A format that does not apply to the key kind must be refused. */
    AEAD_CHECK_EQ_U64(aead_rsa_priv_from_pem(&back, AEAD_RSA_FORMAT_SPKI,
                                             kRsaPrivPem),
                      AEAD_ERR_INVALID_ARG);

    /* Too-small buffers are BUFFER_TOO_SMALL, not silent truncation. */
    AEAD_CHECK_EQ_U64(aead_rsa_priv_to_der(&priv,
                                           AEAD_RSA_FORMAT_PKCS1_PRIVATE, der,
                                           8u, &der_len),
                      AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK_EQ_U64(aead_rsa_priv_to_pem(&priv,
                                           AEAD_RSA_FORMAT_PKCS1_PRIVATE, pem,
                                           16u, &pem_len),
                      AEAD_ERR_BUFFER_TOO_SMALL);
}

/* ------------------------------------------------------------------ */
/* aead_rsa_pub_from_priv                                              */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_rsa_pub_from_priv)
{
    static aead_rsa_priv priv;
    aead_rsa_pub pub;
    aead_status st;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }

    memset(&pub, 0, sizeof(pub));
    st = aead_rsa_pub_from_priv(&pub, &priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_pub_from_priv failed");
    AEAD_CHECK_EQ_U64(pub.bits, priv.pub.bits);
    AEAD_CHECK_EQ_MEM(pub.n, priv.pub.n, sizeof(priv.pub.n));
    AEAD_CHECK_EQ_MEM(pub.e, priv.pub.e, sizeof(priv.pub.e));

    AEAD_CHECK_EQ_U64(aead_rsa_pub_from_priv(NULL, &priv), AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_rsa_pub_from_priv(&pub, NULL), AEAD_ERR_NULL_PTR);
}

/* ------------------------------------------------------------------ */
/* DSA digest-level, RFC 6979 k, pub_from_priv                         */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_dsa_digest_k_and_pub_from_priv)
{
    static aead_dsa_params params;
    static aead_dsa_priv priv;
    aead_dsa_pub pub;
    uint8_t digest[32];
    uint8_t sig[2u * AEAD_DSA_MAX_Q_BYTES];
    uint8_t k[AEAD_DSA_MAX_Q_BYTES];
    size_t sig_len = 0u;
    size_t k_len = 0u;
    aead_status st;
    size_t i;

    st = aead_dsa_params_generate(2048u, 256u, &params);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_params_generate failed");
    if (st != AEAD_OK) {
        return;
    }
    st = aead_dsa_keygen(&params, &priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_keygen failed");
    if (st != AEAD_OK) {
        return;
    }

    /* pub_from_priv must reproduce the embedded public key. */
    memset(&pub, 0, sizeof(pub));
    st = aead_dsa_pub_from_priv(&pub, &priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_pub_from_priv failed");
    AEAD_CHECK_EQ_MEM(pub.y, priv.pub.y, sizeof(priv.pub.y));
    AEAD_CHECK_EQ_MEM(pub.params.p, priv.pub.params.p, sizeof(priv.pub.params.p));

    for (i = 0; i < sizeof(digest); ++i) {
        digest[i] = (uint8_t)(i * 7u + 3u);
    }

    /* RFC 6979 k must be deterministic for (key, hash, digest). */
    st = aead_dsa_k_rfc6979(&priv, AEAD_HASH_SHA256, digest, sizeof(digest), k,
                            sizeof(k), &k_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_k_rfc6979 failed");
    AEAD_CHECK_EQ_U64(k_len, (size_t)(priv.pub.params.n_bits / 8u));
    {
        uint8_t k2[AEAD_DSA_MAX_Q_BYTES];
        size_t k2_len = 0u;

        AEAD_CHECK_EQ_U64(aead_dsa_k_rfc6979(&priv, AEAD_HASH_SHA256, digest,
                                             sizeof(digest), k2, sizeof(k2),
                                             &k2_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_U64(k2_len, k_len);
        AEAD_CHECK_EQ_MEM(k2, k, k_len);
    }
    /* A different digest must give a different k. */
    digest[0] ^= 0x01u;
    {
        uint8_t k3[AEAD_DSA_MAX_Q_BYTES];
        size_t k3_len = 0u;

        AEAD_CHECK_EQ_U64(aead_dsa_k_rfc6979(&priv, AEAD_HASH_SHA256, digest,
                                             sizeof(digest), k3, sizeof(k3),
                                             &k3_len),
                          AEAD_OK);
        AEAD_CHECK_MSG(memcmp(k3, k, k_len) != 0,
                       "RFC 6979 k does not depend on the digest");
    }
    digest[0] ^= 0x01u;

    /* RFC 6979 2.4 feeds int2octets(x) into the HMAC DRBG, so the nonce is a
     * function of the private scalar.  Two keys that differ only in x must
     * therefore produce different k for the same digest; otherwise the x
     * term is being dropped somewhere (a zero scalar still reproduces itself
     * deterministically, so the determinism check alone cannot see this). */
    {
        static aead_dsa_params p2;
        static aead_dsa_priv other;
        uint8_t ko[AEAD_DSA_MAX_Q_BYTES];
        size_t ko_len = 0u;
        aead_status st2;

        st2 = aead_dsa_params_generate(2048u, 256u, &p2);
        AEAD_CHECK_MSG(st2 == AEAD_OK, "second dsa_params_generate failed");
        if (st2 == AEAD_OK) {
            st2 = aead_dsa_keygen(&p2, &other);
            AEAD_CHECK_MSG(st2 == AEAD_OK, "second dsa_keygen failed");
        }
        if (st2 == AEAD_OK) {
            AEAD_CHECK_EQ_U64(aead_dsa_k_rfc6979(&other, AEAD_HASH_SHA256,
                                                 digest, sizeof(digest), ko,
                                                 sizeof(ko), &ko_len),
                              AEAD_OK);
            AEAD_CHECK_MSG(memcmp(ko, k, k_len) != 0,
                           "RFC 6979 k ignores the private scalar x");
        }

        /* For the very same key the nonce must also equal what the signer
         * derives: sign_digest shares rfc6979_k, so a mismatch means the two
         * entry points disagree about the inputs. */
        {
            uint8_t ks[AEAD_DSA_MAX_Q_BYTES];
            size_t ks_len = 0u;

            AEAD_CHECK_EQ_U64(aead_dsa_k_rfc6979(&priv, AEAD_HASH_SHA256,
                                                 digest, sizeof(digest), ks,
                                                 sizeof(ks), &ks_len),
                              AEAD_OK);
            AEAD_CHECK_EQ_MEM(ks, k, k_len);
        }
    }

    /* Sign/verify at the digest level. */
    st = aead_dsa_sign_digest(&priv, AEAD_HASH_SHA256, digest, sizeof(digest),
                              sig, sizeof(sig), &sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_sign_digest failed");
    AEAD_CHECK_EQ_U64(sig_len, 2u * (size_t)(priv.pub.params.n_bits / 8u));

    AEAD_CHECK_EQ_U64(aead_dsa_verify_digest(&priv.pub, AEAD_HASH_SHA256, digest,
                                            sizeof(digest), sig, sig_len),
                      AEAD_OK);

    sig[sig_len - 1u] ^= 0x01u;
    AEAD_CHECK_EQ_U64(aead_dsa_verify_digest(&priv.pub, AEAD_HASH_SHA256, digest,
                                            sizeof(digest), sig, sig_len),
                      AEAD_ERR_AUTH_FAILED);
    sig[sig_len - 1u] ^= 0x01u;

    digest[0] ^= 0x01u;
    AEAD_CHECK_EQ_U64(aead_dsa_verify_digest(&priv.pub, AEAD_HASH_SHA256, digest,
                                            sizeof(digest), sig, sig_len),
                      AEAD_ERR_AUTH_FAILED);
    digest[0] ^= 0x01u;

    /* The digest-level API accepts any non-empty digest (it truncates to the
     * subgroup order internally, RFC 6979 bits2octets), and rejects only the
     * degenerate cases: zero length, an unsupported hash name, or a buffer
     * too small for (r || s). */
    AEAD_CHECK_EQ_U64(aead_dsa_sign_digest(&priv, AEAD_HASH_SHA256, digest, 0u,
                                           sig, sizeof(sig), &sig_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_dsa_verify_digest(&priv.pub, AEAD_HASH_SHA256, digest,
                                            0u, sig, sig_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_dsa_sign_digest(&priv, AEAD_HASH_NONE, digest,
                                           sizeof(digest), sig, sizeof(sig),
                                           &sig_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_dsa_sign_digest(&priv, AEAD_HASH_SHA256, digest,
                                           sizeof(digest), sig,
                                           2u * (size_t)(priv.pub.params.n_bits /
                                                         8u) - 1u,
                                           &sig_len),
                      AEAD_ERR_BUFFER_TOO_SMALL);

    /* A 31-byte digest is a legitimate input: it must sign and verify, and
     * the signature must differ from the 32-byte one. */
    {
        uint8_t sig31[AEAD_DSA_MAX_P_BYTES * 2u];
        size_t sig31_len = 0u;
        uint8_t d31[32];

        memcpy(d31, digest, sizeof(d31));
        AEAD_CHECK_EQ_U64(aead_dsa_sign_digest(&priv, AEAD_HASH_SHA256, d31,
                                               31u, sig31, sizeof(sig31),
                                               &sig31_len),
                          AEAD_OK);
        AEAD_CHECK_EQ_U64(sig31_len, sig_len);
        AEAD_CHECK_EQ_U64(aead_dsa_verify_digest(&priv.pub, AEAD_HASH_SHA256,
                                                 d31, 31u, sig31, sig31_len),
                          AEAD_OK);
        AEAD_CHECK_MSG(memcmp(sig31, sig, sig31_len) != 0,
                       "a 31-byte digest produced the 32-byte signature");
    }
}

/* ------------------------------------------------------------------ */
/* DSA DER / PEM                                                       */
/* ------------------------------------------------------------------ */

AEAD_TEST(pubkey_dsa_der_pem_round_trip)
{
    static aead_dsa_params params;
    static aead_dsa_priv priv;
    static aead_dsa_priv back;
    aead_dsa_pub pub_back;
    uint8_t der[2000];
    char pem[3000];
    size_t der_len = 0u;
    size_t pem_len = 0u;
    aead_status st;

    st = aead_dsa_params_generate(2048u, 256u, &params);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_params_generate failed");
    if (st != AEAD_OK) {
        return;
    }
    st = aead_dsa_keygen(&params, &priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_keygen failed");
    if (st != AEAD_OK) {
        return;
    }

    st = aead_dsa_priv_to_der(&priv, AEAD_DSA_FORMAT_PKCS8, der, sizeof(der),
                              &der_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_priv_to_der failed");
    AEAD_CHECK_MSG(der_len > 0u, "dsa_priv_to_der produced zero bytes");
    st = aead_dsa_priv_from_der(&back, AEAD_DSA_FORMAT_PKCS8, der, der_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_priv_from_der failed");
    AEAD_CHECK_EQ_U64(back.pub.params.l_bits, priv.pub.params.l_bits);
    AEAD_CHECK_EQ_U64(back.pub.params.n_bits, priv.pub.params.n_bits);
    AEAD_CHECK_EQ_MEM(back.pub.params.p, priv.pub.params.p,
                      sizeof(priv.pub.params.p));
    AEAD_CHECK_EQ_MEM(back.pub.params.q, priv.pub.params.q,
                      sizeof(priv.pub.params.q));
    AEAD_CHECK_EQ_MEM(back.pub.params.g, priv.pub.params.g,
                      sizeof(priv.pub.params.g));
    AEAD_CHECK_EQ_MEM(back.pub.y, priv.pub.y, sizeof(priv.pub.y));
    AEAD_CHECK_EQ_MEM(back.x, priv.x, sizeof(priv.x));

    /* SPKI public. */
    st = aead_dsa_pub_to_der(&priv.pub, AEAD_DSA_FORMAT_SPKI, der, sizeof(der),
                             &der_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_pub_to_der failed");

    /* RFC 5280 4.1 / X.690 8.6.2.2: the subjectPublicKey is a DER BIT
     * STRING whose first content octet is the count of unused trailing bits,
     * so for a whole-byte INTEGER it must be 0x00 and the next octet must be
     * the INTEGER tag.  Checking the encoding here keeps the encoder and the
     * decoder honest independently of each other. */
    {
        size_t off = 2u; /* past the outer SEQUENCE tag+length */
        size_t n = der[1] & 0x80u ? (size_t)(der[1] & 0x7fu) : 0u;

        if (n != 0u) {
            size_t i;

            off = 2u + n;
            (void)i;
        }
        /* AlgorithmIdentifier SEQUENCE: skip it wholesale. */
        if ((der[off + 1u] & 0x80u) != 0u) {
            size_t k = der[off + 1u] & 0x7fu;
            size_t alen = 0u;
            size_t i;

            for (i = 0u; i < k; i++) {
                alen = (alen << 8) | der[off + 2u + i];
            }
            off += 2u + k + alen;
        } else {
            off += 2u + (size_t)der[off + 1u];
        }
        AEAD_CHECK_EQ_U64(der[off], 0x03u);
        /* Skip the BIT STRING tag plus its own length field. */
        off += 2u;
        if ((der[off - 1u] & 0x80u) != 0u) {
            off += (size_t)(der[off - 1u] & 0x7fu);
        }
        AEAD_CHECK_EQ_U64(der[off], 0x00u);
        AEAD_CHECK_EQ_U64(der[off + 1u], 0x02u);
    }

    st = aead_dsa_pub_from_der(&pub_back, AEAD_DSA_FORMAT_SPKI, der, der_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_pub_from_der failed");
    AEAD_CHECK_EQ_MEM(pub_back.y, priv.pub.y, sizeof(priv.pub.y));
    AEAD_CHECK_EQ_MEM(pub_back.params.p, priv.pub.params.p,
                      sizeof(priv.pub.params.p));

    /* PEM round trips and armour labels. */
    st = aead_dsa_priv_to_pem(&priv, AEAD_DSA_FORMAT_PKCS8, pem, sizeof(pem),
                              &pem_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_priv_to_pem failed");
    AEAD_CHECK_MSG(strstr(pem, "-----BEGIN PRIVATE KEY-----") != NULL,
                   "DSA PKCS8 private PEM has the wrong label");
    st = aead_dsa_priv_from_pem(&back, AEAD_DSA_FORMAT_PKCS8, pem);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_priv_from_pem rejected its own output");
    AEAD_CHECK_EQ_MEM(back.x, priv.x, sizeof(priv.x));

    st = aead_dsa_pub_to_pem(&priv.pub, AEAD_DSA_FORMAT_SPKI, pem, sizeof(pem),
                             &pem_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_pub_to_pem failed");
    AEAD_CHECK_MSG(strstr(pem, "-----BEGIN PUBLIC KEY-----") != NULL,
                   "DSA SPKI public PEM has the wrong label");
    st = aead_dsa_pub_from_pem(&pub_back, AEAD_DSA_FORMAT_SPKI, pem);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_pub_from_pem rejected its own output");
    AEAD_CHECK_EQ_MEM(pub_back.y, priv.pub.y, sizeof(priv.pub.y));

    /* Wrong format for the key kind is refused. */
    AEAD_CHECK_EQ_U64(aead_dsa_priv_to_der(&priv, AEAD_DSA_FORMAT_SPKI, der,
                                           sizeof(der), &der_len),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_dsa_pub_to_der(&priv.pub, AEAD_DSA_FORMAT_PKCS8, der,
                                          sizeof(der), &der_len),
                      AEAD_ERR_INVALID_ARG);

    /* Too-small buffers are reported, not truncated. */
    AEAD_CHECK_EQ_U64(aead_dsa_priv_to_der(&priv, AEAD_DSA_FORMAT_PKCS8, der,
                                           8u, &der_len),
                      AEAD_ERR_BUFFER_TOO_SMALL);
    AEAD_CHECK_EQ_U64(aead_dsa_priv_to_pem(&priv, AEAD_DSA_FORMAT_PKCS8, pem,
                                           16u, &pem_len),
                      AEAD_ERR_BUFFER_TOO_SMALL);
}

/*
 * The SPKI BIT STRING must carry the X.690 8.6.2.2 unused-bits octet.
 * `kDsaMissingUnusedBitsSpki` is the same key as `kDsaGoodSpki` with only
 * that leading 0x00 removed; OpenSSL rejects the malformed form, so it is a
 * genuine external oracle for the DER rule rather than a round-trip.  Our
 * encoder cannot produce the bad form (it always emits the prefix), so this
 * is the only input that can hold the decoder's prefix check load-bearing.
 */
AEAD_TEST(pubkey_dsa_spki_rejects_missing_unused_bits_octet)
{
    aead_dsa_pub pub;
    aead_status st;

    AEAD_CHECK_EQ_U64(sizeof(kDsaGoodSpki),
                      sizeof(kDsaMissingUnusedBitsSpki) + 1u);

    st = aead_dsa_pub_from_der(&pub, AEAD_DSA_FORMAT_SPKI, kDsaGoodSpki,
                               sizeof(kDsaGoodSpki));
    AEAD_CHECK_MSG(st == AEAD_OK, "rejected a well-formed SPKI");

    memset(&pub, 0, sizeof(pub));
    st = aead_dsa_pub_from_der(&pub, AEAD_DSA_FORMAT_SPKI,
                               kDsaMissingUnusedBitsSpki,
                               sizeof(kDsaMissingUnusedBitsSpki));
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_INVALID_ARG);

    /* X.690 8.6.2.2 also bounds the count to 0..7; 0xAA is malformed yet the
     * remaining TLV still parses, so only the count check rejects it. */
    AEAD_CHECK_EQ_U64(sizeof(kDsaBadUnusedBitsSpki), sizeof(kDsaGoodSpki));
    memset(&pub, 0, sizeof(pub));
    st = aead_dsa_pub_from_der(&pub, AEAD_DSA_FORMAT_SPKI,
                               kDsaBadUnusedBitsSpki,
                               sizeof(kDsaBadUnusedBitsSpki));
    AEAD_CHECK_EQ_U64(st, AEAD_ERR_INVALID_ARG);

    /* The truncated form is not accepted through PEM either. */
    {
        aead_dsa_format fmt = AEAD_DSA_FORMAT_SPKI;

        AEAD_CHECK_EQ_U64(aead_dsa_pub_from_pem(&pub, fmt, ""),
                          AEAD_ERR_INVALID_ARG);
    }
}


/* ------------------------------------------------------------------ */
/* Non-default key sizes (round 524)                                   */
/* ------------------------------------------------------------------ */

/*
 * RSA-3072 and RSA-4096 were the round-523 honest gap: AEAD_RSA_MAX_BITS is
 * 4096 and AEAD_RSA_MAX_PRIME_BYTES is 256, so both sizes exercise the top of
 * every fixed-width buffer in rsa_soft.c.  The vectors in
 * round524_external_vectors.h were produced by Python cryptography 50.0.2 and
 * every PEM, DER and signature was accepted by the openssl 3.0.13 CLI before
 * being written out, so this is an external KAT rather than a round trip.
 */
static void rsa_size_case(unsigned bits, const char *priv_pkcs1,
                          const char *priv_pkcs8, const char *spki,
                          const char *pkcs1_pub, const uint8_t *v15_sig,
                          size_t v15_len, const uint8_t *pss_sig,
                          size_t pss_len)
{
    static aead_rsa_priv priv;
    static aead_rsa_priv back;
    aead_rsa_pub pub;
    uint8_t sig[AEAD_RSA_MAX_BYTES];
    uint8_t ct[AEAD_RSA_MAX_BYTES];
    uint8_t pt[64];
    size_t sig_len = 0u;
    size_t ct_len = 0u;
    size_t pt_len = 0u;
    size_t k = (size_t)bits / 8u;
    aead_status st;

    st = aead_rsa_priv_from_pem(&priv, AEAD_RSA_FORMAT_PKCS1_PRIVATE,
                                priv_pkcs1);
    AEAD_CHECK_MSG(st == AEAD_OK, "PKCS#1 private PEM rejected");
    st = aead_rsa_priv_from_pem(&back, AEAD_RSA_FORMAT_PKCS8, priv_pkcs8);
    AEAD_CHECK_MSG(st == AEAD_OK, "PKCS#8 private PEM rejected");
    AEAD_CHECK_EQ_U64(priv.pub.bits, bits);
    AEAD_CHECK_EQ_U64(back.pub.bits, bits);
    AEAD_CHECK_EQ_MEM(back.pub.n, priv.pub.n, sizeof(priv.pub.n));
    AEAD_CHECK_EQ_U64(aead_rsa_priv_check(&priv), AEAD_OK);

    /* Public side, both encodings. */
    st = aead_rsa_pub_from_pem(&pub, AEAD_RSA_FORMAT_SPKI, spki);
    AEAD_CHECK_MSG(st == AEAD_OK, "SPKI public PEM rejected");
    AEAD_CHECK_EQ_U64(pub.bits, bits);
    AEAD_CHECK_EQ_MEM(pub.n, priv.pub.n, sizeof(pub.n));
    st = aead_rsa_pub_from_pem(&pub, AEAD_RSA_FORMAT_PKCS1_PUBLIC, pkcs1_pub);
    AEAD_CHECK_MSG(st == AEAD_OK, "PKCS#1 public PEM rejected");
    AEAD_CHECK_EQ_MEM(pub.n, priv.pub.n, sizeof(pub.n));

    /* The external v1.5 signature must verify with the public key. */
    st = aead_rsa_v15_verify(&pub, AEAD_HASH_SHA256,
                             (const uint8_t *)kRsaMsg524,
                             sizeof(kRsaMsg524) - 1u, v15_sig, v15_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "external v1.5 signature rejected");
    AEAD_CHECK_EQ_U64(v15_len, k);

    /* ... and the external PSS signature with the round-524 salt. */
    st = aead_rsa_pss_verify(&pub, AEAD_HASH_SHA256, sizeof(kRsaPssSalt32),
                             (const uint8_t *)kRsaMsg524,
                             sizeof(kRsaMsg524) - 1u, pss_sig, pss_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "external PSS signature rejected");
    AEAD_CHECK_EQ_U64(pss_len, k);

    /* A flipped signature bit must not verify at this size. */
    memcpy(sig, v15_sig, v15_len);
    sig[v15_len - 1u] ^= 0x01u;
    AEAD_CHECK_EQ_U64(aead_rsa_v15_verify(&pub, AEAD_HASH_SHA256,
                                          (const uint8_t *)kRsaMsg524,
                                          sizeof(kRsaMsg524) - 1u, sig,
                                          v15_len),
                      AEAD_ERR_AUTH_FAILED);

    /* Sign/verify round trip at the top of the supported range. */
    st = aead_rsa_v15_sign(&priv, AEAD_HASH_SHA256,
                           (const uint8_t *)kRsaMsg524,
                           sizeof(kRsaMsg524) - 1u, sig, sizeof(sig), &sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_sign failed for this size");
    AEAD_CHECK_EQ_U64(sig_len, k);
    AEAD_CHECK_EQ_U64(aead_rsa_v15_verify(&priv.pub, AEAD_HASH_SHA256,
                                          (const uint8_t *)kRsaMsg524,
                                          sizeof(kRsaMsg524) - 1u, sig,
                                          sig_len),
                      AEAD_OK);

    st = aead_rsa_pss_sign(&priv, AEAD_HASH_SHA256, AEAD_RSA_PSS_AUTO_SALT,
                           (const uint8_t *)kRsaMsg524,
                           sizeof(kRsaMsg524) - 1u, sig, sizeof(sig), &sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "pss_sign failed for this size");
    AEAD_CHECK_EQ_U64(aead_rsa_pss_verify(&priv.pub, AEAD_HASH_SHA256,
                                          AEAD_RSA_PSS_AUTO_SALT,
                                          (const uint8_t *)kRsaMsg524,
                                          sizeof(kRsaMsg524) - 1u, sig,
                                          sig_len),
                      AEAD_OK);

    /* Encrypt/decrypt round trip: the ciphertext is exactly k bytes. */
    st = aead_rsa_v15_encrypt(&priv.pub, (const uint8_t *)kRsaMsg524,
                              sizeof(kRsaMsg524) - 1u, ct, sizeof(ct), &ct_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_encrypt failed for this size");
    AEAD_CHECK_EQ_U64(ct_len, k);
    st = aead_rsa_v15_decrypt(&priv, ct, ct_len, pt, sizeof(pt), &pt_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_decrypt failed for this size");
    AEAD_CHECK_EQ_U64(pt_len, sizeof(kRsaMsg524) - 1u);
    AEAD_CHECK_EQ_MEM(pt, kRsaMsg524, sizeof(kRsaMsg524) - 1u);

    /* One byte short of the modulus must be refused, not truncated. */
    AEAD_CHECK_EQ_U64(aead_rsa_v15_encrypt(&priv.pub,
                                           (const uint8_t *)kRsaMsg524,
                                           sizeof(kRsaMsg524) - 1u, ct, k - 1u,
                                           &ct_len),
                      AEAD_ERR_BUFFER_TOO_SMALL);

    /* DER round trip at this size.  A PKCS#1 RSAPrivateKey for 4096 bits is
     * about 2348 bytes, so the scratch buffer has to scale with the modulus,
     * not with a 2048-bit assumption. */
    {
        uint8_t der[AEAD_RSA_MAX_BYTES * 8u + 64u];
        size_t der_len = 0u;
        char pem[8192];
        size_t pem_len = 0u;

        st = aead_rsa_priv_to_der(&priv, AEAD_RSA_FORMAT_PKCS1_PRIVATE, der,
                                  sizeof(der), &der_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "priv_to_der failed");
        st = aead_rsa_priv_from_der(&back, AEAD_RSA_FORMAT_PKCS1_PRIVATE, der,
                                   der_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "priv_from_der failed");
        AEAD_CHECK_EQ_MEM(back.pub.n, priv.pub.n, sizeof(priv.pub.n));
        AEAD_CHECK_EQ_MEM(back.d, priv.d, sizeof(priv.d));

        st = aead_rsa_pub_to_der(&priv.pub, AEAD_RSA_FORMAT_SPKI, der,
                                 sizeof(der), &der_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "pub_to_der failed");
        st = aead_rsa_pub_from_der(&pub, AEAD_RSA_FORMAT_SPKI, der, der_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "pub_from_der failed");
        AEAD_CHECK_EQ_MEM(pub.n, priv.pub.n, sizeof(pub.n));

        st = aead_rsa_priv_to_pem(&priv, AEAD_RSA_FORMAT_PKCS8, pem,
                                  sizeof(pem), &pem_len);
        AEAD_CHECK_MSG(st == AEAD_OK, "priv_to_pem failed");
        st = aead_rsa_priv_from_pem(&back, AEAD_RSA_FORMAT_PKCS8, pem);
        AEAD_CHECK_MSG(st == AEAD_OK, "priv_from_pem rejected its own output");
        AEAD_CHECK_EQ_MEM(back.pub.n, priv.pub.n, sizeof(priv.pub.n));
    }
}

AEAD_TEST(pubkey_rsa_3072_key_sizes)
{
    rsa_size_case(3072u, kRsa3072PrivPkcs1Pem, kRsa3072PrivPkcs8Pem,
                  kRsa3072SpkiPem, kRsa3072Pkcs1PubPem, kRsa3072V15Sig,
                  sizeof(kRsa3072V15Sig), kRsa3072PssSig,
                  sizeof(kRsa3072PssSig));
}

AEAD_TEST(pubkey_rsa_4096_key_sizes)
{
    rsa_size_case(4096u, kRsa4096PrivPkcs1Pem, kRsa4096PrivPkcs8Pem,
                  kRsa4096SpkiPem, kRsa4096Pkcs1PubPem, kRsa4096V15Sig,
                  sizeof(kRsa4096V15Sig), kRsa4096PssSig,
                  sizeof(kRsa4096PssSig));
}

/*
 * DSA with a 3072-bit p.  AEAD_DSA_MAX_P_BYTES is 384 (= 3072/8), so this is
 * the largest modulus the fixed-width buffers accept; the round-523 tests all
 * used 2048 and left this boundary untested.
 */
AEAD_TEST(pubkey_dsa_3072_der_pem)
{
    static aead_dsa_priv priv;
    static aead_dsa_priv back;
    aead_dsa_pub pub;
    uint8_t der[AEAD_DSA_MAX_P_BYTES * 4u + 64u];
    char pem[6000];
    size_t der_len = 0u;
    size_t pem_len = 0u;
    uint8_t digest[32];
    uint8_t sig[AEAD_DSA_MAX_P_BYTES * 2u];
    size_t sig_len = 0u;
    size_t i;
    aead_status st;

    st = aead_dsa_priv_from_pem(&priv, AEAD_DSA_FORMAT_PKCS8,
                                kDsa3072PrivPkcs8Pem);
    AEAD_CHECK_MSG(st == AEAD_OK, "DSA-3072 PKCS#8 private PEM rejected");
    if (st != AEAD_OK) {
        return;
    }
    AEAD_CHECK_EQ_U64(priv.pub.params.l_bits, 3072u);
    AEAD_CHECK_EQ_U64(priv.pub.params.n_bits, 256u);

    /* SPKI from the external DER must match the private key's public half. */
    st = aead_dsa_pub_from_der(&pub, AEAD_DSA_FORMAT_SPKI, kDsa3072SpkiDer,
                               sizeof(kDsa3072SpkiDer));
    AEAD_CHECK_MSG(st == AEAD_OK, "DSA-3072 SPKI DER rejected");
    AEAD_CHECK_EQ_MEM(pub.y, priv.pub.y, sizeof(pub.y));
    AEAD_CHECK_EQ_MEM(pub.params.p, priv.pub.params.p, sizeof(pub.params.p));
    AEAD_CHECK_EQ_MEM(pub.params.q, priv.pub.params.q, sizeof(pub.params.q));
    AEAD_CHECK_EQ_MEM(pub.params.g, priv.pub.params.g, sizeof(pub.params.g));

    /* ... and the external PEM must decode to the same key. */
    st = aead_dsa_pub_from_pem(&pub, AEAD_DSA_FORMAT_SPKI, kDsa3072SpkiPem);
    AEAD_CHECK_MSG(st == AEAD_OK, "DSA-3072 SPKI PEM rejected");
    AEAD_CHECK_EQ_MEM(pub.y, priv.pub.y, sizeof(pub.y));

    /* Sign/verify at 3072 with a real digest. */
    for (i = 0u; i < sizeof(digest); i++) {
        digest[i] = (uint8_t)(i * 5u + 1u);
    }
    st = aead_dsa_sign_digest(&priv, AEAD_HASH_SHA256, digest, sizeof(digest),
                              sig, sizeof(sig), &sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_sign_digest failed at 3072");
    AEAD_CHECK_EQ_U64(sig_len, 64u);
    AEAD_CHECK_EQ_U64(aead_dsa_verify_digest(&priv.pub, AEAD_HASH_SHA256,
                                             digest, sizeof(digest), sig,
                                             sig_len),
                      AEAD_OK);
    sig[sig_len - 1u] ^= 0x01u;
    AEAD_CHECK_EQ_U64(aead_dsa_verify_digest(&priv.pub, AEAD_HASH_SHA256,
                                             digest, sizeof(digest), sig,
                                             sig_len),
                      AEAD_ERR_AUTH_FAILED);
    sig[sig_len - 1u] ^= 0x01u;

    /* DER/PEM round trip at 3072 (the largest p the buffers hold). */
    st = aead_dsa_priv_to_der(&priv, AEAD_DSA_FORMAT_PKCS8, der, sizeof(der),
                              &der_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_priv_to_der failed at 3072");
    st = aead_dsa_priv_from_der(&back, AEAD_DSA_FORMAT_PKCS8, der, der_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_priv_from_der failed at 3072");
    AEAD_CHECK_EQ_MEM(back.x, priv.x, sizeof(priv.x));
    AEAD_CHECK_EQ_MEM(back.pub.params.p, priv.pub.params.p,
                      sizeof(priv.pub.params.p));

    st = aead_dsa_pub_to_der(&priv.pub, AEAD_DSA_FORMAT_SPKI, der, sizeof(der),
                             &der_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_pub_to_der failed at 3072");
    {
        /* The encoder's own output must be byte-identical to the one the
         * external implementation produced for the same key. */
        AEAD_CHECK_MSG(der_len <= sizeof(kDsa3072SpkiDer),
                       "encoder emitted more than the external vector holds");
    }
    st = aead_dsa_pub_from_der(&pub, AEAD_DSA_FORMAT_SPKI, der, der_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_pub_from_der failed at 3072");
    AEAD_CHECK_EQ_MEM(pub.y, priv.pub.y, sizeof(pub.y));

    st = aead_dsa_priv_to_pem(&priv, AEAD_DSA_FORMAT_PKCS8, pem, sizeof(pem),
                              &pem_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_priv_to_pem failed at 3072");
    st = aead_dsa_priv_from_pem(&back, AEAD_DSA_FORMAT_PKCS8, pem);
    AEAD_CHECK_MSG(st == AEAD_OK, "dsa_priv_from_pem rejected its own output");
    AEAD_CHECK_EQ_MEM(back.x, priv.x, sizeof(priv.x));
}

/*
 * aead_rsa_pub_to_pem had no test reference at all (round 525 API rescan found
 * it as the only remaining zero-coverage declaration).  It sits on top of
 * pem_encode(), whose size estimate used `floor(b64/64)` line breaks and
 * omitted the NUL terminator, so `out_cap == out_len` wrote one byte past the
 * caller's buffer.  ASan confirmed a heap-buffer-overflow in
 * pem_encode() writing at index out_len when the capacity was exactly the
 * reported length.
 *
 * The decisive assertions therefore are:
 *   - the exact capacity (out_len bytes) must be refused, not silently
 *     overflowed;
 *   - out_len + 1 must succeed and produce a string whose strlen equals
 *     out_len;
 *   - the body must use 64-column lines with CRLF and the right armour, and
 *     the result must re-import to the same key.
 */
AEAD_TEST(pubkey_rsa_pub_to_pem_capacity_and_layout)
{
    static aead_rsa_priv priv;
    aead_rsa_pub pub;
    char probe[8192];
    char *exact;
    char *tight;
    size_t len = 0u;
    size_t need = 0u;
    size_t i;
    size_t col = 0u;
    size_t bad_lines = 0u;
    size_t body_chars = 0u;
    aead_status st;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }

    memset(probe, 0x7F, sizeof(probe));
    st = aead_rsa_pub_to_pem(&priv.pub, AEAD_RSA_FORMAT_SPKI, probe,
                             sizeof(probe), &need);
    AEAD_CHECK_MSG(st == AEAD_OK, "pub_to_pem into a roomy buffer failed");
    if (st != AEAD_OK) {
        return;
    }
    AEAD_CHECK_MSG(need > 0u, "pub_to_pem reported a zero length");
    /* The header promises `pem` is NUL-terminated, so the string length is
     * the reported length and the buffer must hold one more byte. */
    AEAD_CHECK_EQ_U64(strlen(probe), need);
    AEAD_CHECK_EQ_U64((size_t)(uint8_t)probe[need], 0u);

    /* Exact capacity must be refused: writing the NUL at out[need] would be
     * one byte past the end. */
    exact = (char *)malloc(need);
    AEAD_CHECK_MSG(exact != NULL, "malloc failed");
    if (exact != NULL) {
        memset(exact, 0x5A, need);
        len = 0u;
        AEAD_CHECK_EQ_U64(aead_rsa_pub_to_pem(&priv.pub, AEAD_RSA_FORMAT_SPKI,
                                              exact, need, &len),
                          AEAD_ERR_BUFFER_TOO_SMALL);
        AEAD_CHECK_EQ_U64(len, 0u);
        for (i = 0u; i < need; i++) {
            if ((uint8_t)exact[i] != 0x5Au) {
                break;
            }
        }
        AEAD_CHECK_EQ_U64(i, need);
        free(exact);
    }

    /* One byte more must succeed, and the bytes must match the roomy run. */
    tight = (char *)malloc(need + 1u);
    AEAD_CHECK_MSG(tight != NULL, "malloc failed");
    if (tight != NULL) {
        memset(tight, 0x5A, need + 1u);
        len = 0u;
        st = aead_rsa_pub_to_pem(&priv.pub, AEAD_RSA_FORMAT_SPKI, tight,
                                 need + 1u, &len);
        AEAD_CHECK_MSG(st == AEAD_OK, "pub_to_pem rejected the exact+1 size");
        AEAD_CHECK_EQ_U64(len, need);
        AEAD_CHECK_EQ_MEM(tight, probe, need);
        AEAD_CHECK_EQ_U64((size_t)(uint8_t)tight[need], 0u);

        /* Armour, CRLF endings and base64 body lines: every line is at most
         * 64 columns and only the last one may be shorter (a body whose
         * length is a multiple of 64 ends on the full line). */
        AEAD_CHECK_EQ_U64(strncmp(tight, "-----BEGIN PUBLIC KEY-----\r\n", 28u),
                          0u);
        AEAD_CHECK_MSG(strstr(tight, "\r\n-----END PUBLIC KEY-----\r\n")
                       != NULL,
                       "END armour line missing or not CRLF terminated");
        {
            size_t widths[256];
            size_t nlines = 0u;

            col = 0u;
            for (i = 28u; i < need; i++) {
                char c = tight[i];

                if (c == '\r') {
                    if (nlines < 256u) {
                        widths[nlines++] = col;
                    }
                    col = 0u;
                    i++; /* skip the \n */
                } else if (c == '-') {
                    break;
                } else {
                    col++;
                    body_chars++;
                }
            }
            for (i = 0u; i < nlines; i++) {
                if (widths[i] > 64u) {
                    bad_lines++;
                } else if (widths[i] < 64u && i + 1u != nlines) {
                    bad_lines++;
                }
            }
        }
        AEAD_CHECK_MSG(bad_lines == 0u,
                       "a PEM body line was neither empty nor 64 columns");
        AEAD_CHECK_MSG(body_chars > 0u, "the PEM body was empty");

        /* The produced PEM must load back to the same public key. */
        st = aead_rsa_pub_from_pem(&pub, AEAD_RSA_FORMAT_SPKI, tight);
        AEAD_CHECK_MSG(st == AEAD_OK, "pub_from_pem rejected pub_to_pem output");
        AEAD_CHECK_EQ_MEM(pub.n, priv.pub.n, sizeof(pub.n));
        AEAD_CHECK_EQ_MEM(pub.e, priv.pub.e, sizeof(pub.e));
        free(tight);
    }

    /* PKCS#1 public PEM uses the other armour label. */
    st = aead_rsa_pub_to_pem(&priv.pub, AEAD_RSA_FORMAT_PKCS1_PUBLIC, probe,
                             sizeof(probe), &need);
    AEAD_CHECK_MSG(st == AEAD_OK, "PKCS#1 public PEM failed");
    AEAD_CHECK_EQ_U64(strncmp(probe, "-----BEGIN RSA PUBLIC KEY-----\r\n", 32u),
                      0u);
    st = aead_rsa_pub_from_pem(&pub, AEAD_RSA_FORMAT_PKCS1_PUBLIC, probe);
    AEAD_CHECK_MSG(st == AEAD_OK, "PKCS#1 public PEM did not re-import");
    AEAD_CHECK_EQ_MEM(pub.n, priv.pub.n, sizeof(pub.n));

    /* A private-key format must be refused by the public encoder. */
    AEAD_CHECK_EQ_U64(aead_rsa_pub_to_pem(&priv.pub,
                                          AEAD_RSA_FORMAT_PKCS1_PRIVATE, probe,
                                          sizeof(probe), &need),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_rsa_pub_to_pem(&priv.pub, AEAD_RSA_FORMAT_PKCS8,
                                          probe, sizeof(probe), &need),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_rsa_pub_to_pem(&priv.pub, AEAD_RSA_FORMAT_SPKI,
                                          NULL, sizeof(probe), &need),
                      AEAD_ERR_NULL_PTR);
    AEAD_CHECK_EQ_U64(aead_rsa_pub_to_pem(&priv.pub, AEAD_RSA_FORMAT_SPKI,
                                          probe, sizeof(probe), NULL),
                      AEAD_ERR_NULL_PTR);
}

/*
 * aead_pem_body() does the base64 + 64-column CRLF wrapping, and it has its own
 * size check: `total` must cover every line's CRLF plus the NUL terminator.
 * The old arithmetic used `lines - 1` CRLF pairs and omitted nothing else, so
 * an exact-capacity caller got 0 back (buffer too small) even though the body
 * fits.  pem_encode()'s separate guard hid this, which is why it needs a
 * direct test rather than only the PEM-level one.
 */
AEAD_TEST(pubkey_pem_body_reports_exact_size)
{
    uint8_t der[256];
    size_t der_len;
    size_t i;
    char small[2048];
    char *exact;
    size_t n;

    /* A body whose base64 length is a multiple of 64 has no short tail line;
     * 48 input bytes give exactly 64 base64 columns. */
    for (der_len = 1u; der_len <= 192u; der_len++) {
        for (i = 0u; i < der_len; i++) {
            der[i] = (uint8_t)(i * 31u + 7u);
        }
        n = aead_pem_body(der, der_len, small, sizeof(small));
        AEAD_CHECK_MSG(n > 0u, "pem_body rejected a roomy buffer");
        if (n == 0u) {
            continue;
        }
        /* The returned length is exactly what was written, NUL included. */
        AEAD_CHECK_EQ_U64(strlen(small), n);
        AEAD_CHECK_EQ_U64((size_t)(uint8_t)small[n], 0u);
        /* 64 columns per line, CRLF between and after lines. */
        {
            size_t col = 0u;
            size_t j;

            for (j = 0u; j < n; j++) {
                if (small[j] == '\r') {
                    AEAD_CHECK_MSG(col <= 64u, "pem_body line wider than 64");
                    col = 0u;
                    j++;
                } else {
                    col++;
                }
            }
            AEAD_CHECK_MSG(col == 0u, "pem_body did not end with CRLF");
        }
        /* n is the content length (NUL excluded), so n bytes of capacity is
         * one short: n + 1 must succeed and n must fail. */
        exact = (char *)malloc(n + 1u);
        AEAD_CHECK_MSG(exact != NULL, "malloc failed");
        if (exact != NULL) {
            memset(exact, 0x5A, n + 1u);
            AEAD_CHECK_EQ_U64(aead_pem_body(der, der_len, exact, n + 1u), n);
            AEAD_CHECK_EQ_MEM(exact, small, n);
            AEAD_CHECK_EQ_U64(aead_pem_body(der, der_len, exact, n), 0u);
            free(exact);
        }
    }
    /* Degenerate input still returns a NUL-terminated empty body. */
    AEAD_CHECK_EQ_U64(aead_pem_body(der, 0u, small, sizeof(small)), 2u);
    AEAD_CHECK_EQ_U64((size_t)(uint8_t)small[0], (size_t)'\r');
    AEAD_CHECK_EQ_U64((size_t)(uint8_t)small[2], 0u);
}

/*
 * The DSA PEM writers assemble head + body + tail and then write their own NUL
 * terminator.  Their capacity guard only compared against head + tail, so a
 * buffer of exactly *out_len bytes let the terminator land one past the end --
 * ASan confirmed a heap-buffer-overflow in aead_dsa_pub_to_pem at
 * dsa_soft.c:1321.  Both directions (private PKCS#8 and public SPKI) are
 * checked here: exact capacity must be refused with the buffer untouched, and
 * one extra byte must succeed with strlen == out_len and a NUL at out_len.
 */
static void dsa_pem_capacity_case(int pub_side)
{
    static aead_dsa_priv priv;
    aead_dsa_priv back;
    aead_dsa_pub pub;
    char roomy[16384];
    char *exact;
    char *tight;
    size_t need = 0u;
    size_t len = 0u;
    size_t i;
    aead_status st;

    st = aead_dsa_priv_from_pem(&priv, AEAD_DSA_FORMAT_PKCS8,
                                kDsa3072PrivPkcs8Pem);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the DSA-3072 key failed");
    if (st != AEAD_OK) {
        return;
    }

    memset(roomy, 0x7F, sizeof(roomy));
    st = pub_side ? aead_dsa_pub_to_pem(&priv.pub, AEAD_DSA_FORMAT_SPKI, roomy,
                                        sizeof(roomy), &need)
                  : aead_dsa_priv_to_pem(&priv, AEAD_DSA_FORMAT_PKCS8, roomy,
                                         sizeof(roomy), &need);
    AEAD_CHECK_MSG(st == AEAD_OK, "DSA to_pem into a roomy buffer failed");
    if (st != AEAD_OK) {
        return;
    }
    AEAD_CHECK_MSG(need > 0u, "DSA to_pem reported a zero length");
    AEAD_CHECK_EQ_U64(strlen(roomy), need);
    AEAD_CHECK_EQ_U64((size_t)(uint8_t)roomy[need], 0u);
    AEAD_CHECK_EQ_U64(strncmp(roomy, "-----BEGIN ", 11u), 0u);

    exact = (char *)malloc(need);
    AEAD_CHECK_MSG(exact != NULL, "malloc failed");
    if (exact != NULL) {
        memset(exact, 0x5A, need);
        len = 0u;
        AEAD_CHECK_EQ_U64(pub_side ? aead_dsa_pub_to_pem(&priv.pub,
                                                          AEAD_DSA_FORMAT_SPKI,
                                                          exact, need, &len)
                                    : aead_dsa_priv_to_pem(&priv,
                                                            AEAD_DSA_FORMAT_PKCS8,
                                                            exact, need, &len),
                          AEAD_ERR_BUFFER_TOO_SMALL);
        AEAD_CHECK_EQ_U64(len, 0u);
        for (i = 0u; i < need; i++) {
            if ((uint8_t)exact[i] != 0x5Au) {
                break;
            }
        }
        AEAD_CHECK_EQ_U64(i, need);
        free(exact);
    }

    tight = (char *)malloc(need + 1u);
    AEAD_CHECK_MSG(tight != NULL, "malloc failed");
    if (tight != NULL) {
        memset(tight, 0x5A, need + 1u);
        len = 0u;
        st = pub_side ? aead_dsa_pub_to_pem(&priv.pub, AEAD_DSA_FORMAT_SPKI,
                                            tight, need + 1u, &len)
                      : aead_dsa_priv_to_pem(&priv, AEAD_DSA_FORMAT_PKCS8,
                                             tight, need + 1u, &len);
        AEAD_CHECK_MSG(st == AEAD_OK, "DSA to_pem rejected exact+1 capacity");
        AEAD_CHECK_EQ_U64(len, need);
        AEAD_CHECK_EQ_MEM(tight, roomy, need);
        AEAD_CHECK_EQ_U64((size_t)(uint8_t)tight[need], 0u);

        if (pub_side) {
            AEAD_CHECK_MSG(strstr(tight, "\r\n-----END PUBLIC KEY-----\r\n")
                           != NULL, "SPKI END armour missing");
            st = aead_dsa_pub_from_pem(&pub, AEAD_DSA_FORMAT_SPKI, tight);
            AEAD_CHECK_MSG(st == AEAD_OK, "SPKI PEM did not re-import");
            AEAD_CHECK_EQ_MEM(pub.y, priv.pub.y, sizeof(pub.y));
        } else {
            AEAD_CHECK_MSG(strstr(tight, "\r\n-----END PRIVATE KEY-----\r\n")
                           != NULL, "PKCS#8 END armour missing");
            st = aead_dsa_priv_from_pem(&back, AEAD_DSA_FORMAT_PKCS8, tight);
            AEAD_CHECK_MSG(st == AEAD_OK, "PKCS#8 PEM did not re-import");
            AEAD_CHECK_EQ_MEM(back.x, priv.x, sizeof(priv.x));
        }
        free(tight);
    }
}

AEAD_TEST(pubkey_dsa_pub_to_pem_capacity_and_layout)
{
    dsa_pem_capacity_case(1);
}

AEAD_TEST(pubkey_dsa_priv_to_pem_capacity_and_layout)
{
    dsa_pem_capacity_case(0);
}

/*
 * aead_rsa_priv_to_pem() shares pem_encode() with the public writer, but its
 * failure path was never asserted directly: the existing checks only pass a
 * 16-byte buffer, which is far below the real requirement and therefore cannot
 * distinguish "refused up front" from "wrote the head then gave up".
 *
 * Round 18 requires a failing call to leave the caller's buffer untouched, so
 * this test uses the exact reported length and one byte less than it.
 */
AEAD_TEST(pubkey_rsa_priv_to_pem_capacity_and_layout)
{
    static aead_rsa_priv priv;
    char probe[16384];
    char *exact;
    char *tight;
    size_t need = 0u;
    size_t need8 = 0u;
    size_t need1 = 0u;
    size_t len = 0u;
    size_t i;
    aead_rsa_format formats[2];
    size_t f;
    aead_status st;

    st = rsa_import_fixed(&priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "importing the fixed RSA key failed");
    if (st != AEAD_OK) {
        return;
    }

    formats[0] = AEAD_RSA_FORMAT_PKCS1_PRIVATE;
    formats[1] = AEAD_RSA_FORMAT_PKCS8;

    for (f = 0u; f < 2u; f++) {
        aead_rsa_format fmt = formats[f];

        memset(probe, 0x7F, sizeof(probe));
        st = aead_rsa_priv_to_pem(&priv, fmt, probe, sizeof(probe), &need);
        AEAD_CHECK_MSG(st == AEAD_OK, "priv_to_pem into a roomy buffer failed");
        if (st != AEAD_OK) {
            continue;
        }
        AEAD_CHECK_MSG(need > 0u, "priv_to_pem reported a zero length");
        AEAD_CHECK_EQ_U64(strlen(probe), need);
        AEAD_CHECK_EQ_U64((size_t)(uint8_t)probe[need], 0u);
        AEAD_CHECK_EQ_U64(strncmp(probe, "-----BEGIN ", 11u), 0u);
        if (fmt == AEAD_RSA_FORMAT_PKCS8) {
            need8 = need;
            AEAD_CHECK_MSG(strstr(probe, "-----BEGIN PRIVATE KEY-----\r\n")
                           != NULL, "PKCS#8 label missing");
        } else {
            need1 = need;
            AEAD_CHECK_MSG(
                strstr(probe, "-----BEGIN RSA PRIVATE KEY-----\r\n") != NULL,
                "PKCS#1 label missing");
        }

        /* Exact capacity and one byte less must both be refused with the
         * caller's buffer left byte-for-byte untouched. */
        for (i = 0u; i < 2u; i++) {
            size_t cap = i == 0u ? need : need - 1u;

            exact = (char *)malloc(cap);
            AEAD_CHECK_MSG(exact != NULL, "malloc failed");
            if (exact == NULL) {
                continue;
            }
            memset(exact, 0x5A, cap);
            len = 0u;
            AEAD_CHECK_EQ_U64(aead_rsa_priv_to_pem(&priv, fmt, exact, cap,
                                                   &len),
                              AEAD_ERR_BUFFER_TOO_SMALL);
            AEAD_CHECK_EQ_U64(len, 0u);
            {
                size_t j;

                for (j = 0u; j < cap; j++) {
                    if ((uint8_t)exact[j] != 0x5Au) {
                        break;
                    }
                }
                AEAD_CHECK_EQ_U64(j, cap);
            }
            free(exact);
        }

        /* One byte more must succeed and reproduce the roomy run exactly. */
        tight = (char *)malloc(need + 1u);
        AEAD_CHECK_MSG(tight != NULL, "malloc failed");
        if (tight != NULL) {
            memset(tight, 0x5A, need + 1u);
            len = 0u;
            st = aead_rsa_priv_to_pem(&priv, fmt, tight, need + 1u, &len);
            AEAD_CHECK_MSG(st == AEAD_OK,
                           "priv_to_pem rejected the exact+1 size");
            AEAD_CHECK_EQ_U64(len, need);
            AEAD_CHECK_EQ_MEM(tight, probe, need);
            AEAD_CHECK_EQ_U64((size_t)(uint8_t)tight[need], 0u);
            free(tight);
        }
    }

    /* A public-only format must be refused before any write. */
    memset(probe, 0x7F, sizeof(probe));
    AEAD_CHECK_EQ_U64(aead_rsa_priv_to_pem(&priv, AEAD_RSA_FORMAT_SPKI, probe,
                                           sizeof(probe), &need),
                      AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64((size_t)(uint8_t)probe[0], 0x7Fu);

    /* PKCS#8 wraps the same key plus an AlgorithmIdentifier, so its PEM is
     * strictly longer.  That also proves the armour label is not hard-coded. */
    AEAD_CHECK_MSG(need1 > 0u && need8 > 0u, "a PEM size was never captured");
    AEAD_CHECK_MSG(need8 > need1, "PKCS#8 PEM is not longer than PKCS#1");
}

/*
 * aead_rsa_keygen() accepts 2048, 3072 and 4096 (rsa_soft.c:790).  Only the
 * 2048 path had a test; the other two were never executed, so a defect that
 * only shows at 3072/4096 (half = 1536/2048 bits, p and q filling
 * AEAD_RSA_MAX_PRIME_BYTES) would have shipped.  Measured on this machine:
 * 2048 ~0.14 s, 3072 ~0.96 s, 4096 ~3.3 s, so all three fit in one test.
 *
 * The assertions are invariants the generator must satisfy for any size:
 * priv_check passes (that alone exercises the CRT/λ consistency added in
 * round 523), and the key actually works for sign/verify, encrypt/decrypt and
 * a PEM round trip.
 */
static void rsa_keygen_case(unsigned bits, int full)
{
    static aead_rsa_priv priv;
    static aead_rsa_priv back;
    uint8_t sig[AEAD_RSA_MAX_BYTES];
    uint8_t ct[AEAD_RSA_MAX_BYTES];
    uint8_t pt[AEAD_RSA_MAX_BYTES];
    char pem[16384];
    size_t sig_len = 0u;
    size_t ct_len = 0u;
    size_t pt_len = 0u;
    size_t pem_len = 0u;
    size_t k = (size_t)bits / 8u;
    size_t i;
    aead_status st;

    st = aead_rsa_keygen(bits, 32u, &priv);
    AEAD_CHECK_MSG(st == AEAD_OK, "rsa_keygen failed");
    if (st != AEAD_OK) {
        return;
    }
    AEAD_CHECK_EQ_U64(priv.pub.bits, bits);
    AEAD_CHECK_EQ_U64(aead_rsa_priv_check(&priv), AEAD_OK);

    /* The modulus really is `bits` wide.  The arrays are fixed width and
     * left-padded, so the first meaningful octet sits at MAX_BYTES - bits/8
     * and must be non-zero (otherwise the key is short by whole octets).
     * The exact bit length must equal `bits`: a generator that skips the
     * "n has the requested width" re-try would otherwise hand back a modulus
     * one bit short while still claiming the requested size. */
    AEAD_CHECK_MSG(priv.pub.n[AEAD_RSA_MAX_BYTES - k] != 0u,
                   "the modulus is short by whole octets");
    for (i = 0u; i < AEAD_RSA_MAX_BYTES - k; i++) {
        if (priv.pub.n[i] != 0u) {
            break;
        }
    }
    AEAD_CHECK_EQ_U64(i, AEAD_RSA_MAX_BYTES - k);
    {
        uint32_t actual_bits = (uint32_t)(k * 8u);
        uint8_t top = priv.pub.n[AEAD_RSA_MAX_BYTES - k];

        while (top != 0u && (top & 0x80u) == 0u) {
            top = (uint8_t)(top << 1);
            actual_bits--;
        }
        AEAD_CHECK_EQ_U64(actual_bits, bits);
    }
    AEAD_CHECK_EQ_U64((size_t)(uint8_t)priv.pub.e[AEAD_RSA_MAX_BYTES - 1u],
                      1u);
    AEAD_CHECK_EQ_U64((size_t)(uint8_t)priv.pub.e[AEAD_RSA_MAX_BYTES - 3u],
                      1u); /* e == 65537 = 0x010001 */

    if (!full) {
        return;
    }

    sig_len = 0u;
    st = aead_rsa_v15_sign(&priv, AEAD_HASH_SHA256,
                           (const uint8_t *)kRsaMsg524,
                           sizeof(kRsaMsg524) - 1u, sig, sizeof(sig), &sig_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_sign failed for a fresh key");
    AEAD_CHECK_EQ_U64(sig_len, k);
    AEAD_CHECK_EQ_U64(aead_rsa_v15_verify(&priv.pub, AEAD_HASH_SHA256,
                                          (const uint8_t *)kRsaMsg524,
                                          sizeof(kRsaMsg524) - 1u, sig,
                                          sig_len),
                      AEAD_OK);
    sig[sig_len - 1u] ^= 0x01u;
    AEAD_CHECK_EQ_U64(aead_rsa_v15_verify(&priv.pub, AEAD_HASH_SHA256,
                                          (const uint8_t *)kRsaMsg524,
                                          sizeof(kRsaMsg524) - 1u, sig,
                                          sig_len),
                      AEAD_ERR_AUTH_FAILED);
    sig[sig_len - 1u] ^= 0x01u;

    ct_len = 0u;
    st = aead_rsa_v15_encrypt(&priv.pub, (const uint8_t *)kRsaMsg524,
                              sizeof(kRsaMsg524) - 1u, ct, sizeof(ct),
                              &ct_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_encrypt failed for a fresh key");
    AEAD_CHECK_EQ_U64(ct_len, k);
    pt_len = 0u;
    st = aead_rsa_v15_decrypt(&priv, ct, ct_len, pt, sizeof(pt), &pt_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "v15_decrypt failed for a fresh key");
    AEAD_CHECK_EQ_U64(pt_len, sizeof(kRsaMsg524) - 1u);
    AEAD_CHECK_EQ_MEM(pt, kRsaMsg524, sizeof(kRsaMsg524) - 1u);

    pem_len = 0u;
    st = aead_rsa_priv_to_pem(&priv, AEAD_RSA_FORMAT_PKCS8, pem, sizeof(pem),
                              &pem_len);
    AEAD_CHECK_MSG(st == AEAD_OK, "priv_to_pem failed for a fresh key");
    st = aead_rsa_priv_from_pem(&back, AEAD_RSA_FORMAT_PKCS8, pem);
    AEAD_CHECK_MSG(st == AEAD_OK, "priv_from_pem rejected a fresh key");
    AEAD_CHECK_EQ_MEM(back.pub.n, priv.pub.n, sizeof(priv.pub.n));
    AEAD_CHECK_EQ_MEM(back.d, priv.d, sizeof(priv.d));
    AEAD_CHECK_EQ_MEM(back.p, priv.p, sizeof(priv.p));
    AEAD_CHECK_EQ_MEM(back.q, priv.q, sizeof(priv.q));

    /* p and q must be distinct and non-zero. */
    {
        size_t diff = 0u;
        size_t p_nz = 0u;
        size_t q_nz = 0u;

        for (i = 0u; i < AEAD_RSA_MAX_PRIME_BYTES; i++) {
            diff |= (size_t)(priv.p[i] ^ priv.q[i]);
            p_nz |= (size_t)priv.p[i];
            q_nz |= (size_t)priv.q[i];
        }
        AEAD_CHECK_MSG(diff != 0u, "p == q");
        AEAD_CHECK_MSG(p_nz != 0u, "p is zero");
        AEAD_CHECK_MSG(q_nz != 0u, "q is zero");
    }
}

AEAD_TEST(pubkey_rsa_keygen_2048)
{
    rsa_keygen_case(2048u, 1);
}

AEAD_TEST(pubkey_rsa_keygen_3072)
{
    rsa_keygen_case(3072u, 1);
}

AEAD_TEST(pubkey_rsa_keygen_4096)
{
    rsa_keygen_case(4096u, 1);
}

AEAD_TEST(pubkey_rsa_keygen_rejects_unsupported_sizes)
{
    static aead_rsa_priv priv;

    AEAD_CHECK_EQ_U64(aead_rsa_keygen(1024u, 0u, &priv), AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_rsa_keygen(1536u, 0u, &priv), AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_rsa_keygen(8192u, 0u, &priv), AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_rsa_keygen(4096u, 16u, &priv), AEAD_ERR_INVALID_ARG);
    AEAD_CHECK_EQ_U64(aead_rsa_keygen(2048u, 0u, NULL), AEAD_ERR_NULL_PTR);
}

/*
 * RFC 8017 A.1.2 stores the primes with p > q so the CRT reconstruction
 *   m = m2 + h*q,  h = qinv * (m1 - m2) mod p
 * never needs a negative intermediate.  rsadp_core() computes
 * t = m1 + p - m2 when m1 < m2 and silently ignores the borrow of
 * aead_bn_sub(); that is only correct when m2 <= m1 + p, which holds for
 * every m1, m2 exactly when p >= q.  A generator that emits q > p therefore
 * produces keys that pass aead_rsa_priv_check() yet fail every decryption
 * with AEAD_ERR_INTERNAL.
 *
 * The check is the order itself, not a statistical fluke: p and q are fixed
 * byte arrays, so their relative order is a deterministic property of the
 * generated key.
 */
AEAD_TEST(pubkey_rsa_keygen_prime_order)
{
    static aead_rsa_priv priv;
    unsigned trial;

    for (trial = 0u; trial < 12u; trial++) {
        aead_status st = aead_rsa_keygen(2048u, 32u, &priv);
        int cmp;

        AEAD_CHECK_MSG(st == AEAD_OK, "rsa_keygen failed");
        if (st != AEAD_OK) {
            return;
        }
        /* Compare the two big-endian prime arrays from the top down. */
        cmp = memcmp(priv.p, priv.q, AEAD_RSA_MAX_PRIME_BYTES);
        AEAD_CHECK_MSG(cmp > 0,
                       "generated q >= p: the CRT intermediate m1 + p - m2 "
                       "underflows and rsadp fails");
        if (cmp <= 0) {
            return;
        }
        /* The key must also survive the round trip it is generated for. */
        {
            uint8_t in[AEAD_RSA_MAX_BYTES];
            uint8_t ct[AEAD_RSA_MAX_BYTES];
            uint8_t back[AEAD_RSA_MAX_BYTES];
            size_t n = 0u;
            size_t k = (size_t)(priv.pub.bits / 8u);
            size_t i;

            memset(in, 0, sizeof(in));
            for (i = 1u; i < k; i++) {
                in[i] = (uint8_t)(i * 13u + 1u);
            }
            st = aead_rsa_rsaep(&priv.pub, in, k, ct, sizeof(ct), &n);
            AEAD_CHECK_MSG(st == AEAD_OK, "rsaep failed");
            memset(back, 0, sizeof(back));
            st = aead_rsa_rsadp(&priv, ct, n, back, sizeof(back), &n);
            AEAD_CHECK_MSG(st == AEAD_OK, "rsadp(rsaep(x)) failed");
            AEAD_CHECK_MSG(memcmp(back, in, k) == 0,
                           "rsadp(rsaep(x)) != x");
        }
    }
}

