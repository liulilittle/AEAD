/*
 * x86_selftest.c -- known-answer self-test for the x86-64 backends.
 *
 * Deliberately compiled WITHOUT any ISA flag: it only reaches the accelerated
 * code through the published function pointers, so it cannot itself execute an
 * instruction the CPU lacks.  Every vector is a published one:
 *
 *   AES-128/192/256   FIPS-197 Appendix C.1/C.2/C.3 (single block, both ways)
 *   SM4               GB/T 32907-2016 Appendix A.1 (single block, both ways)
 *   GHASH             NIST CAVP gcmDecrypt128 test case 2's H and first block
 *
 * aead_init() calls this for the backend it is about to latch, which is the
 * only mechanism that catches a microcode or hypervisor defect at startup
 * (aead_cpu.h, aead_backend_selftest).
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct kat_block {
    const uint8_t *key;
    size_t         key_len;
    const uint8_t *plain;
    const uint8_t *cipher;
} kat_block;

static const uint8_t kat_key128[16] = {
    0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
    0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu
};
static const uint8_t kat_key192[24] = {
    0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
    0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu,
    0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u
};
static const uint8_t kat_key256[32] = {
    0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
    0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu,
    0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u,
    0x18u, 0x19u, 0x1au, 0x1bu, 0x1cu, 0x1du, 0x1eu, 0x1fu
};
static const uint8_t kat_plain[16] = {
    0x00u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u,
    0x88u, 0x99u, 0xaau, 0xbbu, 0xccu, 0xddu, 0xeeu, 0xffu
};
static const uint8_t kat_aes128[16] = {
    0x69u, 0xc4u, 0xe0u, 0xd8u, 0x6au, 0x7bu, 0x04u, 0x30u,
    0xd8u, 0xcdu, 0xb7u, 0x80u, 0x70u, 0xb4u, 0xc5u, 0x5au
};
static const uint8_t kat_aes192[16] = {
    0xddu, 0xa9u, 0x7cu, 0xa4u, 0x86u, 0x4cu, 0xdfu, 0xe0u,
    0x6eu, 0xafu, 0x70u, 0xa0u, 0xecu, 0x0du, 0x71u, 0x91u
};
static const uint8_t kat_aes256[16] = {
    0x8eu, 0xa2u, 0xb7u, 0xcau, 0x51u, 0x67u, 0x45u, 0xbfu,
    0xeau, 0xfcu, 0x49u, 0x90u, 0x4bu, 0x49u, 0x60u, 0x89u
};

/* GB/T 32907-2016 Appendix A.1: the plaintext equals the key there. */
static const uint8_t kat_sm4_key[16] = {
    0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xabu, 0xcdu, 0xefu,
    0xfeu, 0xdcu, 0xbau, 0x98u, 0x76u, 0x54u, 0x32u, 0x10u
};
static const uint8_t kat_sm4_plain[16] = {
    0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xabu, 0xcdu, 0xefu,
    0xfeu, 0xdcu, 0xbau, 0x98u, 0x76u, 0x54u, 0x32u, 0x10u
};
/* GB/T 32907-2016 Appendix A.1: 681edf34d206965e86b3e94f536e4246. */
static const uint8_t kat_sm4_cipher[16] = {
    0x68u, 0x1eu, 0xdfu, 0x34u, 0xd2u, 0x06u, 0x96u, 0x5eu,
    0x86u, 0xb3u, 0xe9u, 0x4fu, 0x53u, 0x6eu, 0x42u, 0x46u
};

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static int ct_eq(const uint8_t *a, const uint8_t *b, size_t len)
{
    uint8_t diff = 0u;
    size_t i;

    for (i = 0u; i < len; i++) {
        diff = (uint8_t)(diff | (uint8_t)(a[i] ^ b[i]));
    }
    return diff == 0u ? 1 : 0;
}

/* AES block round-trip for one key size. */
static int check_aes(const aead_backend_ops *ops, const kat_block *kat,
                     uint8_t rounds)
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t got[16];
    unsigned nr = 0u;
    int ok;

    aead_aes_expand_key(rk, kat->key, kat->key_len, &nr);
    if (nr != (unsigned)rounds) {
        return 0;
    }
    if (ops->aes_encrypt_block == NULL || ops->aes_decrypt_block == NULL) {
        return 0;
    }
    ops->aes_encrypt_block(got, kat->plain, rk, nr);
    ok = ct_eq(got, kat->cipher, 16u);
    ops->aes_decrypt_block(got, kat->cipher, rk, nr);
    ok = ok != 0 && ct_eq(got, kat->plain, 16u);
    aead_secure_zero(rk, sizeof(rk));
    return ok;
}

static int check_sm4(const aead_backend_ops *ops)
{
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t got[16];
    int ok;

    if (ops->sm4_encrypt_block == NULL || ops->sm4_decrypt_block == NULL) {
        return 0;
    }
    aead_sm4_expand_key(rk, kat_sm4_key);
    ops->sm4_encrypt_block(got, kat_sm4_plain, rk);
    ok = ct_eq(got, kat_sm4_cipher, 16u);
    ops->sm4_decrypt_block(got, kat_sm4_cipher, rk);
    ok = ok != 0 && ct_eq(got, kat_sm4_plain, 16u);
    aead_secure_zero(rk, sizeof(rk));
    return ok;
}

/*
 * GHASH: H = 66e94bd4ef8a2c3b884cfa59ca342b2e, one block
 * 0388dace60b6a392f328c2b971b2fe78, result 5e2ec746917062882c85b0685353deb7
 * (NIST GCM test case 2).
 */
static int check_ghash(const aead_backend_ops *ops)
{
    static const uint8_t h[16] = {
        0x66u, 0xe9u, 0x4bu, 0xd4u, 0xefu, 0x8au, 0x2cu, 0x3bu,
        0x88u, 0x4cu, 0xfau, 0x59u, 0xcau, 0x34u, 0x2bu, 0x2eu
    };
    static const uint8_t block[16] = {
        0x03u, 0x88u, 0xdau, 0xceu, 0x60u, 0xb6u, 0xa3u, 0x92u,
        0xf3u, 0x28u, 0xc2u, 0xb9u, 0x71u, 0xb2u, 0xfeu, 0x78u
    };
    static const uint8_t want[16] = {
        0x5eu, 0x2eu, 0xc7u, 0x46u, 0x91u, 0x70u, 0x62u, 0x88u,
        0x2cu, 0x85u, 0xb0u, 0x68u, 0x53u, 0x53u, 0xdeu, 0xb7u
    };
    uint8_t acc[16];

    if (ops->ghash == NULL) {
        return 0;
    }
    memset(acc, 0, sizeof(acc));
    ops->ghash(acc, h, block, 16u);
    return ct_eq(acc, want, 16u);
}

/*
 * CTR is checked against the same AES vector: encrypting one block of a
 * counter block equal to `plain` with a zero... no -- the AES-NI/AVX2/VAES
 * CTR kernels all call the same AES round function, so the block KAT above
 * already covers the cipher.  This checks that CTR reproduces
 * AES(ctr) XOR input and leaves the counter incremented by one, which is the
 * only extra logic those kernels contain.
 */
static int check_ctr(const aead_backend_ops *ops, uint8_t rounds)
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t zero[16];
    uint8_t ks[16];
    uint8_t out[16];
    uint8_t ctr[16];
    unsigned nr = 0u;
    int ok;

    if (ops->aes_ctr == NULL) {
        return 0;
    }
    aead_aes_expand_key(rk, kat_key128, 16u, &nr);
    if (nr != (unsigned)rounds) {
        return 0;
    }
    memset(zero, 0, sizeof(zero));
    memset(ctr, 0, sizeof(ctr));
    ops->aes_encrypt_block(ks, zero, rk, nr);
    ops->aes_ctr(out, zero, 16u, ctr, rk, nr);
    ok = ct_eq(out, ks, 16u) && ctr[15] == 1u && ctr[14] == 0u;
    aead_secure_zero(rk, sizeof(rk));
    aead_secure_zero(ks, sizeof(ks));
    return ok;
}

/* ------------------------------------------------------------------ */
/* Entry point                                                         */
/* ------------------------------------------------------------------ */

aead_status aead_x86_selftest(aead_backend backend)
{
    const aead_backend_ops *ops;
    kat_block aes128;
    kat_block aes192;
    kat_block aes256;
    int ok;

    if (!aead_backend_has_table(backend)) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (!aead_backend_available(backend)) {
        return AEAD_ERR_BACKEND_UNAVAILABLE;
    }
    ops = aead_ops_for(backend);
    if (ops == NULL) {
        return AEAD_ERR_NOT_SUPPORTED;
    }

    aes128.key = kat_key128;
    aes128.key_len = 16u;
    aes128.plain = kat_plain;
    aes128.cipher = kat_aes128;
    aes192.key = kat_key192;
    aes192.key_len = 24u;
    aes192.plain = kat_plain;
    aes192.cipher = kat_aes192;
    aes256.key = kat_key256;
    aes256.key_len = 32u;
    aes256.plain = kat_plain;
    aes256.cipher = kat_aes256;

    ok = check_aes(ops, &aes128, 10u)
      && check_aes(ops, &aes192, 12u)
      && check_aes(ops, &aes256, 14u)
      && check_ctr(ops, 10u)
      && check_ghash(ops);

    /* SM4 is present in every table: either accelerated (GFNI) or the portable
     * kernels published alongside (AESNI/AVX2/VAES/AVX512). */
    ok = ok && check_sm4(ops);

    return ok != 0 ? AEAD_OK : AEAD_ERR_INTERNAL;
}
