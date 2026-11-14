/*
 * test_sm4_soft.c -- SM4 (GB/T 32907-2016) known-answer tests.
 *
 * Vectors come from tests/vectors/kat_sm4.h.  The 1,000,000-iteration vector is
 * run in full: it is the only way to catch a key-schedule bug that a single
 * block happens to hide, and 32 rounds x 1e6 blocks is still well under a
 * second in the portable path.
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include "vectors/kat_sm4.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static size_t decode(const char *hex, uint8_t *buf, size_t cap)
{
    size_t n = 0u;

    if (hex == NULL || hex[0] == '\0') {
        return 0u;
    }
    if (aead_hex_decode(hex, buf, cap, &n) != 0) {
        return (size_t)-1;
    }
    return n;
}

AEAD_TEST(sm4_soft_single_block)
{
    const kat_sm4_t *v = &kat_sm4[0];
    uint8_t key[16];
    uint8_t pt[16];
    uint8_t want[16];
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t got[16];
    uint8_t back[16];

    AEAD_CHECK_MSG(decode(v->key, key, sizeof(key)) == 16u, v->id);
    AEAD_CHECK_MSG(decode(v->pt, pt, sizeof(pt)) == 16u, v->id);
    AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == 16u, v->id);

    aead_sm4_expand_key(rk, key);
    aead_sm4_encrypt_block_soft(got, pt, rk);
    AEAD_CHECK_EQ_MEM(got, want, 16u);

    aead_sm4_decrypt_block_soft(back, want, rk);
    AEAD_CHECK_EQ_MEM(back, pt, 16u);
}

AEAD_TEST(sm4_soft_million_iterations)
{
    const kat_sm4_t *v = &kat_sm4[1];
    uint8_t key[16];
    uint8_t want[16];
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t block[16];
    uint8_t back[16];
    unsigned i;

    AEAD_CHECK_MSG(decode(v->key, key, sizeof(key)) == 16u, v->id);
    AEAD_CHECK_MSG(decode(v->pt, block, sizeof(block)) == 16u, v->id);
    AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == 16u, v->id);

    aead_sm4_expand_key(rk, key);
    for (i = 0u; i < 1000000u; i++) {
        aead_sm4_encrypt_block_soft(block, block, rk);
    }
    AEAD_CHECK_EQ_MEM(block, want, 16u);

    /* One decryption must undo one encryption, not a million. */
    aead_sm4_encrypt_block_soft(back, block, rk);
    aead_sm4_decrypt_block_soft(back, back, rk);
    AEAD_CHECK_EQ_MEM(back, block, 16u);
}

AEAD_TEST(sm4_soft_properties)
{
    uint8_t key[16];
    uint8_t rk[AEAD_SM4_RK_BYTES];
    uint8_t pt[16];
    uint8_t out[16];
    uint8_t inplace[16];
    uint8_t ctr[16];
    uint8_t ctr2[16];
    uint8_t ks[64];
    uint8_t zero[64];
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)(0x10u * i + 3u);
        pt[i] = (uint8_t)(0xf0u - i);
    }
    aead_sm4_expand_key(rk, key);

    /* in-place must match out-of-place */
    aead_sm4_encrypt_block_soft(out, pt, rk);
    memcpy(inplace, pt, 16u);
    aead_sm4_encrypt_block_soft(inplace, inplace, rk);
    AEAD_CHECK_EQ_MEM(inplace, out, 16u);

    /* CTR: XOR of the keystream, its own inverse, counter advances */
    memset(ctr, 0, sizeof(ctr));
    memset(ctr2, 0, sizeof(ctr2));
    memset(zero, 0, sizeof(zero));
    aead_sm4_ctr_soft(ks, zero, sizeof(ks), ctr, rk);
    AEAD_CHECK_EQ_U64(aead_load_be32(ctr + 12), 4u);

    /* the keystream must equal four single-block encryptions of the counters */
    for (i = 0u; i < 4u; i++) {
        uint8_t c[16];
        uint8_t block[16];

        memset(c, 0, sizeof(c));
        c[15] = (uint8_t)i;
        aead_sm4_encrypt_block_soft(block, c, rk);
        AEAD_CHECK_EQ_MEM(ks + 16u * i, block, 16u);
    }

    /* applying CTR twice with the same counter restores the input */
    memset(ctr, 0x5a, sizeof(ctr));
    memcpy(ctr2, ctr, sizeof(ctr));
    aead_sm4_ctr_soft(out, pt, 16u, ctr, rk);
    aead_sm4_ctr_soft(out, out, 16u, ctr2, rk);
    AEAD_CHECK_EQ_MEM(out, pt, 16u);
}
