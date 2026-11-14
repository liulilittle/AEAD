/*
 * aead_gcm_siv.c -- AES-GCM-SIV (RFC 8452).
 *
 * Key derivation (section 4).  The key-generating key is 16 or 32 bytes:
 *   for i = 0 .. 2*kgk_len/16 - 1:
 *       block_i = little_endian_uint32(i) || nonce
 *       material ||= AES(kgk, block_i)[0..7]
 *   message_authentication_key = material[0..15]
 *   message_encryption_key     = material[16..]
 * Discarding the second half of every block is why four blocks (AES-128) or
 * six (AES-256) suffice for 32 or 48 bytes of material.
 *
 * Authentication (section 4):
 *   S_s = POLYVAL(auth_key, pad16(AD) || pad16(PT) || len_le64(AD) || len_le64(PT))
 *   S_s[0..11] ^= nonce;  S_s[15] &= 0x7f
 *   tag = AES(K_enc, S_s)
 * The length block counts BITS, little-endian (RFC 8452 section 4: the worked
 * example in section 8 shows 0x38 for a 7-byte AAD, i.e. 56 bits).  GCM
 * counts bits too, but big-endian.  An earlier reading of "byte lengths"
 * produced tags that matched no vector.
 * The MAC covers the PLAINTEXT, not the ciphertext, which is the other way
 * round from GCM.
 *
 * Encryption: AES-CTR with K_enc, initial block = tag with bit 127 set, the
 * counter being the first 32 bits read as a little-endian integer.
 *
 * POLYVAL goes through aead_polyval_mul_soft(), which implements RFC 8452's
 * definition including verified erratum 5854.  The accumulator recurrence
 * acc = (acc xor X_i) * auth_key is the definition, so no separate H is
 * needed.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_modes_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* acc = (acc xor block) * auth_key, in POLYVAL order. */
static void gs_polyval_block(uint8_t acc[16], const uint8_t auth_key[16],
                             const uint8_t block[16])
{
    aead_xor16(acc, block);
    aead_polyval_mul_soft(acc, auth_key);
}

/* Absorb `len` bytes, zero-padding the final partial block. */
static void gs_polyval_update(uint8_t acc[16], const uint8_t auth_key[16],
                              const uint8_t *data, size_t len)
{
    size_t off = 0u;

    while (off + 16u <= len) {
        gs_polyval_block(acc, auth_key, data + off);
        off += 16u;
    }
    if (off < len) {
        uint8_t last[16];

        memset(last, 0, 16u);
        memcpy(last, data + off, len - off);
        gs_polyval_block(acc, auth_key, last);
        aead_secure_zero(last, sizeof(last));
    }
}

/* Derive the per-nonce keys.  auth_key is 16 bytes, enc_key is kgk_len. */
static void gs_derive(const uint8_t *kgk, size_t kgk_len,
                      const uint8_t nonce[12], uint8_t auth_key[16],
                      uint8_t enc_key[32])
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    unsigned rounds = 0u;
    uint8_t block[16];
    uint8_t out[16];
    uint8_t material[48];
    size_t need = 16u + kgk_len;       /* 32 or 48 bytes */
    size_t produced = 0u;
    uint32_t i = 0u;

    aead_aes_expand_key(rk, kgk, kgk_len, &rounds);

    while (produced < need) {
        aead_store_le32(block, i);
        memcpy(block + 4, nonce, 12u);
        aead_aes_encrypt_block_soft(out, block, rk, rounds);
        memcpy(material + produced, out, 8u);
        produced += 8u;
        i++;
    }
    memcpy(auth_key, material, 16u);
    memcpy(enc_key, material + 16, kgk_len);

    aead_secure_zero(rk, sizeof(rk));
    aead_secure_zero(block, sizeof(block));
    aead_secure_zero(out, sizeof(out));
    aead_secure_zero(material, sizeof(material));
}

/* AES-CTR from `initial` with a 32-bit little-endian counter.  `blk_off`
 * pre-advances the counter by that many blocks. */
static void gs_ctr(const uint8_t *enc_key, size_t enc_key_len,
                   const uint8_t initial[16], uint64_t blk_off,
                   const uint8_t *in, size_t len, uint8_t *out)
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    unsigned rounds = 0u;
    uint8_t ctr[16];
    uint8_t ks[16];
    size_t off = 0u;

    aead_aes_expand_key(rk, enc_key, enc_key_len, &rounds);
    memcpy(ctr, initial, 16u);
    aead_store_le32(ctr, aead_load_le32(ctr) + (uint32_t)blk_off);

    while (off < len) {
        size_t n = len - off;
        size_t j;

        if (n > 16u) {
            n = 16u;
        }
        aead_aes_encrypt_block_soft(ks, ctr, rk, rounds);
        for (j = 0u; j < n; j++) {
            uint8_t b = in[off + j];

            out[off + j] = (uint8_t)(b ^ ks[j]);
        }
        aead_store_le32(ctr, aead_load_le32(ctr) + 1u);
        off += n;
    }
    aead_secure_zero(rk, sizeof(rk));
    aead_secure_zero(ctr, sizeof(ctr));
    aead_secure_zero(ks, sizeof(ks));
}

/* The initial CTR block: the tag with bit 127 set. */
static void gs_ctr0(uint8_t ctr[16], const uint8_t tag[16])
{
    memcpy(ctr, tag, 16u);
    ctr[15] = (uint8_t)(ctr[15] | 0x80u);
}

/* tag = AES(K_enc, S_s) with S_s already carrying the nonce xor and the
 * cleared top bit. */
static void gs_tag(const uint8_t *enc_key, size_t enc_key_len,
                   const uint8_t nonce[12], uint8_t s[16], uint8_t tag[16])
{
    uint8_t rk[AEAD_AES_RK_BYTES];
    unsigned rounds = 0u;
    unsigned i;

    for (i = 0u; i < 12u; i++) {
        s[i] = (uint8_t)(s[i] ^ nonce[i]);
    }
    s[15] = (uint8_t)(s[15] & 0x7fu);

    aead_aes_expand_key(rk, enc_key, enc_key_len, &rounds);
    aead_aes_encrypt_block_soft(tag, s, rk, rounds);
    aead_secure_zero(rk, sizeof(rk));
}

/* ------------------------------------------------------------------ */
/* Key access                                                          */
/* ------------------------------------------------------------------ */

static aead_status gs_kgk(const aead_siv_key *key, const uint8_t **kgk,
                          size_t *kgk_len)
{
    aead_cipher cipher;
    aead_status st;

    st = aead_siv_key_check(key, &cipher, NULL, kgk_len);
    if (st != AEAD_OK) {
        return st;
    }
    /* RFC 8452 defines AES-128-GCM-SIV and AES-256-GCM-SIV only. */
    if (cipher != AEAD_CIPHER_AES_128 && cipher != AEAD_CIPHER_AES_256) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (*kgk_len != 16u && *kgk_len != 32u) {
        return AEAD_ERR_KEY_LEN;
    }
    /* The key-generating key is the first half of the two-key context. */
    *kgk = key->opaque + AEAD_SIV_OFF_SCHED1 + AEAD_KEY_OFF_RK;
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Seal                                                                */
/* ------------------------------------------------------------------ */

aead_status aead_gcm_siv_seal(const aead_siv_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              const uint8_t *aad, size_t aad_len,
                              const uint8_t *in, size_t in_len,
                              uint8_t *out, size_t out_cap,
                              uint8_t *tag, size_t tag_len)
{
    const uint8_t *kgk;
    size_t kgk_len;
    uint8_t auth_key[16];
    uint8_t enc_key[32];
    uint8_t s[16];
    uint8_t lenblk[16];
    uint8_t ctr[16];
    aead_status st;

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 0);
    if (st != AEAD_OK) {
        return st;
    }
    if (nonce_len != AEAD_GCM_SIV_NONCE_BYTES) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (tag_len != AEAD_GCM_SIV_TAG_BYTES) {
        return AEAD_ERR_TAG_LEN;
    }
    /* The two limits are checked SEPARATELY (audit finding C23). */
    if (AEAD_LEN_EXCEEDS(aad_len, AEAD_GCM_SIV_MAX_BYTES)
        || AEAD_LEN_EXCEEDS(in_len, AEAD_GCM_SIV_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    st = gs_kgk(key, &kgk, &kgk_len);
    if (st != AEAD_OK) {
        return st;
    }

    gs_derive(kgk, kgk_len, nonce, auth_key, enc_key);

    memset(s, 0, 16u);
    gs_polyval_update(s, auth_key, aad, aad_len);
    gs_polyval_update(s, auth_key, in, in_len);
    aead_store_le64(lenblk, (uint64_t)aad_len * 8u);
    aead_store_le64(lenblk + 8, (uint64_t)in_len * 8u);
    gs_polyval_block(s, auth_key, lenblk);
    gs_tag(enc_key, kgk_len, nonce, s, tag);

    gs_ctr0(ctr, tag);
    if (in_len != 0u) {
        gs_ctr(enc_key, kgk_len, ctr, 0u, in, in_len, out);
    }

    aead_secure_zero(auth_key, sizeof(auth_key));
    aead_secure_zero(enc_key, sizeof(enc_key));
    aead_secure_zero(s, sizeof(s));
    aead_secure_zero(lenblk, sizeof(lenblk));
    aead_secure_zero(ctr, sizeof(ctr));
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Open                                                                */
/* ------------------------------------------------------------------ */

aead_status aead_gcm_siv_open(const aead_siv_key *key,
                              const uint8_t *nonce, size_t nonce_len,
                              const uint8_t *aad, size_t aad_len,
                              const uint8_t *in, size_t in_len,
                              uint8_t *out, size_t out_cap,
                              const uint8_t *tag, size_t tag_len)
{
    const uint8_t *kgk;
    size_t kgk_len;
    uint8_t auth_key[16];
    uint8_t enc_key[32];
    uint8_t s[16];
    uint8_t lenblk[16];
    uint8_t ctr[16];
    uint8_t want[16];
    uint8_t chunk[256];
    aead_status st;
    int bad;
    size_t off = 0u;

    st = aead_oneshot_validate(key, nonce, nonce_len, aad, aad_len, in, in_len,
                               out, out_cap, tag, tag_len, 1);
    if (st != AEAD_OK) {
        return st;
    }
    if (nonce_len != AEAD_GCM_SIV_NONCE_BYTES) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (tag_len != AEAD_GCM_SIV_TAG_BYTES) {
        return AEAD_ERR_TAG_LEN;
    }
    if (AEAD_LEN_EXCEEDS(aad_len, AEAD_GCM_SIV_MAX_BYTES)
        || AEAD_LEN_EXCEEDS(in_len, AEAD_GCM_SIV_MAX_BYTES)) {
        return AEAD_ERR_LENGTH_LIMIT;
    }
    st = gs_kgk(key, &kgk, &kgk_len);
    if (st != AEAD_OK) {
        return st;
    }

    gs_derive(kgk, kgk_len, nonce, auth_key, enc_key);
    gs_ctr0(ctr, tag);

    /*
     * GCM-SIV authenticates the plaintext, so the tag can only be checked
     * after the plaintext exists.  Decrypt into the caller's buffer when there
     * is one, otherwise into a bounded scratch buffer, and fold the plaintext
     * into POLYVAL in chunks so neither path needs a message-sized allocation.
     */
    memset(s, 0, 16u);
    gs_polyval_update(s, auth_key, aad, aad_len);
    while (off < in_len) {
        size_t n = in_len - off;

        if (n > sizeof(chunk)) {
            n = sizeof(chunk);
        }
        if (out != NULL) {
            gs_ctr(enc_key, kgk_len, ctr, (uint64_t)(off / 16u), in + off, n,
                   out + off);
            gs_polyval_update(s, auth_key, out + off, n);
        } else {
            gs_ctr(enc_key, kgk_len, ctr, (uint64_t)(off / 16u), in + off, n,
                   chunk);
            gs_polyval_update(s, auth_key, chunk, n);
            aead_secure_zero(chunk, sizeof(chunk));
        }
        off += n;
    }
    aead_store_le64(lenblk, (uint64_t)aad_len * 8u);
    aead_store_le64(lenblk + 8, (uint64_t)in_len * 8u);
    gs_polyval_block(s, auth_key, lenblk);
    gs_tag(enc_key, kgk_len, nonce, s, want);
    bad = aead_tag_equal(want, tag, 16u);

    aead_secure_zero(auth_key, sizeof(auth_key));
    aead_secure_zero(enc_key, sizeof(enc_key));
    aead_secure_zero(s, sizeof(s));
    aead_secure_zero(lenblk, sizeof(lenblk));
    aead_secure_zero(ctr, sizeof(ctr));
    aead_secure_zero(want, sizeof(want));

    if (bad != 0) {
        if (out != NULL) {
            aead_secure_zero(out, out_cap);
        }
        return AEAD_ERR_AUTH_FAILED;
    }
    return AEAD_OK;
}
