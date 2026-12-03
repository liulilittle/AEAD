/*
 * sp4_ops.c -- the SP4 backend tables.
 *
 * WHY THIS FILE EXISTS SEPARATELY
 * -------------------------------
 * The kernels live in translation units compiled with the exact ISA flags their
 * instructions need (the per-ISA files in this directory).  The *tables* are
 * policy: which kernel a backend id publishes.  This file is compiled WITHOUT
 * any ISA flag on purpose: it only takes the addresses of the kernel symbols,
 * so it can never execute an instruction the CPU lacks.  In a shipped build the
 * tables point straight at the kernels (no counter shims), so there is no
 * extra call.
 *
 * Counting shims (test builds only).  aead_cpu.h requires the per-kernel-use
 * counter to increment inside the kernel invocation that actually ran, at the
 * one choke point that sees every dispatch (aead_dispatch.c for the portable
 * table, x86_ops.c for the x86 tables).  The shared kernel (aes_ilp.c) is
 * published by several backends, so the increment must sit in a per-table shim
 * -- the same reason x86_ops.c exists.  A backend that
 * publishes the portable kernel for a slot (GHASH, Poly1305) is credited for
 * that slot exactly as the x86 tables credit themselves for the portable SM4
 * kernels; the shim calls the published function, so a slot that is selected
 * but never invoked is never counted.
 *
 * A NULL slot means "this backend does not accelerate that primitive" and the
 * dispatcher falls back to the portable kernel (aead_internal.h).
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_sp4_internal.h"
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Slot layout (aead_backend_ops, append-only)                         */
/* ------------------------------------------------------------------ */
/*
 *   0 aes_encrypt_block      1 aes_decrypt_block     2 aes_ctr
 *   3 aes_cbc_encrypt        4 aes_cbc_decrypt      5 sm4_encrypt_block
 *   6 sm4_decrypt_block      7 sm4_ctr              8 ghash
 *   9 chacha20_xor          10 poly1305            11 gcm_fused
 *  12 xts_bulk              13 aria_blocks         14 camellia_blocks
 *  15 des_blocks            16 des_ede3_blocks     17 seed_blocks
 */

#define SP4_SM4_SLOTS                                                        \
    aead_sm4_encrypt_block_soft,                                             \
    aead_sm4_decrypt_block_soft,                                             \
    aead_sm4_ctr_soft

#define SP4_SOFT_TAIL                                                        \
    aead_ghash_soft,                                                         \
    aead_chacha20_xor,                                                   \
    aead_poly1305_soft,                                                      \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL

#if defined(AEAD_TESTING) || defined(AEAD_ENABLE_TEST_HOOKS)
#include "../core/aead_api_internal.h"

/*
 * Generate the eight counting shims for one backend.  `BE` is the backend id
 * without the AEAD_BACKEND_ prefix (RISCV64, PPC64LE, ...).  Each shim calls
 * the published kernel and then notes the backend, matching the x86 tables.
 */
#define SP4_MAKE_SHIMS(BE, AES_ENC, AES_DEC, AES_CTR, CBC_ENC, CBC_DEC,       \
                       GHASH, CHACHA, POLY)                                  \
    static void sp4_s_##BE##_0(uint8_t out[16], const uint8_t in[16],        \
                               const uint8_t *rk, unsigned rounds)           \
    {                                                                        \
        AES_ENC(out, in, rk, rounds);                                        \
        aead_backend_note_use(AEAD_BACKEND_##BE);                            \
    }                                                                        \
    static void sp4_s_##BE##_1(uint8_t out[16], const uint8_t in[16],        \
                               const uint8_t *rk, unsigned rounds)           \
    {                                                                        \
        AES_DEC(out, in, rk, rounds);                                        \
        aead_backend_note_use(AEAD_BACKEND_##BE);                            \
    }                                                                        \
    static void sp4_s_##BE##_2(uint8_t *out, const uint8_t *in, size_t len,  \
                               uint8_t ctr[16], const uint8_t *rk,           \
                               unsigned rounds)                              \
    {                                                                        \
        AES_CTR(out, in, len, ctr, rk, rounds);                              \
        aead_backend_note_use(AEAD_BACKEND_##BE);                            \
    }                                                                        \
    static void sp4_s_##BE##_3(uint8_t *out, const uint8_t *in, size_t len,  \
                               uint8_t iv[16], const uint8_t *rk,            \
                               unsigned rounds)                              \
    {                                                                        \
        CBC_ENC(out, in, len, iv, rk, rounds);                               \
        aead_backend_note_use(AEAD_BACKEND_##BE);                            \
    }                                                                        \
    static void sp4_s_##BE##_4(uint8_t *out, const uint8_t *in, size_t len,  \
                               uint8_t iv[16], const uint8_t *rk,            \
                               unsigned rounds)                              \
    {                                                                        \
        CBC_DEC(out, in, len, iv, rk, rounds);                               \
        aead_backend_note_use(AEAD_BACKEND_##BE);                            \
    }                                                                        \
    static void sp4_s_##BE##_5(uint8_t acc[16], const uint8_t *h,            \
                               const uint8_t *data, size_t len)              \
    {                                                                        \
        GHASH(acc, h, data, len);                                            \
        aead_backend_note_use(AEAD_BACKEND_##BE);                            \
    }                                                                        \
    static void sp4_s_##BE##_6(uint8_t *out, const uint8_t *in, size_t len,  \
                               const uint8_t key[32],                        \
                               const uint8_t nonce[12], uint32_t counter)    \
    {                                                                        \
        CHACHA(out, in, len, key, nonce, counter);                           \
        aead_backend_note_use(AEAD_BACKEND_##BE);                            \
    }                                                                        \
    static void sp4_s_##BE##_7(uint8_t tag[16], const uint8_t key[32],       \
                               const uint8_t *msg, size_t len)               \
    {                                                                        \
        POLY(tag, key, msg, len);                                            \
        aead_backend_note_use(AEAD_BACKEND_##BE);                            \
    }

#endif /* test hooks */

/* ------------------------------------------------------------------ */
/* RISC-V 64                                                            */
/* ------------------------------------------------------------------ */

#if defined(__riscv) && (__riscv_xlen == 64)

#if defined(AEAD_TESTING) || defined(AEAD_ENABLE_TEST_HOOKS)
SP4_MAKE_SHIMS(RISCV64, aead_riscv64_aes_encrypt_block,
               aead_riscv64_aes_decrypt_block, aead_riscv64_aes_ctr,
               aead_riscv64_aes_cbc_encrypt, aead_riscv64_aes_cbc_decrypt,
               aead_riscv64_ghash, aead_riscv64_rvv_chacha20_xor,
               aead_riscv64_poly1305)
#define SP4_RISCV64_SHIMS                                                    \
    sp4_s_RISCV64_0, sp4_s_RISCV64_1, sp4_s_RISCV64_2, sp4_s_RISCV64_3,       \
    sp4_s_RISCV64_4, SP4_SM4_SLOTS, sp4_s_RISCV64_5, sp4_s_RISCV64_6,        \
    sp4_s_RISCV64_7,                                                         \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
#else
#define SP4_RISCV64_SHIMS                                                    \
    aead_riscv64_aes_encrypt_block,                                          \
    aead_riscv64_aes_decrypt_block,                                          \
    aead_riscv64_aes_ctr,                                                    \
    aead_riscv64_aes_cbc_encrypt,                                            \
    aead_riscv64_aes_cbc_decrypt,                                            \
    SP4_SM4_SLOTS,                                                           \
    aead_riscv64_ghash,                                                      \
    aead_riscv64_rvv_chacha20_xor,                                           \
    aead_riscv64_poly1305,                                                   \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
#endif

const aead_backend_ops aead_riscv64_ops = {
    SP4_RISCV64_SHIMS
};

#endif

/* ------------------------------------------------------------------ */
/* PowerPC64LE                                                         */
/* ------------------------------------------------------------------ */

#if defined(__powerpc64__) && defined(__LITTLE_ENDIAN__)

#if defined(AEAD_TESTING) || defined(AEAD_ENABLE_TEST_HOOKS)
SP4_MAKE_SHIMS(PPC64LE, aead_ppc_aes_encrypt_block, aead_ppc_aes_decrypt_block,
               aead_ppc_aes_ctr, aead_ppc_aes_cbc_encrypt,
               aead_ppc_aes_cbc_decrypt, aead_ppc_ghash,
               aead_ppc_chacha20_xor, aead_poly1305_soft)
#define SP4_PPC64LE_SHIMS                                                    \
    sp4_s_PPC64LE_0, sp4_s_PPC64LE_1, sp4_s_PPC64LE_2, sp4_s_PPC64LE_3,       \
    sp4_s_PPC64LE_4, SP4_SM4_SLOTS, sp4_s_PPC64LE_5, sp4_s_PPC64LE_6,        \
    sp4_s_PPC64LE_7,                                                         \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
#else
#define SP4_PPC64LE_SHIMS                                                    \
    aead_ppc_aes_encrypt_block,                                              \
    aead_ppc_aes_decrypt_block,                                              \
    aead_ppc_aes_ctr,                                                        \
    aead_ppc_aes_cbc_encrypt,                                                \
    aead_ppc_aes_cbc_decrypt,                                                \
    SP4_SM4_SLOTS,                                                           \
    aead_ppc_ghash,                                                          \
    aead_ppc_chacha20_xor,                                                   \
    aead_poly1305_soft,                                                      \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
#endif

const aead_backend_ops aead_ppc64le_ops = {
    SP4_PPC64LE_SHIMS
};

#endif

/* ------------------------------------------------------------------ */
/* s390x                                                               */
/* ------------------------------------------------------------------ */

#if defined(__s390x__)

#if defined(AEAD_TESTING) || defined(AEAD_ENABLE_TEST_HOOKS)
SP4_MAKE_SHIMS(S390X, aead_s390x_aes_encrypt_block,
               aead_s390x_aes_decrypt_block, aead_s390x_aes_ctr,
               aead_s390x_aes_cbc_encrypt, aead_s390x_aes_cbc_decrypt,
               aead_s390x_ghash, aead_s390x_chacha20_xor,
               aead_s390x_poly1305)
#define SP4_S390X_SHIMS                                                      \
    sp4_s_S390X_0, sp4_s_S390X_1, sp4_s_S390X_2, sp4_s_S390X_3,               \
    sp4_s_S390X_4, SP4_SM4_SLOTS, sp4_s_S390X_5, sp4_s_S390X_6,              \
    sp4_s_S390X_7,                                                          \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
#else
#define SP4_S390X_SHIMS                                                      \
    aead_s390x_aes_encrypt_block,                                              \
    aead_s390x_aes_decrypt_block,                                              \
    aead_s390x_aes_ctr,                                                        \
    aead_s390x_aes_cbc_encrypt,                                                \
    aead_s390x_aes_cbc_decrypt,                                                \
    SP4_SM4_SLOTS,                                                             \
    aead_s390x_ghash,                                                          \
    aead_s390x_chacha20_xor,                                                   \
    aead_s390x_poly1305,                                                       \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
#endif

const aead_backend_ops aead_s390x_ops = {
    SP4_S390X_SHIMS
};

#endif

/* ------------------------------------------------------------------ */
/* MIPS64                                                              */
/* ------------------------------------------------------------------ */

#if defined(__mips__) && (_MIPS_SIM == _ABI64 || _MIPS_SIM == _ABIN32)

#if defined(AEAD_TESTING) || defined(AEAD_ENABLE_TEST_HOOKS)
SP4_MAKE_SHIMS(MIPS64, aead_mips64_aes_encrypt_block,
               aead_mips64_aes_decrypt_block, aead_mips64_aes_ctr,
               aead_mips64_aes_cbc_encrypt, aead_mips64_aes_cbc_decrypt,
               aead_mips64_ghash, aead_mips64_chacha20_xor,
               aead_mips64_poly1305)
#define SP4_MIPS64_SHIMS                                                     \
    sp4_s_MIPS64_0, sp4_s_MIPS64_1, sp4_s_MIPS64_2, sp4_s_MIPS64_3,           \
    sp4_s_MIPS64_4, SP4_SM4_SLOTS, sp4_s_MIPS64_5, sp4_s_MIPS64_6,           \
    sp4_s_MIPS64_7,                                                          \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
#else
#define SP4_MIPS64_SHIMS                                                     \
    aead_mips64_aes_encrypt_block,                                           \
    aead_mips64_aes_decrypt_block,                                           \
    aead_mips64_aes_ctr,                                                     \
    aead_mips64_aes_cbc_encrypt,                                             \
    aead_mips64_aes_cbc_decrypt,                                             \
    SP4_SM4_SLOTS,                                                           \
    aead_mips64_ghash,                                                       \
    aead_mips64_chacha20_xor,                                                \
    aead_mips64_poly1305,                                                    \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
#endif

const aead_backend_ops aead_mips64_ops = {
    SP4_MIPS64_SHIMS
};

#endif

/* ------------------------------------------------------------------ */
/* LoongArch64                                                         */
/* ------------------------------------------------------------------ */

#if defined(__loongarch__) && (__loongarch_grlen == 64)

#if defined(AEAD_TESTING) || defined(AEAD_ENABLE_TEST_HOOKS)
SP4_MAKE_SHIMS(LOONGARCH, aead_loongarch_aes_encrypt_block,
               aead_loongarch_aes_decrypt_block, aead_loongarch_aes_ctr,
               aead_loongarch_aes_cbc_encrypt, aead_loongarch_aes_cbc_decrypt,
               aead_loongarch_ghash, aead_loongarch_chacha20_xor,
               aead_loongarch_poly1305)
#define SP4_LOONGARCH_SHIMS                                                  \
    sp4_s_LOONGARCH_0, sp4_s_LOONGARCH_1, sp4_s_LOONGARCH_2,                 \
    sp4_s_LOONGARCH_3, sp4_s_LOONGARCH_4, SP4_SM4_SLOTS,                     \
    sp4_s_LOONGARCH_5, sp4_s_LOONGARCH_6, sp4_s_LOONGARCH_7,                 \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
#else
#define SP4_LOONGARCH_SHIMS                                                  \
    aead_loongarch_aes_encrypt_block,                                        \
    aead_loongarch_aes_decrypt_block,                                        \
    aead_loongarch_aes_ctr,                                                  \
    aead_loongarch_aes_cbc_encrypt,                                          \
    aead_loongarch_aes_cbc_decrypt,                                          \
    SP4_SM4_SLOTS,                                                           \
    aead_loongarch_ghash,                                                    \
    aead_loongarch_chacha20_xor,                                             \
    aead_loongarch_poly1305,                                                 \
    NULL, NULL, NULL, NULL, NULL, NULL, NULL
#endif

const aead_backend_ops aead_loongarch_ops = {
    SP4_LOONGARCH_SHIMS
};

#endif
