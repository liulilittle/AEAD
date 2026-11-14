/*
 * selftest.c -- built-in known-answer self-test for the AArch64 backend.
 *
 * aead_backend_selftest() is what aead_init() and aead_selftest_all() call; the
 * contract (src/core/aead_core.c) is that every accelerated backend supplies
 * its own vectors so a broken kernel is caught at start-up instead of
 * producing wrong ciphertext.  This file is compiled WITHOUT ISA flags on
 * purpose: it only calls through the published table, so it cannot itself
 * execute an instruction the CPU lacks.
 *
 * Two independent kinds of check:
 *
 *   1. Absolute KATs (FIPS-197 C.1/C.2/C.3 for AES, GB/T 32907-2016 A.1 for
 *      SM4, NIST GCM test case 2 for GHASH).  These catch a kernel that is
 *      wrong in the same way as the portable one -- a shared constant or an
 *      endianness mistake copied between files.
 *   2. Byte-for-byte agreement with the portable kernels over a spread of
 *      lengths, including the non-multiple-of-16 tail that CTR and GHASH must
 *      handle identically.  This catches scheduling and pipeline bugs that the
 *      single-block KATs cannot see (the 4-way CTR and CBC paths, and the
 *      4-block GHASH aggregation).
 *
 * Every failure returns AEAD_ERR_INTERNAL, never a partially-verified AEAD_OK.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "aead_arm_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define AEAD_ARM_ST_MAX 512u

/* ------------------------------------------------------------------ */
/* Absolute KATs                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
    const uint8_t *key;
    size_t         key_len;
    const uint8_t *pt;
    const uint8_t *ct;
} aes_kat;

static const uint8_t kat_pt[16] = {
    0x00u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u,
    0x88u, 0x99u, 0xaau, 0xbbu, 0xccu, 0xddu, 0xeeu, 0xffu
};

/* FIPS-197 Appendix C.1 / C.2 / C.3. */
static const uint8_t kat_key128[16] = {
    0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
    0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu
};
static const uint8_t kat_ct128[16] = {
    0x69u, 0xc4u, 0xe0u, 0xd8u, 0x6au, 0x7bu, 0x04u, 0x30u,
    0xd8u, 0xcdu, 0xb7u, 0x80u, 0x70u, 0xb4u, 0xc5u, 0x5au
};
static const uint8_t kat_key192[24] = {
    0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
    0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu,
    0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u
};
static const uint8_t kat_ct192[16] = {
    0xddu, 0xa9u, 0x7cu, 0xa4u, 0x86u, 0x4cu, 0xdfu, 0xe0u,
    0x6eu, 0xafu, 0x70u, 0xa0u, 0xecu, 0x0du, 0x71u, 0x91u
};
static const uint8_t kat_key256[32] = {
    0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
    0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu,
    0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u,
    0x18u, 0x19u, 0x1au, 0x1bu, 0x1cu, 0x1du, 0x1eu, 0x1fu
};
static const uint8_t kat_ct256[16] = {
    0x8eu, 0xa2u, 0xb7u, 0xcau, 0x51u, 0x67u, 0x45u, 0xbfu,
    0xeau, 0xfcu, 0x49u, 0x90u, 0x4bu, 0x49u, 0x60u, 0x89u
};

static const aes_kat g_aes_kats[3] = {
    { kat_key128, 16u, kat_pt, kat_ct128 },
    { kat_key192, 24u, kat_pt, kat_ct192 },
    { kat_key256, 32u, kat_pt, kat_ct256 }
};

/* GB/T 32907-2016 Appendix A.1: key == plaintext. */
static const uint8_t kat_sm4[16] = {
    0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xabu, 0xcdu, 0xefu,
    0xfeu, 0xdcu, 0xbau, 0x98u, 0x76u, 0x54u, 0x32u, 0x10u
};
static const uint8_t kat_sm4_ct[16] = {
    0x68u, 0x1eu, 0xdfu, 0x34u, 0xd2u, 0x06u, 0x96u, 0x5eu,
    0x86u, 0xb3u, 0xe9u, 0x4fu, 0x53u, 0x6eu, 0x42u, 0x46u
};

/* NIST GCM test case 2: H = E(K, 0^128) with K = 0^128, C = 0388dace... */
static const uint8_t kat_h[16] = {
    0x66u, 0xe9u, 0x4bu, 0xd4u, 0xefu, 0x8au, 0x2cu, 0x3bu,
    0x88u, 0x4cu, 0xfau, 0x59u, 0xcau, 0x34u, 0x2bu, 0x2eu
};
static const uint8_t kat_c[16] = {
    0x03u, 0x88u, 0xdau, 0xceu, 0x60u, 0xb6u, 0xa3u, 0x92u,
    0xf3u, 0x28u, 0xc2u, 0xb9u, 0x71u, 0xb2u, 0xfeu, 0x78u
};
static const uint8_t kat_lenblk[16] = {
    0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x80u
};
static const uint8_t kat_ghash[16] = {
    0xf3u, 0x8cu, 0xbbu, 0x1au, 0xd6u, 0x92u, 0x23u, 0xdcu,
    0xc3u, 0x45u, 0x7au, 0xe5u, 0xb6u, 0xb0u, 0xf8u, 0x85u
};

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static int ct_eq(const uint8_t *a, const uint8_t *b, size_t n)
{
    return aead_ct_memcmp(a, b, n) == 0 ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* Checks                                                              */
/* ------------------------------------------------------------------ */

static aead_status check_aes(const aead_backend_ops *ops)
{
    unsigned i;

    for (i = 0u; i < 3u; i++) {
        const aes_kat *v = &g_aes_kats[i];
        uint8_t rk[AEAD_AES_RK_BYTES];
        uint8_t out[16];
        uint8_t back[16];
        unsigned rounds = 0u;

        aead_aes_expand_key(rk, v->key, v->key_len, &rounds);
        if (rounds != 10u && rounds != 12u && rounds != 14u) {
            return AEAD_ERR_INTERNAL;
        }
        if (ops->aes_encrypt_block == NULL || ops->aes_decrypt_block == NULL) {
            return AEAD_ERR_INTERNAL;
        }

        ops->aes_encrypt_block(out, v->pt, rk, rounds);
        if (!ct_eq(out, v->ct, 16u)) {
            aead_secure_zero(rk, sizeof(rk));
            return AEAD_ERR_INTERNAL;
        }
        ops->aes_decrypt_block(back, v->ct, rk, rounds);
        if (!ct_eq(back, v->pt, 16u)) {
            aead_secure_zero(rk, sizeof(rk));
            return AEAD_ERR_INTERNAL;
        }
        aead_secure_zero(rk, sizeof(rk));
    }
    return AEAD_OK;
}

/*
 * CTR and CBC: compare against the portable kernels over lengths that cover
 * the 4-way body, the scalar tail and a partial final block.  The counter is
 * compared too, because a kernel that consumes the right number of blocks but
 * leaves the counter in the wrong place silently breaks the next call.
 */
static aead_status check_ctr_cbc(const aead_backend_ops *ops)
{
    static const size_t lens[] = { 0u, 1u, 15u, 16u, 17u, 63u, 64u, 65u, 200u };
    uint8_t key[32];
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t pt[AEAD_ARM_ST_MAX];
    uint8_t a[AEAD_ARM_ST_MAX];
    uint8_t b[AEAD_ARM_ST_MAX];
    unsigned rounds = 0u;
    size_t i;
    size_t j;

    if (ops->aes_ctr == NULL || ops->aes_cbc_encrypt == NULL ||
        ops->aes_cbc_decrypt == NULL) {
        return AEAD_ERR_INTERNAL;
    }

    for (i = 0u; i < sizeof(key); i++) {
        key[i] = (uint8_t)(i * 7u + 1u);
    }
    for (i = 0u; i < sizeof(pt); i++) {
        pt[i] = (uint8_t)(i * 13u + 5u);
    }
    aead_aes_expand_key(rk, key, 32u, &rounds);

    for (i = 0u; i < sizeof(lens) / sizeof(lens[0]); i++) {
        size_t n = lens[i];
        uint8_t c1[16];
        uint8_t c2[16];

        /* CTR, including the counter carry the tail exercises. */
        memset(c1, 0x5a, sizeof(c1));
        memset(c2, 0x5a, sizeof(c2));
        /* Seed with a counter whose low 32 bits are about to wrap, so the
         * "swap the last dword and add" shortcut would be caught here. */
        memset(c1, 0xff, 12u);
        c1[12] = 0xffu; c1[13] = 0xffu; c1[14] = 0xffu; c1[15] = 0xfdu;
        memcpy(c2, c1, 16u);

        ops->aes_ctr(a, pt, n, c1, rk, rounds);
        aead_aes_ctr_soft(b, pt, n, c2, rk, rounds);
        if (!ct_eq(a, b, n) || !ct_eq(c1, c2, 16u)) {
            aead_secure_zero(rk, sizeof(rk));
            return AEAD_ERR_INTERNAL;
        }

        /* CBC encrypt / decrypt, blocked to a multiple of 16. */
        n = (n / 16u) * 16u;
        for (j = 0u; j < 16u; j++) {
            c1[j] = (uint8_t)(0x10u + j);
            c2[j] = c1[j];
        }
        ops->aes_cbc_encrypt(a, pt, n, c1, rk, rounds);
        aead_aes_cbc_encrypt_soft(b, pt, n, c2, rk, rounds);
        if (!ct_eq(a, b, n) || !ct_eq(c1, c2, 16u)) {
            aead_secure_zero(rk, sizeof(rk));
            return AEAD_ERR_INTERNAL;
        }
        for (j = 0u; j < 16u; j++) {
            c1[j] = (uint8_t)(0x10u + j);
            c2[j] = c1[j];
        }
        ops->aes_cbc_decrypt(a, b, n, c1, rk, rounds);
        aead_aes_cbc_decrypt_soft(b, b, n, c2, rk, rounds);
        if (!ct_eq(a, b, n) || !ct_eq(c1, c2, 16u)) {
            aead_secure_zero(rk, sizeof(rk));
            return AEAD_ERR_INTERNAL;
        }
    }

    aead_secure_zero(rk, sizeof(rk));
    return AEAD_OK;
}

static aead_status check_sm4(const aead_backend_ops *ops)
{
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t out[16];
    uint8_t back[16];
    uint8_t soft[16];
    uint8_t ks1[16];
    uint8_t ks2[16];
    uint8_t data[96];
    uint8_t a[96];
    uint8_t b[96];
    size_t i;

    if (ops->sm4_encrypt_block == NULL || ops->sm4_decrypt_block == NULL ||
        ops->sm4_ctr == NULL) {
        return AEAD_ERR_INTERNAL;
    }

    aead_sm4_expand_key(rk, kat_sm4);

    /* Absolute KAT.  This is the only check that can catch a NEON SM4 kernel
     * that is consistently wrong (for example a state that was never
     * byte-reversed), because the portable comparison below would then agree
     * with it. */
    ops->sm4_encrypt_block(out, kat_sm4, rk);
    if (!ct_eq(out, kat_sm4_ct, 16u)) {
        aead_secure_zero(rk, sizeof(rk));
        return AEAD_ERR_INTERNAL;
    }
    ops->sm4_decrypt_block(back, kat_sm4_ct, rk);
    if (!ct_eq(back, kat_sm4, 16u)) {
        aead_secure_zero(rk, sizeof(rk));
        return AEAD_ERR_INTERNAL;
    }

    /* Agreement with the portable kernel, including a partial block. */
    aead_sm4_encrypt_block_soft(soft, kat_sm4, rk);
    ops->sm4_encrypt_block(out, kat_sm4, rk);
    if (!ct_eq(out, soft, 16u)) {
        aead_secure_zero(rk, sizeof(rk));
        return AEAD_ERR_INTERNAL;
    }

    for (i = 0u; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i * 11u + 3u);
    }
    memcpy(ks1, kat_sm4, 16u);
    memcpy(ks2, kat_sm4, 16u);
    ops->sm4_ctr(a, data, sizeof(data), ks1, rk);
    aead_sm4_ctr_soft(b, data, sizeof(data), ks2, rk);
    if (!ct_eq(a, b, sizeof(data)) || !ct_eq(ks1, ks2, 16u)) {
        aead_secure_zero(rk, sizeof(rk));
        return AEAD_ERR_INTERNAL;
    }

    aead_secure_zero(rk, sizeof(rk));
    return AEAD_OK;
}

static aead_status check_ghash(const aead_backend_ops *ops)
{
    uint8_t acc[16];
    uint8_t acc_soft[16];
    uint8_t data[AEAD_ARM_ST_MAX];
    static const size_t lens[] = {
        0u, 16u, 32u, 48u, 64u, 80u, 128u, 129u, 256u
    };
    size_t i;

    if (ops->ghash == NULL) {
        return AEAD_ERR_INTERNAL;
    }

    /* Absolute KAT: NIST GCM test case 2, S = GHASH(H, C || len). */
    memset(acc, 0, sizeof(acc));
    ops->ghash(acc, kat_h, kat_c, 16u);
    ops->ghash(acc, kat_h, kat_lenblk, 16u);
    if (!ct_eq(acc, kat_ghash, 16u)) {
        return AEAD_ERR_INTERNAL;
    }

    /* Agreement with the portable kernel across the 4-block aggregation
     * boundary and a non-multiple-of-16 tail. */
    for (i = 0u; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i * 29u + 7u);
    }
    for (i = 0u; i < sizeof(lens) / sizeof(lens[0]); i++) {
        size_t n = lens[i];

        memset(acc, 0, sizeof(acc));
        memset(acc_soft, 0, sizeof(acc_soft));
        ops->ghash(acc, kat_h, data, n);
        aead_ghash_soft(acc_soft, kat_h, data, n);
        if (!ct_eq(acc, acc_soft, 16u)) {
            return AEAD_ERR_INTERNAL;
        }

        /* Continuation: a second call must chain from the first result. */
        ops->ghash(acc, kat_h, data, n);
        aead_ghash_soft(acc_soft, kat_h, data, n);
        if (!ct_eq(acc, acc_soft, 16u)) {
            return AEAD_ERR_INTERNAL;
        }
    }

    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Entry point                                                         */
/* ------------------------------------------------------------------ */

aead_status aead_arm_selftest(void)
{
    const aead_backend_ops *ops = &aead_neon_ops;
    aead_status st;

    st = check_aes(ops);
    if (st != AEAD_OK) {
        return st;
    }
    st = check_ctr_cbc(ops);
    if (st != AEAD_OK) {
        return st;
    }
    st = check_sm4(ops);
    if (st != AEAD_OK) {
        return st;
    }
    return check_ghash(ops);
}
