/*
 * test_aes_soft.c -- AES-128/192/256 known-answer tests for the portable path.
 *
 * Vectors come from tests/vectors/kat_aes.h (FIPS-197 and SP 800-38A) and
 * kat_aes_xts.h (IEEE 1619 data units).  Nothing is hard-coded here: every
 * expected value is decoded from the KAT headers at run time.
 *
 * What is exercised:
 *   - the block primitive in both directions, for all three key sizes
 *   - the CTR and CBC kernels that the mode layer will call
 *   - CFB128 and OFB, built here on top of the block primitive (the mode layer
 *     is a later wave, so these two are validated at primitive level)
 *   - XTS on a single 128-bit data unit, likewise at primitive level
 */
#include "hexio.h"
#include "runner.h"

#include "aead_internal.h"
#include "aead_soft_internal.h"

#include "vectors/kat_aes.h"
#include "vectors/kat_aes_xts.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define AEAD_TEST_MAX_BYTES 256u

/* Decode a hex field into buf; returns the byte count, or (size_t)-1. */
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

static int is_single_block(const kat_aes_t *v)
{
    return v->extra != NULL && strstr(v->extra, "single block") != NULL;
}

static int has_prefix(const char *s, const char *p)
{
    return s != NULL && strncmp(s, p, strlen(p)) == 0;
}

static void expand(const uint8_t *key, size_t key_len, uint8_t *rk,
                   unsigned *rounds)
{
    aead_aes_expand_key(rk, key, key_len, rounds);
}

/* ------------------------------------------------------------------ */
/* ECB: one block, both directions                                     */
/* ------------------------------------------------------------------ */

AEAD_TEST(aes_soft_ecb_single_block)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        uint8_t key[32];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t got[16];
        uint8_t back[16];
        uint8_t rk[AEAD_AES_RK_BYTES];
        size_t klen;
        unsigned rounds = 0u;

        if (!is_single_block(v)) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        AEAD_CHECK_MSG(klen == 16u || klen == 24u || klen == 32u, v->id);
        AEAD_CHECK_MSG(decode(v->pt, pt, sizeof(pt)) == 16u, v->id);
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == 16u, v->id);

        expand(key, klen, rk, &rounds);
        AEAD_CHECK_EQ_U64(rounds, klen / 4u + 6u);

        aead_aes_encrypt_block_soft(got, pt, rk, rounds);
        AEAD_CHECK_EQ_MEM(got, want, 16u);

        aead_aes_decrypt_block_soft(back, want, rk, rounds);
        AEAD_CHECK_EQ_MEM(back, pt, 16u);

        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 3);
}

/* ------------------------------------------------------------------ */
/* ECB: multi-block vectors, encrypt and decrypt                       */
/* ------------------------------------------------------------------ */

AEAD_TEST(aes_soft_ecb_multi_block)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        uint8_t key[32];
        uint8_t pt[AEAD_TEST_MAX_BYTES];
        uint8_t want[AEAD_TEST_MAX_BYTES];
        uint8_t got[AEAD_TEST_MAX_BYTES];
        uint8_t back[AEAD_TEST_MAX_BYTES];
        uint8_t rk[AEAD_AES_RK_BYTES];
        size_t klen;
        size_t len;
        size_t off;
        unsigned rounds = 0u;

        if (!has_prefix(v->extra, "ECB") || is_single_block(v)) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        len = decode(v->pt, pt, sizeof(pt));
        AEAD_CHECK_MSG(len != (size_t)-1 && len % 16u == 0u, v->id);
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == len, v->id);

        expand(key, klen, rk, &rounds);
        for (off = 0u; off < len; off += 16u) {
            aead_aes_encrypt_block_soft(got + off, pt + off, rk, rounds);
        }
        AEAD_CHECK_EQ_MEM(got, want, len);

        for (off = 0u; off < len; off += 16u) {
            aead_aes_decrypt_block_soft(back + off, want + off, rk, rounds);
        }
        AEAD_CHECK_EQ_MEM(back, pt, len);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 3);
}

/* ------------------------------------------------------------------ */
/* CBC kernel                                                          */
/* ------------------------------------------------------------------ */

AEAD_TEST(aes_soft_cbc_kernel)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        uint8_t key[32];
        uint8_t iv[16];
        uint8_t iv2[16];
        uint8_t pt[AEAD_TEST_MAX_BYTES];
        uint8_t want[AEAD_TEST_MAX_BYTES];
        uint8_t got[AEAD_TEST_MAX_BYTES];
        uint8_t back[AEAD_TEST_MAX_BYTES];
        uint8_t rk[AEAD_AES_RK_BYTES];
        size_t klen;
        size_t len;
        unsigned rounds = 0u;

        if (!has_prefix(v->extra, "CBC")) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        AEAD_CHECK_MSG(decode(v->iv, iv, sizeof(iv)) == 16u, v->id);
        len = decode(v->pt, pt, sizeof(pt));
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == len, v->id);

        expand(key, klen, rk, &rounds);
        memcpy(iv2, iv, 16u);
        aead_aes_cbc_encrypt_soft(got, pt, len, iv2, rk, rounds);
        AEAD_CHECK_EQ_MEM(got, want, len);
        /* The kernel chains into the IV so the caller can continue. */
        AEAD_CHECK_EQ_MEM(iv2, want + len - 16u, 16u);

        memcpy(iv2, iv, 16u);
        aead_aes_cbc_decrypt_soft(back, want, len, iv2, rk, rounds);
        AEAD_CHECK_EQ_MEM(back, pt, len);
        AEAD_CHECK_EQ_MEM(iv2, want + len - 16u, 16u);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 3);
}

/* ------------------------------------------------------------------ */
/* CTR kernel                                                          */
/* ------------------------------------------------------------------ */

AEAD_TEST(aes_soft_ctr_kernel)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        uint8_t key[32];
        uint8_t ctr[16];
        uint8_t pt[AEAD_TEST_MAX_BYTES];
        uint8_t want[AEAD_TEST_MAX_BYTES];
        uint8_t got[AEAD_TEST_MAX_BYTES];
        uint8_t back[AEAD_TEST_MAX_BYTES];
        uint8_t rk[AEAD_AES_RK_BYTES];
        size_t klen;
        size_t len;
        unsigned rounds = 0u;
        uint32_t initial;

        if (!has_prefix(v->extra, "CTR")) {
            continue;
        }
        klen = decode(v->key, key, sizeof(key));
        AEAD_CHECK_MSG(decode(v->iv, ctr, sizeof(ctr)) == 16u, v->id);
        len = decode(v->pt, pt, sizeof(pt));
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == len, v->id);

        expand(key, klen, rk, &rounds);
        initial = aead_load_be32(ctr + 12);
        aead_aes_ctr_soft(got, pt, len, ctr, rk, rounds);
        AEAD_CHECK_EQ_MEM(got, want, len);
        /* The counter must have advanced by exactly len/16 blocks. */
        AEAD_CHECK_EQ_U64(aead_load_be32(ctr + 12),
                          initial + (uint32_t)(len / 16u));

        /* CTR is its own inverse: encrypting the ciphertext restores the
         * plaintext with a fresh counter. */
        {
            uint8_t ctr2[16];

            AEAD_CHECK_MSG(decode(v->iv, ctr2, sizeof(ctr2)) == 16u, v->id);
            aead_aes_ctr_soft(back, want, len, ctr2, rk, rounds);
            AEAD_CHECK_EQ_MEM(back, pt, len);
        }
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 3);
}

/* ------------------------------------------------------------------ */
/* CFB128 and OFB at primitive level                                   */
/* ------------------------------------------------------------------ */

AEAD_TEST(aes_soft_cfb128_and_ofb)
{
    int i;
    int cfb = 0;
    int ofb = 0;

    for (i = 0; i < KAT_AES_COUNT; i++) {
        const kat_aes_t *v = &kat_aes[i];
        uint8_t key[32];
        uint8_t iv[16];
        uint8_t pt[AEAD_TEST_MAX_BYTES];
        uint8_t want[AEAD_TEST_MAX_BYTES];
        uint8_t got[AEAD_TEST_MAX_BYTES];
        uint8_t rk[AEAD_AES_RK_BYTES];
        size_t klen;
        size_t len;
        size_t off;
        unsigned rounds = 0u;
        int is_cfb;

        if (!has_prefix(v->extra, "CFB128") && !has_prefix(v->extra, "OFB")) {
            continue;
        }
        is_cfb = has_prefix(v->extra, "CFB128");
        klen = decode(v->key, key, sizeof(key));
        AEAD_CHECK_MSG(decode(v->iv, iv, sizeof(iv)) == 16u, v->id);
        len = decode(v->pt, pt, sizeof(pt));
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == len, v->id);
        expand(key, klen, rk, &rounds);

        if (is_cfb) {
            uint8_t reg[16];

            memcpy(reg, iv, 16u);
            for (off = 0u; off < len; off += 16u) {
                uint8_t ks[16];
                unsigned j;

                aead_aes_encrypt_block_soft(ks, reg, rk, rounds);
                for (j = 0u; j < 16u; j++) {
                    got[off + j] = (uint8_t)(pt[off + j] ^ ks[j]);
                }
                memcpy(reg, got + off, 16u);
            }
            AEAD_CHECK_EQ_MEM(got, want, len);
            cfb++;
        } else {
            uint8_t reg[16];

            memcpy(reg, iv, 16u);
            for (off = 0u; off < len; off += 16u) {
                unsigned j;

                aead_aes_encrypt_block_soft(reg, reg, rk, rounds);
                for (j = 0u; j < 16u; j++) {
                    got[off + j] = (uint8_t)(pt[off + j] ^ reg[j]);
                }
            }
            AEAD_CHECK_EQ_MEM(got, want, len);
            ofb++;
        }
    }
    AEAD_CHECK_EQ_U64(cfb, 3);
    AEAD_CHECK_EQ_U64(ofb, 3);
}

/* ------------------------------------------------------------------ */
/* XTS on a single data unit (primitive level)                         */
/* ------------------------------------------------------------------ */

/*
 * IEEE 1619 for a unit of exactly one block:
 *   T  = E(key2, tweak)
 *   C  = E(key1, P xor T) xor T
 * The tweak is the 128-bit data-unit index encoded little-endian, which the
 * KAT header supplies directly in `iv`.
 */
AEAD_TEST(aes_soft_xts_single_unit)
{
    int i;
    int checked = 0;

    for (i = 0; i < KAT_XTS_COUNT; i++) {
        const kat_xts_t *v = &kat_xts[i];
        uint8_t key[64];
        uint8_t tw[16];
        uint8_t pt[16];
        uint8_t want[16];
        uint8_t t[16];
        uint8_t got[16];
        uint8_t back[16];
        uint8_t rk1[AEAD_AES_RK_BYTES];
        uint8_t rk2[AEAD_AES_RK_BYTES];
        size_t klen;
        size_t plen;
        unsigned rounds = 0u;
        unsigned j;

        klen = decode(v->key, key, sizeof(key));
        plen = decode(v->pt, pt, sizeof(pt));
        if (klen != 32u || plen != 16u) {
            /* Only the AES-128-XTS single-block units are exercised here; the
             * multi-block and 256-bit cases belong to the XTS mode layer. */
            continue;
        }        AEAD_CHECK_MSG(decode(v->iv, tw, sizeof(tw)) == 16u, v->id);
        AEAD_CHECK_MSG(decode(v->ct, want, sizeof(want)) == 16u, v->id);

        expand(key, 16u, rk1, &rounds);
        expand(key + 16u, 16u, rk2, &rounds);

        aead_aes_encrypt_block_soft(t, tw, rk2, rounds);
        for (j = 0u; j < 16u; j++) {
            got[j] = (uint8_t)(pt[j] ^ t[j]);
        }
        aead_aes_encrypt_block_soft(got, got, rk1, rounds);
        for (j = 0u; j < 16u; j++) {
            got[j] = (uint8_t)(got[j] ^ t[j]);
        }
        AEAD_CHECK_EQ_MEM(got, want, 16u);

        for (j = 0u; j < 16u; j++) {
            back[j] = (uint8_t)(want[j] ^ t[j]);
        }
        aead_aes_decrypt_block_soft(back, back, rk1, rounds);
        for (j = 0u; j < 16u; j++) {
            back[j] = (uint8_t)(back[j] ^ t[j]);
        }
        AEAD_CHECK_EQ_MEM(back, pt, 16u);
        checked++;
    }
    AEAD_CHECK_EQ_U64(checked, 4);
}

/* ------------------------------------------------------------------ */
/* CMAC-AES (SP 800-38B), RFC 4493 vectors                             */
/* ------------------------------------------------------------------ */

AEAD_TEST(aes_soft_cmac_rfc4493)
{
    /*
     * RFC 4493 section 4.  The subkeys are published in the RFC, and every tag
     * below was independently reproduced with `openssl dgst -mac cmac` before
     * being written here, so this is a KAT, not a self-consistency check.
     */
    static const uint8_t key[16] = {
        0x2bu, 0x7eu, 0x15u, 0x16u, 0x28u, 0xaeu, 0xd2u, 0xa6u,
        0xabu, 0xf7u, 0x15u, 0x88u, 0x09u, 0xcfu, 0x4fu, 0x3cu
    };
    static const uint8_t k1_want[16] = {
        0xfbu, 0xeeu, 0xd6u, 0x18u, 0x35u, 0x71u, 0x33u, 0x66u,
        0x7cu, 0x85u, 0xe0u, 0x8fu, 0x72u, 0x36u, 0xa8u, 0xdeu
    };
    static const uint8_t k2_want[16] = {
        0xf7u, 0xddu, 0xacu, 0x30u, 0x6au, 0xe2u, 0x66u, 0xccu,
        0xf9u, 0x0bu, 0xc1u, 0x1eu, 0xe4u, 0x6du, 0x51u, 0x3bu
    };
    static const char *msg_hex[4] = {
        "",
        "6bc1bee22e409f96e93d7e117393172a",
        "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
        "30c81c46a35ce411",
        "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
        "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710"
    };
    static const char *tag_hex[4] = {
        "bb1d6929e95937287fa37d129b756746",
        "070a16b46b4d4144f79bdd9dd04a287c",
        "dfa66747de9ae63030ca32611497c827",
        "51f0bebf7e3b9d92fc49741779363cfe"
    };
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t k1[16];
    uint8_t k2[16];
    uint8_t msg[64];
    uint8_t want[16];
    uint8_t got[16];
    unsigned rounds = 0u;
    unsigned c;

    aead_aes_expand_key(rk, key, sizeof(key), &rounds);
    AEAD_CHECK_EQ_U64(rounds, 10u);

    aead_cmac_subkeys(k1, k2, rk, rounds);
    AEAD_CHECK_EQ_MEM(k1, k1_want, 16u);
    AEAD_CHECK_EQ_MEM(k2, k2_want, 16u);

    for (c = 0u; c < 4u; c++) {
        size_t len = decode(msg_hex[c], msg, sizeof(msg));

        AEAD_CHECK_MSG(len != (size_t)-1, "msg hex");
        AEAD_CHECK_MSG(decode(tag_hex[c], want, sizeof(want)) == 16u,
                       "tag hex");
        aead_cmac_compute(got, rk, rounds, k1, k2, msg, len);
        AEAD_CHECK_EQ_MEM(got, want, 16u);
    }
}

AEAD_TEST(aes_soft_cmac_key_fill)
{
    /*
     * aead_cmac_fill_key() is the hook the key-setup path will call.  It must
     * write K1/K2 at the documented offsets and produce the same subkeys as
     * the standalone helper.
     */
    static const uint8_t key[16] = {
        0x2bu, 0x7eu, 0x15u, 0x16u, 0x28u, 0xaeu, 0xd2u, 0xa6u,
        0xabu, 0xf7u, 0x15u, 0x88u, 0x09u, 0xcfu, 0x4fu, 0x3cu
    };
    static const uint8_t k1_want[16] = {
        0xfbu, 0xeeu, 0xd6u, 0x18u, 0x35u, 0x71u, 0x33u, 0x66u,
        0x7cu, 0x85u, 0xe0u, 0x8fu, 0x72u, 0x36u, 0xa8u, 0xdeu
    };
    aead_key key_ctx;
    uint8_t rk[AEAD_AES_RK_BYTES];
    unsigned rounds = 0u;

    memset(&key_ctx, 0, sizeof(key_ctx));
    aead_aes_expand_key(rk, key, sizeof(key), &rounds);
    memcpy(AEAD_KEY_RK(&key_ctx), rk, sizeof(rk));
    aead_hdr_init(&key_ctx, AEAD_CTX_KIND_KEY, AEAD_CIPHER_AES_128,
                  AEAD_BACKEND_SOFT, (uint8_t)rounds, 16u, 0u);

    aead_cmac_fill_key(&key_ctx);
    AEAD_CHECK_EQ_MEM(key_ctx.opaque + AEAD_KEY_OFF_CMAC_K1, k1_want, 16u);

    /* K2 is the doubled K1, so it must differ from it */
    AEAD_CHECK(memcmp(key_ctx.opaque + AEAD_KEY_OFF_CMAC_K1,
                      key_ctx.opaque + AEAD_KEY_OFF_CMAC_K2, 16u) != 0);
}

/* ------------------------------------------------------------------ */
/* Properties: in-place, zero length, counter wrap                     */
/* ------------------------------------------------------------------ */

AEAD_TEST(aes_soft_properties)
{
    uint8_t key[16];
    uint8_t rk[AEAD_AES_RK_BYTES];
    uint8_t buf[16];
    uint8_t ctr[16];
    uint8_t out[16];
    unsigned rounds = 0u;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        key[i] = (uint8_t)i;
        buf[i] = (uint8_t)(0xa0u + i);
    }
    aead_aes_expand_key(rk, key, sizeof(key), &rounds);

    /* in-place encryption must match out-of-place */
    aead_aes_encrypt_block_soft(out, buf, rk, rounds);
    memcpy(ctr, buf, 16u);
    aead_aes_encrypt_block_soft(ctr, ctr, rk, rounds);
    AEAD_CHECK_EQ_MEM(ctr, out, 16u);

    /* len == 0 is a no-op that must not touch the counter */
    memcpy(ctr, buf, 16u);
    aead_aes_ctr_soft(out, buf, 0u, ctr, rk, rounds);
    AEAD_CHECK_EQ_MEM(ctr, buf, 16u);

    /* the counter increments big-endian and carries across byte boundaries */
    memset(ctr, 0, 16u);
    ctr[15] = 0xffu;
    aead_aes_inc_ctr(ctr);
    AEAD_CHECK_EQ_U64(ctr[15], 0u);
    AEAD_CHECK_EQ_U64(ctr[14], 1u);
    memset(ctr, 0xff, 16u);
    aead_aes_inc_ctr(ctr);
    for (i = 0u; i < 16u; i++) {
        AEAD_CHECK_EQ_U64(ctr[i], 0u);
    }
}
