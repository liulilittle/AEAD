/*
 * aead_key.c -- key expansion and the eager per-key mode constants.
 *
 * One aead_key context serves every block mode and every AEAD construction for
 * one cipher (aead_common.h).  Everything the mode layer will ever need is
 * computed HERE, at init, never lazily: that is what makes a
 * `const aead_key *` genuinely immutable and therefore shareable between
 * threads (invariant I8, audit finding C43).
 *
 * Constants and their definitions:
 *
 *   H     = E(K, 0^128)          GCM / SM4-GCM hash subkey
 *   L_*   = dbl(H)               OCB  (RFC 7253 section 4.1)
 *   L_$   = dbl(L_*)             OCB
 *   K1    = dbl(H)               CMAC (SP 800-38B section 6.1)
 *   K2    = dbl(K1)              CMAC
 *
 * dbl() is the SP 800-38B "multiply by x" in GF(2^128): a one-bit left shift
 * with 0x87 folded into the last byte when the shifted-out bit was one.  CMAC
 * and OCB use the same doubling, so K1 == L_* and K2 == L_$ by construction.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_internal.h"
#include "aead_soft_internal.h"
#include "aead_api_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Encrypt one block through the backend the key latched.  Only the encrypt
 * direction is needed here (every eager constant starts from E(K, 0^128)).
 *
/* dbl(): multiply a 128-bit block by x in GF(2^128), SP 800-38B convention. */
static void aead_key_dbl(uint8_t out[16], const uint8_t in[16])
{
    uint32_t msb = (uint32_t)(in[0] >> 7);
    uint32_t mask = 0u - msb;
    unsigned i;

    for (i = 0u; i + 1u < 16u; i++) {
        out[i] = (uint8_t)((uint32_t)((uint32_t)in[i] << 1) |
                           (uint32_t)(in[i + 1u] >> 7));
    }
    out[15] = (uint8_t)((uint32_t)in[15] << 1);
    out[15] = (uint8_t)(out[15] ^ (uint8_t)(0x87u & mask));
}

/*
 * Encrypt one block through the backend the key latched.  Only the encrypt
 * direction is needed here (every eager constant starts from E(K, 0^128)).
 *
 * A NULL slot is NOT an error.  The ops contract (see aead_backend_ops in
 * aead_internal.h) is "NULL = fall back to the portable kernel", and backends
 * use NULL to say honestly "I have no kernel for this cipher".  This function
 * used to return AEAD_ERR_BACKEND_UNAVAILABLE in that case, which made
 * aead_key_init(AEAD_CIPHER_SM4) fail outright on such a backend even though
 * SM4 is a supported cipher everywhere; the only reason it did not show up
 * before is that the table published a portable function in the accelerated
 * slot, hiding the missing kernel.  Fall back and credit SOFT, so the use
 * counter still reports which kernel actually ran.
 *
 * (s390x, MIPS64 and LoongArch all publish real SM4 kernels now -- VX, MSA and
 * LSX respectively.  This comment used to name them as having none.)
 */
static aead_status aead_key_encrypt_block(const aead_key *key_ctx,
                                          uint8_t out[16],
                                          const uint8_t in[16])
{
    const aead_hdr *h = (const aead_hdr *)(const void *)key_ctx->opaque;
    const aead_backend_ops *ops =
        aead_ops_for((aead_backend)h->backend);
    const uint8_t *rk = (const uint8_t *)key_ctx->opaque + AEAD_KEY_OFF_RK;

    if (h->cipher == (uint8_t)AEAD_CIPHER_SM4) {
        if (ops->sm4_encrypt_block != NULL) {
            ops->sm4_encrypt_block(out, in, rk);
        } else {
            aead_sm4_encrypt_block_soft(out, in, rk);
            aead_backend_note_use(AEAD_BACKEND_SOFT);
        }
        return AEAD_OK;
    }
    if (ops->aes_encrypt_block != NULL) {
        ops->aes_encrypt_block(out, in, rk, (unsigned)h->rounds);
    } else {
        aead_aes_encrypt_block_soft(out, in, rk, (unsigned)h->rounds);
        aead_backend_note_use(AEAD_BACKEND_SOFT);
    }
    return AEAD_OK;
}

/* Zeroise the whole context and hand back the failure code. */
static aead_status aead_key_fail(aead_key *key_ctx, aead_status st)
{
    aead_secure_zero(key_ctx, sizeof(*key_ctx));
    return st;
}

/* ------------------------------------------------------------------ */
/* Initialisation                                                      */
/* ------------------------------------------------------------------ */

aead_status aead_key_init_ex(aead_key *key_ctx, aead_cipher cipher,
                             const uint8_t *key, size_t key_len,
                             aead_backend backend)
{
    aead_backend chosen = AEAD_BACKEND_AUTO;
    aead_status st;
    unsigned rounds = 0u;
    uint8_t zero[16];
    uint8_t h[16];
    uint8_t lstar[16];
    uint8_t ldol[16];
    unsigned i;

    if (key_ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    /*
     * From here on every failure path leaves a fully zeroised context, as the
     * header promises; zeroing first is the cheapest way to guarantee it.
     */
    aead_secure_zero(key_ctx, sizeof(*key_ctx));

    if (key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if ((unsigned)cipher >= (unsigned)AEAD_CIPHER_COUNT ||
        cipher == AEAD_CIPHER_NONE ||
        cipher == AEAD_CIPHER_CHACHA20) {
        /* ChaCha20 has no schedule; the header calls this out explicitly. */
        return AEAD_ERR_INVALID_ARG;
    }
    if (!aead_cipher_key_len_ok(cipher, key_len)) {
        return AEAD_ERR_KEY_LEN;
    }

    st = aead_backend_resolve(backend, &chosen);
    if (st != AEAD_OK) {
        return st; /* context is already zero */
    }

    if (cipher == AEAD_CIPHER_SM4) {
        aead_sm4_expand_key_auto(AEAD_KEY_RK(key_ctx), key, chosen);
        rounds = (unsigned)AEAD_SM4_ROUNDS;
    } else {
        /* Accelerated schedule when the latched backend provides one. */
        aead_aes_expand_key_auto(AEAD_KEY_RK(key_ctx), key, key_len, &rounds,
                                 chosen);
    }

    /* The header has to exist before any helper reads rounds/cipher. */
    aead_hdr_init(key_ctx, AEAD_CTX_KIND_KEY, cipher, chosen,
                  (uint8_t)rounds, (uint8_t)key_len, 0u);

    for (i = 0u; i < 16u; i++) {
        zero[i] = 0u;
    }

    /* H = E(K, 0^128) through the latched backend. */
    st = aead_key_encrypt_block(key_ctx, h, zero);
    if (st != AEAD_OK) {
        return aead_key_fail(key_ctx, st);
    }

    /* L_* = dbl(H), L_$ = dbl(L_*).  K1/K2 are the same two doublings. */
    aead_key_dbl(lstar, h);
    aead_key_dbl(ldol, lstar);

    memcpy((uint8_t *)key_ctx->opaque + AEAD_KEY_OFF_H, h, 16u);
    memcpy((uint8_t *)key_ctx->opaque + AEAD_KEY_OFF_LSTAR, lstar, 16u);
    memcpy((uint8_t *)key_ctx->opaque + AEAD_KEY_OFF_LDOL, ldol, 16u);

    /*
     * K1/K2 are the same two doublings as L-star and L-dollar: CMAC's L is
     * E(K, 0^128), which is the H computed above through the latched backend,
     * so K1 = dbl(L) and K2 = dbl(K1).  Deriving them here rather than calling
     * aead_cmac_fill_key() removes a redundant E(K, 0^128) block operation
     * from every key setup (the reason a GCM-only context used to pay for a
     * CMAC subkey derivation it never reads) while leaving the eager, immutable
     * layout that invariant I8 requires.  aead_cmac_fill_key() stays for
     * callers that build a context by hand.
     */
    memcpy((uint8_t *)key_ctx->opaque + AEAD_KEY_OFF_CMAC_K1, lstar, 16u);
    memcpy((uint8_t *)key_ctx->opaque + AEAD_KEY_OFF_CMAC_K2, ldol, 16u);

    aead_secure_zero(zero, sizeof(zero));
    aead_secure_zero(h, sizeof(h));
    aead_secure_zero(lstar, sizeof(lstar));
    aead_secure_zero(ldol, sizeof(ldol));
    return AEAD_OK;
}

aead_status aead_key_init(aead_key *key_ctx, aead_cipher cipher,
                          const uint8_t *key, size_t key_len)
{
    return aead_key_init_ex(key_ctx, cipher, key, key_len, AEAD_BACKEND_AUTO);
}
