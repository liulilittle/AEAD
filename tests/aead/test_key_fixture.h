/*
 * test_key_fixture.h -- test-only key construction.
 *
 * aead_key_init() lives in src/core/aead_key.c and is owned by another agent,
 * so the AEAD tests must not depend on it.  This helper builds an aead_key with
 * exactly the fields the AEAD layer reads (header, round keys, H, CMAC K1/K2,
 * OCB L_*) using the portable kernels directly.  It is NOT part of the library
 * and never leaves the test tree.
 */
#ifndef AEAD_TEST_KEY_FIXTURE_H
#define AEAD_TEST_KEY_FIXTURE_H

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Build a single-key context.  Returns AEAD_OK or AEAD_ERR_KEY_LEN. */
static inline int aead_test_key_set(aead_key *k, aead_cipher cipher,
                             const uint8_t *raw, size_t raw_len)
{
    uint8_t h[16];
    uint8_t zero[16];
    uint8_t lstar[16];
    uint8_t ldollar[16];
    unsigned rounds = 0u;

    memset(k, 0, sizeof(*k));
    memset(zero, 0, sizeof(zero));

    if (cipher == AEAD_CIPHER_SM4) {
        if (raw_len != 16u) {
            return AEAD_ERR_KEY_LEN;
        }
        aead_sm4_expand_key(AEAD_KEY_RK(k), raw);
        aead_sm4_encrypt_block_soft(h, zero, AEAD_KEY_RK(k));
        memcpy(AEAD_KEY_H(k), h, 16u);
        aead_hdr_init(k, AEAD_CTX_KIND_KEY, cipher, AEAD_BACKEND_SOFT, 32u,
                      16u, 0u);
        return AEAD_OK;
    }

    if (!((cipher == AEAD_CIPHER_AES_128 && raw_len == 16u)
          || (cipher == AEAD_CIPHER_AES_192 && raw_len == 24u)
          || (cipher == AEAD_CIPHER_AES_256 && raw_len == 32u))) {
        return AEAD_ERR_KEY_LEN;
    }
    aead_aes_expand_key(AEAD_KEY_RK(k), raw, raw_len, &rounds);
    aead_aes_encrypt_block_soft(h, zero, AEAD_KEY_RK(k), rounds);
    memcpy(AEAD_KEY_H(k), h, 16u);

    /* OCB constants, per RFC 7253: L_* = E(K,0), L_$ = dbl(L_*),
     * L_0 = dbl(L_$).  The key layout documents 272 as "L_*" and 288 as
     * "L_$", i.e. the two slots hold dbl(H) and dbl(dbl(H)); store exactly
     * that so a reader following the header comment sees the same values. */
    {
        unsigned i;
        uint32_t msb;
        uint32_t mask;

        memcpy(lstar, h, 16u);
        /* L_* = dbl(H) into slot 272 (per the header's layout table). */
        msb = (uint32_t)(lstar[0] >> 7);
        mask = 0u - msb;
        for (i = 0u; i + 1u < 16u; i++) {
            lstar[i] = (uint8_t)((lstar[i] << 1) | (uint8_t)(lstar[i + 1u] >> 7));
        }
        lstar[15] = (uint8_t)(lstar[15] << 1);
        lstar[15] = (uint8_t)(lstar[15] ^ (uint8_t)(0x87u & mask));
        memcpy((uint8_t *)k->opaque + AEAD_KEY_OFF_LSTAR, lstar, 16u);

        /* L_$ = dbl(L_*) into slot 288. */
        msb = (uint32_t)(lstar[0] >> 7);
        mask = 0u - msb;
        memcpy(ldollar, lstar, 16u);
        for (i = 0u; i + 1u < 16u; i++) {
            ldollar[i] = (uint8_t)((ldollar[i] << 1)
                                   | (uint8_t)(ldollar[i + 1u] >> 7));
        }
        ldollar[15] = (uint8_t)(ldollar[15] << 1);
        ldollar[15] = (uint8_t)(ldollar[15] ^ (uint8_t)(0x87u & mask));
        memcpy((uint8_t *)k->opaque + AEAD_KEY_OFF_LDOL, ldollar, 16u);
    }

    aead_hdr_init(k, AEAD_CTX_KIND_KEY, cipher, AEAD_BACKEND_SOFT, (uint8_t)rounds,
                  (uint8_t)raw_len, 0u);
    aead_cmac_fill_key(k);
    return AEAD_OK;
}

/*
 * Build the 832-byte two-key SIV context: schedule 1 from the first half of
 * `raw`, schedule 2 from the second half (RFC 5297 2.6).  The header records
 * the cipher and rounds; both schedules are AES because SM4-SIV does not
 * exist.
 */
static inline int aead_test_siv_key_set(aead_siv_key *k, aead_cipher cipher,
                                 const uint8_t *raw, size_t raw_len)
{
    uint8_t *s1 = k->opaque + AEAD_SIV_OFF_SCHED1;
    uint8_t *s2 = k->opaque + AEAD_SIV_OFF_SCHED2;
    size_t half;
    unsigned rounds = 0u;

    memset(k, 0, sizeof(*k));
    switch (cipher) {
    case AEAD_CIPHER_AES_128: half = 16u; break;
    case AEAD_CIPHER_AES_192: half = 24u; break;
    case AEAD_CIPHER_AES_256: half = 32u; break;
    default: return AEAD_ERR_NOT_SUPPORTED;
    }
    if (raw_len != 2u * half) {
        return AEAD_ERR_KEY_LEN;
    }
    aead_aes_expand_key(s1 + AEAD_KEY_OFF_RK, raw, half, &rounds);
    aead_aes_expand_key(s2 + AEAD_KEY_OFF_RK, raw + half, half, &rounds);
    {
        uint8_t zero[16];
        uint8_t h[16];

        memset(zero, 0, 16u);
        aead_aes_encrypt_block_soft(h, zero, s1 + AEAD_KEY_OFF_RK, rounds);
        memcpy(s1 + AEAD_KEY_OFF_H, h, 16u);
        aead_aes_encrypt_block_soft(h, zero, s2 + AEAD_KEY_OFF_RK, rounds);
        memcpy(s2 + AEAD_KEY_OFF_H, h, 16u);
    }
    aead_hdr_init(k, AEAD_CTX_KIND_SIV_KEY, cipher, AEAD_BACKEND_SOFT, (uint8_t)rounds,
                  (uint8_t)half, 0u);
    return AEAD_OK;
}

#endif /* AEAD_TEST_KEY_FIXTURE_H */
