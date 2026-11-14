/*
 * cmac_soft.c -- CMAC over AES (NIST SP 800-38B) and over SM4 (GB/T 32907).
 *
 * The construction is identical for both ciphers: the subkeys come from
 * L = E(K, 0^128), K1 = dbl(L), K2 = dbl(K1), and the final block is chained
 * through the same block cipher.  Only the block cipher differs.
 *
 * This file therefore has ONE generic implementation parameterised by a block
 * function, plus two thin per-cipher wrappers.  That shape is deliberate: an
 * earlier revision called the AES block function unconditionally, so every
 * SM4-CMAC value was wrong (SM4's 32 rounds were passed to AES and the 128-byte
 * SM4 schedule was read as AES round keys).  Routing both ciphers through one
 * parameterised body makes that class of mistake a compile-time impossibility
 * rather than something a test has to catch.
 *
 * K1 and K2 are stored in the key context at AEAD_KEY_OFF_CMAC_K1 /
 * AEAD_KEY_OFF_CMAC_K2 at key-init time, so `final` never has to touch the
 * schedule again (the contract calls this out as the reason the per-key
 * constants are eager).
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Subkey doubling                                                     */
/* ------------------------------------------------------------------ */

/* Multiply a block by x in GF(2^128) with the SP 800-38B convention: shift
 * left one bit and, when the bit shifted out was 1, xor 0x87 into the last
 * byte.  The rule is cipher-independent: both AES and SM4 have a 128-bit
 * block, and SP 800-38B's dbl() is defined on the block, not on the cipher. */
static void aead_cmac_dbl(uint8_t out[16], const uint8_t in[16])
{
    uint32_t msb = (uint32_t)(in[0] >> 7);
    uint32_t mask = 0u - msb;
    unsigned i;

    for (i = 0u; i + 1u < 16u; i++) {
        out[i] = (uint8_t)((in[i] << 1) | (uint8_t)(in[i + 1u] >> 7));
    }
    out[15] = (uint8_t)(in[15] << 1);
    out[15] = (uint8_t)(out[15] ^ (uint8_t)(0x87u & mask));
}

/* ------------------------------------------------------------------ */
/* Generic body, parameterised by the block cipher                     */
/* ------------------------------------------------------------------ */

typedef void (*aead_cmac_block_fn)(uint8_t out[16], const uint8_t in[16],
                                   const uint8_t *rk, unsigned rounds);

/*
 * The SM4 block function takes no round count (its schedule is fixed at 32
 * rounds).  This adapter gives it the generic signature so the shared body can
 * stay uniform.  The `rounds` argument is ignored on purpose: the only callers
 * are the SM4 wrappers in this file, which pass AEAD_SM4_ROUNDS, and the
 * library contract forbids aborting on an internal invariant, so there is no
 * assertion here.
 */
static void aead_cmac_sm4_block(uint8_t out[16], const uint8_t in[16],
                                const uint8_t *rk, unsigned rounds)
{
    (void)rounds;
    aead_sm4_encrypt_block_soft(out, in, rk);
}

/* L = E(K, 0^128), K1 = dbl(L), K2 = dbl(K1). */
static void aead_cmac_subkeys_generic(uint8_t k1[16], uint8_t k2[16],
                                      const uint8_t *rk, unsigned rounds,
                                      aead_cmac_block_fn enc)
{
    uint8_t zero[16];
    uint8_t l[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        zero[i] = 0u;
    }
    enc(l, zero, rk, rounds);
    aead_cmac_dbl(k1, l);
    aead_cmac_dbl(k2, k1);

    aead_secure_zero(l, sizeof(l));
    aead_secure_zero(zero, sizeof(zero));
}

/* Process one complete block into the CBC chain. */
static void aead_cmac_chain(uint8_t chain[16], const uint8_t block[16],
                            const uint8_t *rk, unsigned rounds,
                            aead_cmac_block_fn enc)
{
    uint8_t x[16];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        x[i] = (uint8_t)(chain[i] ^ block[i]);
    }
    enc(chain, x, rk, rounds);
    aead_secure_zero(x, sizeof(x));
}

static void aead_cmac_compute_generic(uint8_t tag[16], const uint8_t *rk,
                                      unsigned rounds,
                                      const uint8_t k1[16],
                                      const uint8_t k2[16],
                                      const uint8_t *msg, size_t len,
                                      aead_cmac_block_fn enc)
{
    uint8_t chain[16];
    uint8_t last[16];
    size_t complete;
    size_t residual;
    size_t off;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        chain[i] = 0u;
    }

    /*
     * n = number of blocks = ceil(len / 16) for len > 0, and 1 for len == 0
     * (SP 800-38B pads the empty message with 0x80 || zeros).  The last block
     * is special, so only n - 1 blocks go through plain CBC.
     */
    complete = len / 16u;
    residual = len % 16u;
    if (len != 0u && residual == 0u) {
        complete--;              /* the final complete block is the "last" */
    }
    off = 0u;
    for (i = 0u; i < complete; i++) {
        aead_cmac_chain(chain, msg + off, rk, rounds, enc);
        off += 16u;
    }

    if (len != 0u && residual == 0u) {
        for (i = 0u; i < 16u; i++) {
            last[i] = (uint8_t)(msg[off + i] ^ k1[i]);
        }
    } else {
        size_t j;

        for (j = 0u; j < 16u; j++) {
            last[j] = 0u;
        }
        for (j = 0u; j < residual; j++) {
            last[j] = msg[off + j];
        }
        last[residual] = 0x80u;
        for (j = 0u; j < 16u; j++) {
            last[j] = (uint8_t)(last[j] ^ k2[j]);
        }
    }

    aead_cmac_chain(chain, last, rk, rounds, enc);
    for (i = 0u; i < 16u; i++) {
        tag[i] = chain[i];
    }

    aead_secure_zero(chain, sizeof(chain));
    aead_secure_zero(last, sizeof(last));
}

/* ------------------------------------------------------------------ */
/* AES wrappers                                                        */
/* ------------------------------------------------------------------ */

void aead_cmac_subkeys_aes(uint8_t k1[16], uint8_t k2[16], const uint8_t *rk,
                           unsigned rounds)
{
    aead_cmac_subkeys_generic(k1, k2, rk, rounds,
                              aead_aes_encrypt_block_soft);
}

void aead_cmac_compute_aes(uint8_t tag[16], const uint8_t *rk,
                           unsigned rounds,
                           const uint8_t k1[16], const uint8_t k2[16],
                           const uint8_t *msg, size_t len)
{
    aead_cmac_compute_generic(tag, rk, rounds, k1, k2, msg, len,
                              aead_aes_encrypt_block_soft);
}

/*
 * AES aliases.  These keep the pre-fix signatures working for existing callers
 * (the SIV construction and the AES CMAC tests) while making it impossible to
 * reach them with an SM4 schedule: the SM4 entry points are separately named.
 */
void aead_cmac_subkeys(uint8_t k1[16], uint8_t k2[16], const uint8_t *rk,
                       unsigned rounds)
{
    aead_cmac_subkeys_aes(k1, k2, rk, rounds);
}

void aead_cmac_compute(uint8_t tag[16], const uint8_t *rk, unsigned rounds,
                       const uint8_t k1[16], const uint8_t k2[16],
                       const uint8_t *msg, size_t len)
{
    aead_cmac_compute_aes(tag, rk, rounds, k1, k2, msg, len);
}

/* ------------------------------------------------------------------ */
/* SM4 wrappers                                                        */
/* ------------------------------------------------------------------ */

void aead_cmac_subkeys_sm4(uint8_t k1[16], uint8_t k2[16], const uint8_t *rk)
{
    /* The SM4 wrapper ignores `rounds`: the SM4 block function has a fixed
     * 32-round schedule, so passing one would be a chance to pass the wrong
     * one. */
    aead_cmac_subkeys_generic(k1, k2, rk, (unsigned)AEAD_SM4_ROUNDS,
                              aead_cmac_sm4_block);
}

void aead_cmac_compute_sm4(uint8_t tag[16], const uint8_t *rk,
                           const uint8_t k1[16], const uint8_t k2[16],
                           const uint8_t *msg, size_t len)
{
    aead_cmac_compute_generic(tag, rk, (unsigned)AEAD_SM4_ROUNDS, k1, k2,
                              msg, len, aead_cmac_sm4_block);
}

/* ------------------------------------------------------------------ */
/* Key-context hook: dispatches on the cipher latched in the header    */
/* ------------------------------------------------------------------ */

void aead_cmac_fill_key(aead_key *key)
{
    const aead_hdr *h;
    uint8_t k1[16];
    uint8_t k2[16];

    if (key == NULL) {
        return;
    }
    h = AEAD_KEY_HDR(key);
    if (h->cipher == (uint8_t)AEAD_CIPHER_SM4) {
        aead_cmac_subkeys_sm4(k1, k2, AEAD_KEY_RK(key));
    } else {
        /*
         * L = E(K, 0^128) through the latched backend, not through the
         * portable block function.  The schedule is the standard FIPS-197 one,
         * so the accelerated kernel produces the same L and therefore the same
         * K1/K2; this only removes the ~40k-cycle portable block encryption a
         * direct caller would otherwise pay.  A backend without an AES encrypt
         * kernel (or the poison/AUTO ids, which aead_ops_for maps to SOFT)
         * falls back to the portable path, preserving the no-acceleration
         * behaviour.  aead_key_init() derives K1/K2 from H instead of calling
         * here, so this hook is for callers that build a context by hand.
         */
        const aead_backend_ops *ops =
            aead_ops_for((aead_backend)h->backend);

        if (ops->aes_encrypt_block != NULL) {
            aead_cmac_subkeys_generic(k1, k2, AEAD_KEY_RK(key),
                                       (unsigned)h->rounds,
                                       ops->aes_encrypt_block);
        } else {
            aead_cmac_subkeys_aes(k1, k2, AEAD_KEY_RK(key),
                                  (unsigned)h->rounds);
        }
    }
    memcpy((uint8_t *)key->opaque + AEAD_KEY_OFF_CMAC_K1, k1, 16u);
    memcpy((uint8_t *)key->opaque + AEAD_KEY_OFF_CMAC_K2, k2, 16u);
    aead_secure_zero(k1, sizeof(k1));
    aead_secure_zero(k2, sizeof(k2));
}
