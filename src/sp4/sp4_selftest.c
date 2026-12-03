/*
 * sp4_selftest.c -- known-answer and differential self-test for src/sp4.
 *
 * Compiled WITHOUT any ISA flag on purpose: it only calls through the function
 * pointers of the published table, so it cannot execute an instruction the CPU
 * lacks.  A kernel that is wrong in the same way as the dispatcher is therefore
 * caught here (it reaches the kernel directly), and a kernel that is correct
 * but never dispatched is caught by the per-backend-use counters instead.
 *
 * The AES-128 vector is the FIPS-197 Appendix C value; the ChaCha20 vector is
 * RFC 8439 section 2.4.2.  Every key length is additionally checked against
 * the portable kernel over a non-broadcast pattern (several lengths, in place
 * and out of place), because a KAT on one length cannot see a counter or
 * chaining bug.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_sp4_internal.h"
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Vectors                                                             */
/* ------------------------------------------------------------------ */

static const uint8_t sp4_aes128_key[16] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f
};
static const uint8_t sp4_aes128_pt[16] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
};
static const uint8_t sp4_aes128_ct[16] = {
    0x69, 0xc4, 0xe0, 0xd8, 0x6a, 0x7b, 0x04, 0x30,
    0xd8, 0xcd, 0xb7, 0x80, 0x70, 0xb4, 0xc5, 0x5a
};

static const uint8_t sp4_chacha_key[32] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
    0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f
};
static const uint8_t sp4_chacha_nonce[12] = {
    0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0x00, 0x4a, 0x00, 0x00, 0x00, 0x00
};
static const uint8_t sp4_chacha_ks[64] = {
    0x10, 0xf1, 0xe7, 0xe4, 0xd1, 0x3b, 0x59, 0x15,
    0x50, 0x0f, 0xdd, 0x1f, 0xa3, 0x20, 0x71, 0xc4,
    0xc7, 0xd1, 0xf4, 0xc7, 0x33, 0xc0, 0x68, 0x03,
    0x04, 0x22, 0xaa, 0x9a, 0xc3, 0xd4, 0x6c, 0x4e,
    0xd2, 0x82, 0x64, 0x46, 0x07, 0x9f, 0xaa, 0x09,
    0x14, 0xc2, 0xd7, 0x05, 0xd9, 0x8b, 0x02, 0xa2,
    0xb5, 0x12, 0x9c, 0xd1, 0xde, 0x16, 0x4e, 0xb9,
    0xcb, 0xd0, 0x83, 0xe8, 0xa2, 0x50, 0x3c, 0x4e
};

/* ------------------------------------------------------------------ */
/* Checks                                                              */
/* ------------------------------------------------------------------ */

/* AES-128 known answer (FIPS-197 Appendix C). */
static int sp4_check_kat(const aead_backend_ops *ops, const uint8_t *rk,
                         unsigned rounds)
{
    uint8_t out[16];

    ops->aes_encrypt_block(out, sp4_aes128_pt, rk, rounds);
    if (memcmp(out, sp4_aes128_ct, 16u) != 0) {
        return 0;
    }
    ops->aes_decrypt_block(out, sp4_aes128_ct, rk, rounds);
    return memcmp(out, sp4_aes128_pt, 16u) == 0;
}

/* Encrypt/decrypt parity with the portable kernel for one key length. */
static int sp4_check_block_parity(const aead_backend_ops *ops,
                                  const uint8_t *key, size_t key_len,
                                  unsigned rounds)
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t pt[16];
    uint8_t got[16];
    uint8_t ref[16];
    unsigned i;
    unsigned r = 0u;

    aead_aes_expand_key(rk, key, key_len, &r);
    if (r != rounds) {
        return 0;
    }
    for (i = 0u; i < 16u; i++) {
        pt[i] = (uint8_t)(i * 13u + 1u);
    }
    ops->aes_encrypt_block(got, pt, rk, rounds);
    aead_aes_encrypt_block_soft(ref, pt, rk, rounds);
    if (memcmp(got, ref, 16u) != 0) {
        return 0;
    }
    ops->aes_decrypt_block(got, ref, rk, rounds);
    aead_aes_decrypt_block_soft(ref, ref, rk, rounds);
    if (memcmp(got, ref, 16u) != 0) {
        return 0;
    }
    return 1;
}

static int sp4_check_ctr(const aead_backend_ops *ops, const uint8_t *key,
                         size_t key_len, unsigned rounds)
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t ctr[16];
    uint8_t buf[257];
    uint8_t got[257];
    uint8_t ref[257];
    size_t len;
    unsigned r = 0u;

    aead_aes_expand_key(rk, key, key_len, &r);

    for (len = 0u; len <= sizeof(buf); len++) {
        size_t i;

        for (i = 0u; i < len; i++) {
            buf[i] = (uint8_t)(i * 31u + 7u);
        }
        memset(ctr, 0, sizeof(ctr));
        ops->aes_ctr(got, buf, len, ctr, rk, rounds);

        memset(ctr, 0, sizeof(ctr));
        aead_aes_ctr_soft(ref, buf, len, ctr, rk, rounds);
        if (memcmp(got, ref, len) != 0) {
            return 0;
        }

        memcpy(got, buf, len);
        memset(ctr, 0, sizeof(ctr));
        ops->aes_ctr(got, got, len, ctr, rk, rounds);
        memset(ctr, 0, sizeof(ctr));
        aead_aes_ctr_soft(ref, buf, len, ctr, rk, rounds);
        if (memcmp(got, ref, len) != 0) {
            return 0;
        }
    }
    return 1;
}

static int sp4_check_cbc(const aead_backend_ops *ops, const uint8_t *key,
                         size_t key_len, unsigned rounds)
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t iv[16];
    uint8_t buf[128];
    uint8_t enc[128];
    uint8_t dec[128];
    uint8_t ref[128];
    unsigned r = 0u;
    size_t len;
    size_t i;

    aead_aes_expand_key(rk, key, key_len, &r);
    for (i = 0u; i < sizeof(buf); i++) {
        buf[i] = (uint8_t)(i * 17u + 3u);
    }

    for (len = 16u; len <= sizeof(buf); len += 16u) {
        memset(iv, 0x5a, sizeof(iv));
        ops->aes_cbc_encrypt(enc, buf, len, iv, rk, rounds);
        memset(iv, 0x5a, sizeof(iv));
        aead_aes_cbc_encrypt_soft(ref, buf, len, iv, rk, rounds);
        if (memcmp(enc, ref, len) != 0) {
            return 0;
        }
        memset(iv, 0x5a, sizeof(iv));
        ops->aes_cbc_decrypt(dec, enc, len, iv, rk, rounds);
        if (memcmp(dec, buf, len) != 0) {
            return 0;
        }
        memcpy(dec, enc, len);
        memset(iv, 0x5a, sizeof(iv));
        ops->aes_cbc_decrypt(dec, dec, len, iv, rk, rounds);
        if (memcmp(dec, buf, len) != 0) {
            return 0;
        }
    }
    return 1;
}

static int sp4_check_chacha(const aead_backend_ops *ops)
{
    uint8_t in[64];
    uint8_t out[64];
    unsigned i;

    for (i = 0u; i < sizeof(in); i++) {
        in[i] = 0u;
    }
    ops->chacha20_xor(out, in, sizeof(in), sp4_chacha_key, sp4_chacha_nonce, 1u);
    return memcmp(out, sp4_chacha_ks, sizeof(out)) == 0;
}

static int sp4_check_ghash(const aead_backend_ops *ops)
{
    static const uint8_t h[16] = {
        0x66, 0xe9, 0x4b, 0xd4, 0xef, 0x8a, 0x2c, 0x3b,
        0x88, 0x4c, 0xfa, 0x59, 0xca, 0x34, 0x2b, 0x2e
    };
    static const uint8_t data[16] = {
        0x03, 0x88, 0xda, 0xce, 0x60, 0xb6, 0xa3, 0x92,
        0xf3, 0x28, 0xc7, 0xb5, 0xa1, 0x82, 0x1d, 0x4f
    };
    uint8_t got[16];
    uint8_t ref[16];

    memset(got, 0, sizeof(got));
    ops->ghash(got, h, data, sizeof(data));
    memset(ref, 0, sizeof(ref));
    aead_ghash_soft(ref, h, data, sizeof(data));
    return memcmp(got, ref, sizeof(got)) == 0;
}

static int sp4_check_poly1305(const aead_backend_ops *ops)
{
    static const uint8_t key[32] = {
        0x85, 0xd6, 0xbe, 0x78, 0x57, 0x55, 0x6d, 0x33,
        0x7f, 0x44, 0x52, 0xfe, 0x42, 0xd5, 0x06, 0xa8,
        0x01, 0x03, 0x80, 0x8a, 0xfb, 0x0d, 0xb2, 0xfd,
        0x4a, 0xbf, 0xf6, 0xaf, 0x41, 0x49, 0xf5, 0x1b
    };
    static const uint8_t msg[16] = {
        0x43, 0x72, 0x79, 0x70, 0x74, 0x6f, 0x67, 0x72,
        0x61, 0x70, 0x68, 0x69, 0x63, 0x20, 0x46, 0x6f
    };
    uint8_t got[16];
    uint8_t ref[16];

    ops->poly1305(got, key, msg, sizeof(msg));
    aead_poly1305_soft(ref, key, msg, sizeof(msg));
    return memcmp(got, ref, sizeof(got)) == 0;
}

/* SM4: slots 5/6/7 of every SP4 table publish the portable SM4 kernels.  They
 * are real function pointers, not NULL, so a table that wires them up in the
 * wrong order (or to the wrong kernel) still passes every AES check above.
 * The absolute vector is GB/T 32907-2016 Appendix A.1; the two directions are
 * pinned separately because the failure mode here is exactly a swap. */
static int sp4_check_sm4(const aead_backend_ops *ops)
{
    static const uint8_t key[16] = {
        0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef,
        0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54, 0x32, 0x10
    };
    static const uint8_t pt[16] = {
        0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef,
        0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54, 0x32, 0x10
    };
    static const uint8_t ct[16] = {
        0x68, 0x1e, 0xdf, 0x34, 0xd2, 0x06, 0x96, 0x5e,
        0x86, 0xb3, 0xe9, 0x4f, 0x53, 0x6e, 0x42, 0x46
    };
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t got[16];

    aead_sm4_expand_key(rk, key);

    ops->sm4_encrypt_block(got, pt, rk);
    if (memcmp(got, ct, 16u) != 0) {
        return 0;
    }
    ops->sm4_decrypt_block(got, ct, rk);
    return memcmp(got, pt, 16u) == 0;
}

/* ------------------------------------------------------------------ */
/* Entry point                                                         */
/* ------------------------------------------------------------------ */

aead_status aead_sp4_selftest(aead_backend backend)
{
    const aead_backend_ops *ops = NULL;
    static const uint8_t key192[24] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17
    };
    static const uint8_t key256[32] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
        0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f
    };

    switch (backend) {
#if defined(__riscv) && (__riscv_xlen == 64)
    case AEAD_BACKEND_RISCV64:
        ops = &aead_riscv64_ops;
        break;
#endif
#if defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)
    case AEAD_BACKEND_PPC64LE:
        ops = &aead_ppc64le_ops;
        break;
#endif
#if defined(__s390x__)
    case AEAD_BACKEND_S390X:
        ops = &aead_s390x_ops;
        break;
#endif
#if defined(__mips__) && (_MIPS_SIM == _ABI64 || _MIPS_SIM == _ABIN32)
    case AEAD_BACKEND_MIPS64:
        ops = &aead_mips64_ops;
        break;
#endif
#if defined(__loongarch__) && (__loongarch_grlen == 64)
    case AEAD_BACKEND_LOONGARCH:
        ops = &aead_loongarch_ops;
        break;
#endif
    default:
        return AEAD_ERR_NOT_SUPPORTED;
    }

    if (ops == NULL) {
        return AEAD_ERR_NOT_SUPPORTED;
    }

    {
        uint8_t rk[AEAD_AES_RK_BYTES];
        unsigned r = 0u;

        aead_aes_expand_key(rk, sp4_aes128_key, sizeof(sp4_aes128_key), &r);
        if (!sp4_check_kat(ops, rk, r)) {
            return AEAD_ERR_INTERNAL;
        }
    }

    if (!sp4_check_block_parity(ops, sp4_aes128_key, sizeof(sp4_aes128_key), 10u) ||
        !sp4_check_block_parity(ops, key192, sizeof(key192), 12u) ||
        !sp4_check_block_parity(ops, key256, sizeof(key256), 14u)) {
        return AEAD_ERR_INTERNAL;
    }

    if (!sp4_check_ctr(ops, sp4_aes128_key, sizeof(sp4_aes128_key), 10u) ||
        !sp4_check_ctr(ops, key192, sizeof(key192), 12u) ||
        !sp4_check_ctr(ops, key256, sizeof(key256), 14u)) {
        return AEAD_ERR_INTERNAL;
    }

    if (!sp4_check_cbc(ops, sp4_aes128_key, sizeof(sp4_aes128_key), 10u) ||
        !sp4_check_cbc(ops, key192, sizeof(key192), 12u) ||
        !sp4_check_cbc(ops, key256, sizeof(key256), 14u)) {
        return AEAD_ERR_INTERNAL;
    }

    if (ops->chacha20_xor != NULL && !sp4_check_chacha(ops)) {
        return AEAD_ERR_INTERNAL;
    }

    if (ops->ghash != NULL && !sp4_check_ghash(ops)) {
        return AEAD_ERR_INTERNAL;
    }

    if (ops->poly1305 != NULL && !sp4_check_poly1305(ops)) {
        return AEAD_ERR_INTERNAL;
    }

    /* SM4 slots are always non-NULL in the SP4 tables (they publish the
     * portable kernels), so this check is unconditional. */
    if (!sp4_check_sm4(ops)) {
        return AEAD_ERR_INTERNAL;
    }

    return AEAD_OK;
}
