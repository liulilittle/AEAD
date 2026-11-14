/*
 * aead_xaes.c -- XAES-256-GCM (C2SP, v1.0.1).
 *
 * XAES-256-GCM is AES-256-GCM with an extended (192-bit) nonce.  A per-message
 * subkey Kx and a 96-bit nonce Nx are derived from the 256-bit input key K and
 * the first 96 bits of the nonce, using a NIST SP 800-108r1 counter-mode KDF
 * instantiated with CMAC-AES-256:
 *
 *   L  = AES-256_K(0^128)                       (SP 800-38B 6.1, step 1)
 *   K1 = L << 1, xor 0x87 in the last byte when MSB1(L) = 1
 *   M1 = 0x00 || 0x01 || 0x58 || 0x00 || N[0..11]
 *   M2 = 0x00 || 0x02 || 0x58 || 0x00 || N[0..11]
 *   Kx = AES-256_K(M1 xor K1) || AES-256_K(M2 xor K1)     (SP 800-108r1 4.1)
 *   Nx = N[12..23]
 *
 * Kx and Nx then go to the library's existing AES-256-GCM implementation, so
 * GCM is implemented exactly once in this tree.  The specification notes that
 * the KDF costs three AES-256 invocations per message (L and K1 are reusable
 * per key but are recomputed here because this API is stateless).
 *
 * Verified against the two published test vectors and the accumulated
 * randomised test in the C2SP document; see tests/aead/test_aead_extra.c.
 *
 * Copyright waived (CC0-1.0).
 */

#include <aead/aead_aead_extra.h>

#include "aead_extra_internal.h"
#include "aead_modes_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define XAES_KEY_BYTES   32u
#define XAES_NONCE_BYTES 24u
#define XAES_TAG_BYTES   16u

/* ------------------------------------------------------------------ */
/* Subkey derivation                                                   */
/* ------------------------------------------------------------------ */

/*
 * Expand K into an AES-256 schedule and return the derived (Kx, Nx).
 *
 * The GCM engine takes an aead_key, so the derived key is installed in a
 * temporary key context.  Everything is wiped before returning.
 */
static aead_status xaes_derive(const uint8_t *key, const uint8_t *nonce,
                               aead_key *out_key, uint8_t nx[12])
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t l[16];
    uint8_t k1[16];
    uint8_t m1[16];
    uint8_t m2[16];
    uint8_t kx[32];
    uint8_t zero[16];
    uint32_t msb;
    uint32_t mask;
    unsigned rounds = 0u;
    unsigned i;
    aead_status st;

    memset(rk, 0, sizeof(rk));
    memset(zero, 0, sizeof(zero));

    aead_aes_expand_key(rk, key, XAES_KEY_BYTES, &rounds);

    /* L = AES-256_K(0^128) */
    aead_aes_encrypt_block_soft(l, zero, rk, rounds);

    /* K1 = L << 1, with the SP 800-38B 6.1 conditional xor of 0x87. */
    msb = (uint32_t)(l[0] >> 7);
    mask = 0u - msb;
    for (i = 0u; i + 1u < 16u; i++) {
        k1[i] = (uint8_t)((l[i] << 1) | (uint8_t)(l[i + 1u] >> 7));
    }
    k1[15] = (uint8_t)((l[15] << 1) ^ (uint8_t)(0x87u & mask));

    /* M1 = 0x00 || 0x01 || 0x58 || 0x00 || N[0..11]; M2 uses counter 2. */
    memset(m1, 0, sizeof(m1));
    m1[0] = 0x00u;
    m1[1] = 0x01u;
    m1[2] = 0x58u;
    m1[3] = 0x00u;
    memcpy(m1 + 4, nonce, 12u);
    memcpy(m2, m1, sizeof(m2));
    m2[1] = 0x02u;

    for (i = 0u; i < 16u; i++) {
        m1[i] = (uint8_t)(m1[i] ^ k1[i]);
        m2[i] = (uint8_t)(m2[i] ^ k1[i]);
    }

    aead_aes_encrypt_block_soft(kx, m1, rk, rounds);
    aead_aes_encrypt_block_soft(kx + 16, m2, rk, rounds);

    memcpy(nx, nonce + 12, 12u);

    /* Install the derived key.  AEAD_BACKEND_AUTO lets the dispatcher pick the
     * fastest available AES kernel, so GCM below runs at full speed. */
    st = aead_key_init(out_key, AEAD_CIPHER_AES_256, kx, sizeof(kx));

    aead_secure_zero(rk, sizeof(rk));
    aead_secure_zero(l, sizeof(l));
    aead_secure_zero(k1, sizeof(k1));
    aead_secure_zero(m1, sizeof(m1));
    aead_secure_zero(m2, sizeof(m2));
    aead_secure_zero(kx, sizeof(kx));
    return st;
}

/* ------------------------------------------------------------------ */
/* Entry points                                                        */
/* ------------------------------------------------------------------ */

static aead_status xaes_check(const uint8_t *key, size_t key_len,
                              const uint8_t *nonce, size_t nonce_len,
                              const uint8_t *tag, size_t tag_len)
{
    if (key == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (nonce == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key_len != XAES_KEY_BYTES) {
        return AEAD_ERR_KEY_LEN;
    }
    if (nonce_len != XAES_NONCE_BYTES) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (tag_len != XAES_TAG_BYTES) {
        return AEAD_ERR_TAG_LEN;
    }
    return AEAD_OK;
}

aead_status aead_extra_xaes_seal(const uint8_t *key, size_t key_len,
                                 const uint8_t *nonce, size_t nonce_len,
                                 const uint8_t *aad, size_t aad_len,
                                 const uint8_t *in, size_t in_len,
                                 uint8_t *out, size_t out_cap,
                                 uint8_t *tag, size_t tag_len)
{
    aead_key derived;
    uint8_t nx[12];
    aead_status st;

    st = xaes_check(key, key_len, nonce, nonce_len, tag, tag_len);
    if (st != AEAD_OK) {
        return st;
    }
    st = xaes_derive(key, nonce, &derived, nx);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_gcm_seal(&derived, nx, sizeof(nx), aad, aad_len, in, in_len, out,
                       out_cap, tag, tag_len);
    aead_key_clear(&derived);
    aead_secure_zero(nx, sizeof(nx));
    return st;
}

aead_status aead_extra_xaes_open(const uint8_t *key, size_t key_len,
                                 const uint8_t *nonce, size_t nonce_len,
                                 const uint8_t *aad, size_t aad_len,
                                 const uint8_t *in, size_t in_len,
                                 uint8_t *out, size_t out_cap,
                                 const uint8_t *tag, size_t tag_len)
{
    aead_key derived;
    uint8_t nx[12];
    aead_status st;

    st = xaes_check(key, key_len, nonce, nonce_len, tag, tag_len);
    if (st != AEAD_OK) {
        return st;
    }
    st = xaes_derive(key, nonce, &derived, nx);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_gcm_open(&derived, nx, sizeof(nx), aad, aad_len, in, in_len, out,
                       out_cap, tag, tag_len);
    aead_key_clear(&derived);
    aead_secure_zero(nx, sizeof(nx));
    return st;
}
