/*
 * x86_ops.c -- the five x86-64 backend tables and their counting shims.
 *
 * WHY THIS FILE EXISTS SEPARATELY
 * ------------------------------
 * The kernels live in translation units compiled with the ISA flags they need.
 * The *tables* are policy: which kernel a given backend id publishes, and what
 * its per-kernel counter is.  Several kernels are shared between tables (the
 * AES-NI single-block code backs both AESNI and AVX2; the 512-bit VAES kernels
 * back both AVX512 and GFNI; the portable SM4 kernels back every table except
 * GFNI).  A counter incremented inside such a shared kernel body could not name
 * the table that dispatched to it, which is exactly the attribution defect
 * (S1) aead_cpu.h requires the counters to expose.  The increment therefore
 * sits in a per-table shim, the same shape src/core/aead_dispatch.c uses for
 * the portable kernels.
 *
 * This file is compiled WITHOUT any ISA flag on purpose: it only calls through
 * the extern kernel symbols, so it can never execute an instruction the CPU
 * lacks.  In a shipped build the shims do not exist (AEAD_X86_NOTE expands to
 * nothing and the tables point straight at the kernels), so there is no extra
 * call and no counter table in the binary.
 *
 * Copyright waived (CC0-1.0).
 */

#include "aead_x86_internal.h"
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

#if defined(AEAD_TESTING) || defined(AEAD_ENABLE_TEST_HOOKS)

/* ------------------------------------------------------------------ */
/* Counting shims, one per (table, kernel) pair                        */
/* ------------------------------------------------------------------ */

#define SHIM_BLOCK(nm, BE, target)                                            \
    static void nm(uint8_t out[16], const uint8_t in[16],                     \
                   const uint8_t *rk, unsigned rounds)                        \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        target(out, in, rk, rounds);                                          \
    }

#define SHIM_CTR(nm, BE, target)                                              \
    static void nm(uint8_t *out, const uint8_t *in, size_t len,               \
                   uint8_t ctr[16], const uint8_t *rk, unsigned rounds)       \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        target(out, in, len, ctr, rk, rounds);                                \
    }

#define SHIM_CBC(nm, BE, target)                                              \
    static void nm(uint8_t *out, const uint8_t *in, size_t len,               \
                   uint8_t iv[16], const uint8_t *rk, unsigned rounds)        \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        target(out, in, len, iv, rk, rounds);                                 \
    }

#define SHIM_SM4_BLOCK(nm, BE, target)                                        \
    static void nm(uint8_t out[16], const uint8_t in[16],                     \
                   const uint8_t *rk)                                         \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        target(out, in, rk);                                                  \
    }

#define SHIM_SM4_CTR(nm, BE, target)                                          \
    static void nm(uint8_t *out, const uint8_t *in, size_t len,               \
                   uint8_t ctr[16], const uint8_t *rk)                        \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        target(out, in, len, ctr, rk);                                        \
    }

#define SHIM_GHASH(nm, BE, target)                                            \
    static void nm(uint8_t acc[16], const uint8_t *h, const uint8_t *data,    \
                   size_t len)                                                \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        target(acc, h, data, len);                                            \
    }

#define SHIM_CHACHA(nm, BE, target)                                           \
    static void nm(uint8_t *out, const uint8_t *in, size_t len,               \
                   const uint8_t key[32], const uint8_t nonce[12],            \
                   uint32_t counter)                                          \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        target(out, in, len, key, nonce, counter);                            \
    }

#define SHIM_CAMELLIA(nm, BE, target)                                         \
    static size_t nm(uint8_t *out, const uint8_t *in, size_t nblocks,         \
                     const uint8_t *rk, unsigned rounds)                      \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        return target(out, in, nblocks, rk, rounds);                          \
    }

#define SHIM_ARIA(nm, BE, target)                                             \
    static size_t nm(uint8_t *out, const uint8_t *in, size_t nblocks,         \
                     const uint8_t *rk, unsigned rounds)                      \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        return target(out, in, nblocks, rk, rounds);                          \
    }

#define SHIM_DES(nm, BE, target)                                              \
    static size_t nm(uint8_t *out, const uint8_t *in, size_t nblocks,         \
                     const uint64_t *rk, int decrypt)                         \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        return target(out, in, nblocks, rk, decrypt);                         \
    }

#define SHIM_DES_EDE3(nm, BE, target)                                         \
    static size_t nm(uint8_t *out, const uint8_t *in, size_t nblocks,         \
                     const uint64_t *rk1, const uint64_t *rk2,                \
                     const uint64_t *rk3, int decrypt)                        \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        return target(out, in, nblocks, rk1, rk2, rk3, decrypt);              \
    }

#define SHIM_SEED(nm, BE, target)                                             \
    static size_t nm(uint8_t *out, const uint8_t *in, size_t nblocks,         \
                     const uint32_t *rk, unsigned rounds)                     \
    {                                                                         \
        AEAD_X86_NOTE(BE);                                                    \
        return target(out, in, nblocks, rk, rounds);                          \
    }

/* AES-NI */
SHIM_BLOCK(aesni_c_enc, AEAD_BACKEND_AESNI, aead_aesni_encrypt_block)
SHIM_BLOCK(aesni_c_dec, AEAD_BACKEND_AESNI, aead_aesni_decrypt_block)
SHIM_CTR(aesni_c_ctr, AEAD_BACKEND_AESNI, aead_aesni_ctr)
SHIM_CBC(aesni_c_cbc_enc, AEAD_BACKEND_AESNI, aead_aesni_cbc_encrypt)
SHIM_CBC(aesni_c_cbc_dec, AEAD_BACKEND_AESNI, aead_aesni_cbc_decrypt)
SHIM_SM4_BLOCK(aesni_c_sm4_enc, AEAD_BACKEND_AESNI,
               aead_sm4_encrypt_block_soft)
SHIM_SM4_BLOCK(aesni_c_sm4_dec, AEAD_BACKEND_AESNI,
               aead_sm4_decrypt_block_soft)
SHIM_SM4_CTR(aesni_c_sm4_ctr, AEAD_BACKEND_AESNI, aead_sm4_ctr_soft)
SHIM_GHASH(aesni_c_ghash, AEAD_BACKEND_AESNI, aead_ghash_pclmul)
SHIM_CHACHA(aesni_c_chacha, AEAD_BACKEND_AESNI, aead_chacha20_xor)
SHIM_ARIA(aesni_c_aria, AEAD_BACKEND_AESNI, aead_aria_aesni_blocks)
SHIM_CAMELLIA(aesni_c_camellia, AEAD_BACKEND_AESNI,
             aead_camellia_aesni_blocks)
SHIM_DES(aesni_c_des, AEAD_BACKEND_AESNI,
         aead_des_bitsliced_blocks)
SHIM_DES_EDE3(aesni_c_des3, AEAD_BACKEND_AESNI,
             aead_des_ede3_bitsliced_blocks)
SHIM_SEED(aesni_c_seed, AEAD_BACKEND_AESNI, aead_seed_aesni_blocks)

/* AVX2 */
SHIM_BLOCK(avx2_c_enc, AEAD_BACKEND_AVX2, aead_aesni_encrypt_block)
SHIM_BLOCK(avx2_c_dec, AEAD_BACKEND_AVX2, aead_aesni_decrypt_block)
SHIM_CTR(avx2_c_ctr, AEAD_BACKEND_AVX2, aead_avx2_ctr)
SHIM_CBC(avx2_c_cbc_enc, AEAD_BACKEND_AVX2, aead_avx2_cbc_encrypt)
SHIM_CBC(avx2_c_cbc_dec, AEAD_BACKEND_AVX2, aead_avx2_cbc_decrypt)
SHIM_SM4_BLOCK(avx2_c_sm4_enc, AEAD_BACKEND_AVX2,
               aead_sm4_encrypt_block_soft)
SHIM_SM4_BLOCK(avx2_c_sm4_dec, AEAD_BACKEND_AVX2,
               aead_sm4_decrypt_block_soft)
SHIM_SM4_CTR(avx2_c_sm4_ctr, AEAD_BACKEND_AVX2, aead_sm4_ctr_soft)
SHIM_GHASH(avx2_c_ghash, AEAD_BACKEND_AVX2, aead_ghash_pclmul)
SHIM_CHACHA(avx2_c_chacha, AEAD_BACKEND_AVX2, aead_chacha20_xor_avx2)
SHIM_ARIA(avx2_c_aria, AEAD_BACKEND_AVX2, aead_aria_aesni_blocks)
SHIM_CAMELLIA(avx2_c_camellia, AEAD_BACKEND_AVX2,
             aead_camellia_aesni_blocks)
SHIM_DES(avx2_c_des, AEAD_BACKEND_AVX2,
         aead_des_bitsliced_blocks)
SHIM_DES_EDE3(avx2_c_des3, AEAD_BACKEND_AVX2,
             aead_des_ede3_bitsliced_blocks)
SHIM_SEED(avx2_c_seed, AEAD_BACKEND_AVX2, aead_seed_aesni_blocks)

/* VAES (256-bit) */
SHIM_BLOCK(vaes_c_enc, AEAD_BACKEND_VAES, aead_vaes_encrypt_block)
SHIM_BLOCK(vaes_c_dec, AEAD_BACKEND_VAES, aead_vaes_decrypt_block)
SHIM_CTR(vaes_c_ctr, AEAD_BACKEND_VAES, aead_vaes_ctr)
SHIM_CBC(vaes_c_cbc_enc, AEAD_BACKEND_VAES, aead_vaes_cbc_encrypt)
SHIM_CBC(vaes_c_cbc_dec, AEAD_BACKEND_VAES, aead_vaes_cbc_decrypt)
SHIM_SM4_BLOCK(vaes_c_sm4_enc, AEAD_BACKEND_VAES,
               aead_sm4_encrypt_block_soft)
SHIM_SM4_BLOCK(vaes_c_sm4_dec, AEAD_BACKEND_VAES,
               aead_sm4_decrypt_block_soft)
SHIM_SM4_CTR(vaes_c_sm4_ctr, AEAD_BACKEND_VAES, aead_sm4_ctr_soft)
SHIM_GHASH(vaes_c_ghash, AEAD_BACKEND_VAES, aead_ghash_pclmul)
SHIM_CHACHA(vaes_c_chacha, AEAD_BACKEND_VAES, aead_chacha20_xor_avx2)
SHIM_ARIA(vaes_c_aria, AEAD_BACKEND_VAES, aead_aria_aesni_blocks)
SHIM_CAMELLIA(vaes_c_camellia, AEAD_BACKEND_VAES,
             aead_camellia_aesni_blocks)
SHIM_DES(vaes_c_des, AEAD_BACKEND_VAES,
         aead_des_bitsliced_blocks)
SHIM_DES_EDE3(vaes_c_des3, AEAD_BACKEND_VAES,
             aead_des_ede3_bitsliced_blocks)
SHIM_SEED(vaes_c_seed, AEAD_BACKEND_VAES, aead_seed_aesni_blocks)

/* AVX-512 (VAES + VPCLMUL, no GFNI) */
SHIM_BLOCK(avx512_c_enc, AEAD_BACKEND_AVX512, aead_avx512_encrypt_block)
SHIM_BLOCK(avx512_c_dec, AEAD_BACKEND_AVX512, aead_avx512_decrypt_block)
SHIM_CTR(avx512_c_ctr, AEAD_BACKEND_AVX512, aead_avx512_ctr)
SHIM_CBC(avx512_c_cbc_enc, AEAD_BACKEND_AVX512, aead_avx512_cbc_encrypt)
SHIM_CBC(avx512_c_cbc_dec, AEAD_BACKEND_AVX512, aead_avx512_cbc_decrypt)
SHIM_SM4_BLOCK(avx512_c_sm4_enc, AEAD_BACKEND_AVX512,
               aead_sm4_encrypt_block_soft)
SHIM_SM4_BLOCK(avx512_c_sm4_dec, AEAD_BACKEND_AVX512,
               aead_sm4_decrypt_block_soft)
SHIM_SM4_CTR(avx512_c_sm4_ctr, AEAD_BACKEND_AVX512, aead_sm4_ctr_soft)
SHIM_GHASH(avx512_c_ghash, AEAD_BACKEND_AVX512, aead_ghash_vpclmul)
SHIM_CHACHA(avx512_c_chacha, AEAD_BACKEND_AVX512, aead_chacha20_xor_avx512)
SHIM_ARIA(avx512_c_aria, AEAD_BACKEND_AVX512, aead_aria_aesni_blocks)
SHIM_CAMELLIA(avx512_c_camellia, AEAD_BACKEND_AVX512,
             aead_camellia_aesni_blocks)
SHIM_DES(avx512_c_des, AEAD_BACKEND_AVX512,
         aead_des_bitsliced_blocks)
SHIM_DES_EDE3(avx512_c_des3, AEAD_BACKEND_AVX512,
             aead_des_ede3_bitsliced_blocks)
SHIM_SEED(avx512_c_seed, AEAD_BACKEND_AVX512, aead_seed_aesni_blocks)

/* GFNI (adds the SM4 S-box on top of the AVX-512 AES kernels) */
SHIM_BLOCK(gfni_c_enc, AEAD_BACKEND_GFNI, aead_avx512_encrypt_block)
SHIM_BLOCK(gfni_c_dec, AEAD_BACKEND_GFNI, aead_avx512_decrypt_block)
SHIM_CTR(gfni_c_ctr, AEAD_BACKEND_GFNI, aead_avx512_ctr)
SHIM_CBC(gfni_c_cbc_enc, AEAD_BACKEND_GFNI, aead_avx512_cbc_encrypt)
SHIM_CBC(gfni_c_cbc_dec, AEAD_BACKEND_GFNI, aead_avx512_cbc_decrypt)
SHIM_SM4_BLOCK(gfni_c_sm4_enc, AEAD_BACKEND_GFNI, aead_sm4_gfni_encrypt_block)
SHIM_SM4_BLOCK(gfni_c_sm4_dec, AEAD_BACKEND_GFNI, aead_sm4_gfni_decrypt_block)
SHIM_SM4_CTR(gfni_c_sm4_ctr, AEAD_BACKEND_GFNI, aead_sm4_gfni_ctr)
SHIM_GHASH(gfni_c_ghash, AEAD_BACKEND_GFNI, aead_ghash_vpclmul)
SHIM_CHACHA(gfni_c_chacha, AEAD_BACKEND_GFNI, aead_chacha20_xor_avx512)
SHIM_ARIA(gfni_c_aria, AEAD_BACKEND_GFNI, aead_aria_aesni_blocks)
SHIM_CAMELLIA(gfni_c_camellia, AEAD_BACKEND_GFNI,
             aead_camellia_aesni_blocks)
SHIM_DES(gfni_c_des, AEAD_BACKEND_GFNI,
         aead_des_bitsliced_blocks)
SHIM_DES_EDE3(gfni_c_des3, AEAD_BACKEND_GFNI,
             aead_des_ede3_bitsliced_blocks)
SHIM_SEED(gfni_c_seed, AEAD_BACKEND_GFNI, aead_seed_aesni_blocks)

#define AEAD_X86_TABLE(enc, dec, ctr, cbce, cbcd, sm4e, sm4d, sm4c, gh, cc, \
                       fused, xts, aria, camellia, des, des3, seed)         \
    { enc, dec, ctr, cbce, cbcd, sm4e, sm4d, sm4c, gh,                      \
      cc, aead_poly1305_soft, fused, xts, aria, camellia, des, des3, seed }

const aead_backend_ops aead_aesni_ops = AEAD_X86_TABLE(
    aesni_c_enc, aesni_c_dec, aesni_c_ctr, aesni_c_cbc_enc, aesni_c_cbc_dec,
    aesni_c_sm4_enc, aesni_c_sm4_dec, aesni_c_sm4_ctr, aesni_c_ghash,
    aesni_c_chacha, NULL, NULL, aesni_c_aria,
    aesni_c_camellia,
    aesni_c_des, aesni_c_des3, aesni_c_seed);

const aead_backend_ops aead_avx2_ops = AEAD_X86_TABLE(
    avx2_c_enc, avx2_c_dec, avx2_c_ctr, avx2_c_cbc_enc, avx2_c_cbc_dec,
    avx2_c_sm4_enc, avx2_c_sm4_dec, avx2_c_sm4_ctr, avx2_c_ghash,
    avx2_c_chacha, NULL, NULL, avx2_c_aria, avx2_c_camellia,
    avx2_c_des, avx2_c_des3, avx2_c_seed);

const aead_backend_ops aead_vaes_ops = AEAD_X86_TABLE(
    /* xts_bulk stays NULL: aead_xts_vaes512 is a ZMM kernel needing
     * AVX-512F/VL/BW, but the VAES gate only requires YMM.  On a VAES-without-
     * AVX512 CPU the kernel would SIGILL, so XTS takes the portable path. */
    vaes_c_enc, vaes_c_dec, vaes_c_ctr, vaes_c_cbc_enc, vaes_c_cbc_dec,
    vaes_c_sm4_enc, vaes_c_sm4_dec, vaes_c_sm4_ctr, vaes_c_ghash,
    vaes_c_chacha, NULL, NULL, vaes_c_aria,
    vaes_c_camellia,
    vaes_c_des, vaes_c_des3, vaes_c_seed);

const aead_backend_ops aead_avx512_ops = AEAD_X86_TABLE(
    avx512_c_enc, avx512_c_dec, avx512_c_ctr, avx512_c_cbc_enc,
    avx512_c_cbc_dec, avx512_c_sm4_enc, avx512_c_sm4_dec, avx512_c_sm4_ctr,
    avx512_c_ghash, avx512_c_chacha, aead_gcm_vaes512, aead_xts_vaes512,
    avx512_c_aria, avx512_c_camellia,
    avx512_c_des, avx512_c_des3, avx512_c_seed);

const aead_backend_ops aead_gfni_ops = AEAD_X86_TABLE(
    gfni_c_enc, gfni_c_dec, gfni_c_ctr, gfni_c_cbc_enc, gfni_c_cbc_dec,
    gfni_c_sm4_enc, gfni_c_sm4_dec, gfni_c_sm4_ctr, gfni_c_ghash,
    gfni_c_chacha, aead_gcm_vaes512, aead_xts_vaes512,
    gfni_c_aria, gfni_c_camellia,
    gfni_c_des, gfni_c_des3, gfni_c_seed);

#else /* shipped build: straight to the kernels, no shim, no counter */

const aead_backend_ops aead_aesni_ops = {
    aead_aesni_encrypt_block, aead_aesni_decrypt_block, aead_aesni_ctr,
    aead_aesni_cbc_encrypt, aead_aesni_cbc_decrypt,
    aead_sm4_encrypt_block_soft, aead_sm4_decrypt_block_soft,
    aead_sm4_ctr_soft, aead_ghash_pclmul,
    aead_chacha20_xor, aead_poly1305_soft, NULL, NULL,
    aead_aria_aesni_blocks, aead_camellia_aesni_blocks,
    aead_des_bitsliced_blocks, aead_des_ede3_bitsliced_blocks,
    aead_seed_aesni_blocks
};

const aead_backend_ops aead_avx2_ops = {
    aead_aesni_encrypt_block, aead_aesni_decrypt_block, aead_avx2_ctr,
    aead_avx2_cbc_encrypt, aead_avx2_cbc_decrypt,
    aead_sm4_encrypt_block_soft, aead_sm4_decrypt_block_soft,
    aead_sm4_ctr_soft, aead_ghash_pclmul,
    aead_chacha20_xor_avx2, aead_poly1305_soft, NULL, NULL,
    aead_aria_aesni_blocks, aead_camellia_aesni_blocks,
    aead_des_bitsliced_blocks, aead_des_ede3_bitsliced_blocks,
    aead_seed_aesni_blocks
};

const aead_backend_ops aead_vaes_ops = {
    aead_vaes_encrypt_block, aead_vaes_decrypt_block, aead_vaes_ctr,
    aead_vaes_cbc_encrypt, aead_vaes_cbc_decrypt,
    aead_sm4_encrypt_block_soft, aead_sm4_decrypt_block_soft,
    aead_sm4_ctr_soft, aead_ghash_pclmul,
    aead_chacha20_xor_avx2, aead_poly1305_soft, NULL, NULL,
    aead_aria_aesni_blocks, aead_camellia_aesni_blocks,
    aead_des_bitsliced_blocks, aead_des_ede3_bitsliced_blocks,
    aead_seed_aesni_blocks
};

const aead_backend_ops aead_avx512_ops = {
    aead_avx512_encrypt_block, aead_avx512_decrypt_block, aead_avx512_ctr,
    aead_avx512_cbc_encrypt, aead_avx512_cbc_decrypt,
    aead_sm4_encrypt_block_soft, aead_sm4_decrypt_block_soft,
    aead_sm4_ctr_soft, aead_ghash_vpclmul,
    aead_chacha20_xor_avx512, aead_poly1305_soft, aead_gcm_vaes512,
    aead_xts_vaes512, aead_aria_aesni_blocks, aead_camellia_aesni_blocks,
    aead_des_bitsliced_blocks, aead_des_ede3_bitsliced_blocks,
    aead_seed_aesni_blocks
};

const aead_backend_ops aead_gfni_ops = {
    aead_avx512_encrypt_block, aead_avx512_decrypt_block, aead_avx512_ctr,
    aead_avx512_cbc_encrypt, aead_avx512_cbc_decrypt,
    aead_sm4_gfni_encrypt_block, aead_sm4_gfni_decrypt_block,
    aead_sm4_gfni_ctr, aead_ghash_vpclmul,
    aead_chacha20_xor_avx512, aead_poly1305_soft, aead_gcm_vaes512,
    aead_xts_vaes512, aead_aria_aesni_blocks, aead_camellia_aesni_blocks,
    aead_des_bitsliced_blocks, aead_des_ede3_bitsliced_blocks,
    aead_seed_aesni_blocks
};

#endif
