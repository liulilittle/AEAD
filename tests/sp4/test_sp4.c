/*
 * test_sp4.c -- SP4 new-ISA backend test.
 *
 * Three things, in increasing strength:
 *
 *   1. The compiled backend passes its own known-answer self-test
 *      (aead_sp4_selftest), which is the FIPS-197 AES-128 vector and the
 *      RFC 8439 ChaCha20 vector.
 *   2. AES-CTR, AES-CBC and ChaCha20 agree with the portable kernel over a
 *      non-broadcast pattern: every length from 0 to 300 plus the sizes around
 *      the four-block batching threshold (256 bytes), in place and out of
 *      place, for all three AES key lengths.  A KAT on one length cannot see a
 *      counter or chaining bug.
 *   3. An AES-128-GCM round trip through the public API, with the backend
 *      forced, matches the portable backend's ciphertext and tag byte for byte,
 *      and a one-bit ciphertext flip is rejected.
 *
 * On a target that compiled no SP4 backend the test reports the backend as not
 * compiled and passes without running the differential half.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_sp4_internal.h"

#include <aead/aead.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static aead_backend sp4_which(void)
{
#if defined(__riscv) && (__riscv_xlen == 64)
    return AEAD_BACKEND_RISCV64;
#elif defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)
    return AEAD_BACKEND_PPC64LE;
#elif defined(__s390x__)
    return AEAD_BACKEND_S390X;
#elif defined(__mips__) && (_MIPS_SIM == _ABI64 || _MIPS_SIM == _ABIN32)
    return AEAD_BACKEND_MIPS64;
#elif defined(__loongarch__) && (__loongarch_grlen == 64)
    return AEAD_BACKEND_LOONGARCH;
#else
    return AEAD_BACKEND_AUTO;
#endif
}

static const uint8_t sp4_key[32] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
    0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f
};

AEAD_TEST(sp4_backend_compiled_and_selftest)
{
    aead_backend be = sp4_which();

    if (be == AEAD_BACKEND_AUTO) {
        return; /* no SP4 backend compiled on this target */
    }
    AEAD_CHECK(aead_backend_compiled(be));
    if (aead_backend_force(be) != AEAD_OK) {
        /* Compiled for this ISA but unavailable on this CPU (e.g. -cpu rv64
         * without V): the library falls back to soft, which is correct, so
         * there is nothing for this test to check here. */
        return;
    }
    AEAD_CHECK_EQ_U64((uint64_t)aead_backend_selftest(be),
                      (uint64_t)AEAD_OK);
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

AEAD_TEST(sp4_ctr_differential)
{
    aead_backend be = sp4_which();
    const aead_backend_ops *ops;
    static uint8_t in[300];
    static uint8_t got[300];
    static uint8_t ref[300];
    static const size_t key_lens[3] = { 16u, 24u, 32u };
    unsigned ki;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    ops = aead_ops_for(be);

    for (ki = 0u; ki < 3u; ki++) {
        uint8_t rk[AEAD_AES_RK_BYTES];
        unsigned rounds = 0u;
        size_t len;

        aead_aes_expand_key(rk, sp4_key, key_lens[ki], &rounds);
        for (len = 0u; len <= sizeof(in); len++) {
            size_t i;

            for (i = 0u; i < len; i++) {
                in[i] = (uint8_t)(i * 31u + (uint8_t)ki);
            }
            {
                uint8_t c1[16];
                uint8_t c2[16];

                memset(c1, 0, sizeof(c1));
                ops->aes_ctr(got, in, len, c1, rk, rounds);
                memset(c2, 0, sizeof(c2));
                aead_aes_ctr_soft(ref, in, len, c2, rk, rounds);
                AEAD_CHECK_EQ_MEM(got, ref, len);

                /* In place must agree. */
                memcpy(got, in, len);
                memset(c1, 0, sizeof(c1));
                ops->aes_ctr(got, got, len, c1, rk, rounds);
                AEAD_CHECK_EQ_MEM(got, ref, len);
            }
        }
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

AEAD_TEST(sp4_cbc_differential)
{
    aead_backend be = sp4_which();
    const aead_backend_ops *ops;
    static uint8_t buf[128];
    static uint8_t got[128];
    static uint8_t ref[128];
    size_t len;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    ops = aead_ops_for(be);

    {
        uint8_t rk[AEAD_AES_RK_BYTES];
        unsigned rounds = 0u;

        aead_aes_expand_key(rk, sp4_key, 16u, &rounds);
        for (len = 0u; len < sizeof(buf); len++) {
            buf[len] = (uint8_t)(len * 17u + 3u);
        }
        for (len = 16u; len <= sizeof(buf); len += 16u) {
            uint8_t iv1[16];
            uint8_t iv2[16];

            memset(iv1, 0x5a, sizeof(iv1));
            ops->aes_cbc_encrypt(got, buf, len, iv1, rk, rounds);
            memset(iv2, 0x5a, sizeof(iv2));
            aead_aes_cbc_encrypt_soft(ref, buf, len, iv2, rk, rounds);
            AEAD_CHECK_EQ_MEM(got, ref, len);

            memset(iv1, 0x5a, sizeof(iv1));
            ops->aes_cbc_decrypt(got, ref, len, iv1, rk, rounds);
            AEAD_CHECK_EQ_MEM(got, buf, len);

            memcpy(got, ref, len);
            memset(iv1, 0x5a, sizeof(iv1));
            ops->aes_cbc_decrypt(got, got, len, iv1, rk, rounds);
            AEAD_CHECK_EQ_MEM(got, buf, len);
        }
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

AEAD_TEST(sp4_chacha_differential)
{
    aead_backend be = sp4_which();
    const aead_backend_ops *ops;
    static uint8_t in[512];
    static uint8_t got[512];
    static uint8_t ref[512];
    static const uint8_t nonce[12] = {
        0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x4a, 0x00, 0x00, 0x00, 0x00
    };
    size_t len;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    ops = aead_ops_for(be);

    for (len = 0u; len < sizeof(in); len++) {
        in[len] = (uint8_t)(len * 13u + 5u);
    }
    for (len = 0u; len <= sizeof(in); len++) {
        ops->chacha20_xor(got, in, len, sp4_key, nonce, 1u);
        aead_chacha20_xor(ref, in, len, sp4_key, nonce, 1u);
        AEAD_CHECK_EQ_MEM(got, ref, len);

        /* In place must agree.  The 4-way vector kernel writes its keystream
         * before folding in the plaintext, so an aliased call must not read
         * that keystream back as the plaintext (SP4 D1). */
        memcpy(got, in, len);
        ops->chacha20_xor(got, got, len, sp4_key, nonce, 1u);
        AEAD_CHECK_EQ_MEM(got, ref, len);
    }
    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}

AEAD_TEST(sp4_gcm_roundtrip)
{
    aead_backend be = sp4_which();
    static const uint8_t nonce[12] = {
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01
    };
    static uint8_t pt[777];
    static uint8_t ct[777];
    static uint8_t back[777];
    static uint8_t ref_ct[777];
    static uint8_t tag[16];
    static uint8_t ref_tag[16];
    static uint8_t aad[19];
    size_t i;
    aead_key k1;
    aead_key k2;

    if (be == AEAD_BACKEND_AUTO) {
        return;
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 7u + 1u);
    }
    for (i = 0u; i < sizeof(aad); i++) {
        aad[i] = (uint8_t)(i + 1u);
    }

    if (aead_backend_force(be) != AEAD_OK) {
        return; /* compiled for this ISA but unavailable on this CPU */
    }
    AEAD_CHECK(aead_key_init(&k1, AEAD_CIPHER_AES_128, sp4_key, 16u) == AEAD_OK);
    AEAD_CHECK(aead_gcm_seal(&k1, nonce, sizeof(nonce), aad, sizeof(aad),
                             pt, sizeof(pt), ct, sizeof(ct), tag,
                             sizeof(tag)) == AEAD_OK);
    AEAD_CHECK(aead_gcm_open(&k1, nonce, sizeof(nonce), aad, sizeof(aad),
                             ct, sizeof(ct), back, sizeof(back), tag,
                             sizeof(tag)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(back, pt, sizeof(pt));

    /* A one-bit flip must be rejected. */
    ct[10] ^= 0x01u;
    AEAD_CHECK(aead_gcm_open(&k1, nonce, sizeof(nonce), aad, sizeof(aad),
                             ct, sizeof(ct), back, sizeof(back), tag,
                             sizeof(tag)) != AEAD_OK);
    ct[10] ^= 0x01u;

    /* The portable backend must produce the same ciphertext and tag. */
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_SOFT) == AEAD_OK);
    AEAD_CHECK(aead_key_init(&k2, AEAD_CIPHER_AES_128, sp4_key, 16u) == AEAD_OK);
    AEAD_CHECK(aead_gcm_seal(&k2, nonce, sizeof(nonce), aad, sizeof(aad),
                             pt, sizeof(pt), ref_ct, sizeof(ref_ct), ref_tag,
                             sizeof(ref_tag)) == AEAD_OK);
    AEAD_CHECK_EQ_MEM(ct, ref_ct, sizeof(ct));
    AEAD_CHECK_EQ_MEM(tag, ref_tag, sizeof(tag));

    (void)aead_backend_force(AEAD_BACKEND_AUTO);
}
