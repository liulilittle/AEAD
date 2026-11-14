/*
 * aead_xts.c -- XTS (IEEE 1619-2007) with ciphertext stealing, for AES-128,
 * AES-256 and SM4.
 *
 * *** XTS PROVIDES NO AUTHENTICATION. ***  A modified ciphertext decrypts to
 * modified plaintext with no error.  Use an AEAD where integrity matters.
 *
 * CONSTRUCTION
 * ------------
 *   tweak T_0 = E(key2, unit_idx) where unit_idx is the 128-bit data unit
 *               number encoded LITTLE-endian (low 64 bits then high 64 bits).
 *   for each block j: T_j = T_{j-1} * alpha in GF(2^128), where the
 *               multiplication is a left shift with 0x87 folded in when the
 *               top bit falls out (IEEE 1619 section 5.3; the same doubling
 *               aead_dbl_128() implements for CMAC).  It is NOT gf2p8mulb.
 *   C_j = E(key1, P_j xor T_j) xor T_j.
 *
 * CIPHERTEXT STEALING (IEEE 1619 section 5.3.2)
 * --------------------------------------------
 * For a unit of n full blocks plus a partial tail of m bytes (1 <= m < 16):
 *   CC = E(P_{n-1} xor T_{n-1}) xor T_{n-1}
 *   C_{n-1} = CC[0..m) || CT[m..16)
 *   CT = E(P_tail || CC[m..16)) xor T_n
 * and the last two output pieces are C_{n-1} (16 bytes) then CT[0..m).
 * Decryption inverts exactly that.  A unit whose length is a multiple of 16
 * has no tail and no stealing.
 *
 * BUFFERING
 * ---------
 * update() holds back at most 32 bytes, so the final one or two blocks can
 * still be rewritten by ciphertext stealing; final() emits exactly the held
 * bytes.  The sum of every out_len across update() and final() is unit_len.
 *
 * CONTEXT LAYOUT (896 bytes; from aead_modes.h)
 *   0    16  header
 *   16  240  key1 round keys
 *   256 240  key2 round keys
 *   496  16  tweak T for the next block to emit
 *   512  32  hold-back buffer
 *   544   8  unit length
 *   552   8  bytes fed
 *   560   8  bytes emitted
 *   568   8  next block index
 *   576   4  held bytes
 *   580   4  flags
 *   584 312  reserved
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "../core/aead_api_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Layout                                                              */
/* ------------------------------------------------------------------ */

#define AEAD_XTS_F_FINAL 0x00000001u

typedef struct aead_xts_layout {
    uint8_t  hdr[AEAD_HDR_BYTES];       /*   0 */
    uint8_t  rk1[AEAD_AES_RK_BYTES];    /*  16 */
    uint8_t  rk2[AEAD_AES_RK_BYTES];    /* 256 */
    uint8_t  tweak[16];                 /* 496 */
    uint8_t  hold[32];                  /* 512 */
    uint8_t  unit_len[8];               /* 544 */
    uint8_t  fed[8];                    /* 552 */
    uint8_t  emitted[8];                /* 560 */
    uint8_t  next_blk[8];               /* 568 */
    uint32_t held;                      /* 576 */
    uint32_t flags;                     /* 580 */
    uint8_t  reserved[312];             /* 584 */
} aead_xts_layout;

AEAD_STATIC_ASSERT(sizeof(aead_xts_layout) == AEAD_XTS_CTX_BYTES,
                   xts_layout_is_ctx_size);
AEAD_STATIC_ASSERT(offsetof(aead_xts_layout, rk1) == 16u, xts_rk1_off);
AEAD_STATIC_ASSERT(offsetof(aead_xts_layout, rk2) == 256u, xts_rk2_off);
AEAD_STATIC_ASSERT(offsetof(aead_xts_layout, tweak) == 496u, xts_tweak_off);
AEAD_STATIC_ASSERT(offsetof(aead_xts_layout, hold) == 512u, xts_hold_off);
AEAD_STATIC_ASSERT(offsetof(aead_xts_layout, unit_len) == 544u, xts_len_off);
AEAD_STATIC_ASSERT(offsetof(aead_xts_layout, fed) == 552u, xts_fed_off);
AEAD_STATIC_ASSERT(offsetof(aead_xts_layout, emitted) == 560u,
                   xts_emitted_off);
AEAD_STATIC_ASSERT(offsetof(aead_xts_layout, held) == 576u, xts_held_off);
AEAD_STATIC_ASSERT(offsetof(aead_xts_layout, flags) == 580u, xts_flags_off);

static aead_xts_layout *xts_of(aead_xts_ctx *ctx)
{
    return (aead_xts_layout *)(void *)ctx->opaque;
}

static size_t xts_unit_len(const aead_xts_layout *s)
{
    return (size_t)aead_load_le64(s->unit_len);
}

static size_t xts_fed(const aead_xts_layout *s)
{
    return (size_t)aead_load_le64(s->fed);
}

static int xts_decrypting(const aead_xts_layout *s)
{
    return AEAD_HDR_OF(s)->flags != 0u ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* Block primitives through the latched backend                        */
/* ------------------------------------------------------------------ */

static aead_status xts_enc_block(const aead_xts_layout *s,
                                 const uint8_t *rk, uint8_t out[16],
                                 const uint8_t in[16])
{
    const aead_backend_ops *ops =
        aead_ops_for((aead_backend)AEAD_HDR_OF(s)->backend);
    unsigned rounds = (unsigned)AEAD_HDR_OF(s)->rounds;

    if (aead_backend_is_poison((aead_backend)AEAD_HDR_OF(s)->backend)) {
        aead_backend_note_use((aead_backend)AEAD_HDR_OF(s)->backend);
        return AEAD_ERR_INTERNAL;
    }
    if (AEAD_HDR_OF(s)->cipher == (uint8_t)AEAD_CIPHER_SM4) {
        if (ops->sm4_encrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        ops->sm4_encrypt_block(out, in, rk);
    } else {
        if (ops->aes_encrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        ops->aes_encrypt_block(out, in, rk, rounds);
    }
    return AEAD_OK;
}

static aead_status xts_dec_block(const aead_xts_layout *s,
                                 const uint8_t *rk, uint8_t out[16],
                                 const uint8_t in[16])
{
    const aead_backend_ops *ops =
        aead_ops_for((aead_backend)AEAD_HDR_OF(s)->backend);
    unsigned rounds = (unsigned)AEAD_HDR_OF(s)->rounds;

    if (aead_backend_is_poison((aead_backend)AEAD_HDR_OF(s)->backend)) {
        aead_backend_note_use((aead_backend)AEAD_HDR_OF(s)->backend);
        return AEAD_ERR_INTERNAL;
    }
    if (AEAD_HDR_OF(s)->cipher == (uint8_t)AEAD_CIPHER_SM4) {
        if (ops->sm4_decrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        ops->sm4_decrypt_block(out, in, rk);
    } else {
        if (ops->aes_decrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        ops->aes_decrypt_block(out, in, rk, rounds);
    }
    return AEAD_OK;
}

/*
 * alpha * T.
 *
 * The tweak is a 128-bit LITTLE-ENDIAN value (the same encoding the data unit
 * number uses, and the one IEEE 1619 implementations and CAVP vectors use):
 * multiply by x is a left shift of that integer, i.e. a shift toward HIGHER
 * byte indices with the carry moving from byte i to byte i+1, and when bit 127
 * (bit 7 of byte 15) falls out, the reduction polynomial folds 0x87 back into
 * BYTE 0.  This is deliberately NOT aead_dbl_128(), which is the SP 800-38B
 * big-endian dbl() used by CMAC/OCB: same polynomial, opposite byte order.
 * Using the CMAC version here yields a ciphertext that fails every CAVP vector
 * from the second block on (and still round-trips, which is why the KATs, not
 * the round trip, are the guard).
 */
static void xts_tweak_mul_alpha(uint8_t t[16])
{
    /* Mask, not `0x87 & bit`: 0x87 & 1 == 1, which folds the wrong constant in
     * (0x01 instead of 0x87) and fails every vector from the second block on.
     * The mask is 0xFFFFFFFF when bit 127 was set, else 0. */
    uint32_t msb = (uint32_t)t[15] >> 7;
    uint32_t res = 0x87u & (0u - msb);
    uint32_t carry = 0u;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        uint32_t v = ((uint32_t)t[i] << 1) | carry;

        t[i] = (uint8_t)v;
        carry = v >> 8;
    }
    t[0] = (uint8_t)(t[0] ^ (uint8_t)res);
}

static aead_status xts_set_tweak(aead_xts_layout *s, uint64_t idx,
                                 uint64_t idx_high)
{
    uint8_t unit[16];
    uint8_t enc[16];
    aead_status st;

    /* The data unit number is encoded little-endian (aead_modes.h). */
    aead_store_le64(unit, idx);
    aead_store_le64(unit + 8u, idx_high);
    st = xts_enc_block(s, s->rk2, enc, unit);
    if (st != AEAD_OK) {
        return st;
    }
    memcpy(s->tweak, enc, 16u);
    aead_secure_zero(unit, sizeof(unit));
    aead_secure_zero(enc, sizeof(enc));
    return AEAD_OK;
}

/* One block at the current tweak; advances the tweak and block index. */
static aead_status xts_emit_block(aead_xts_layout *s, const uint8_t in[16],
                                  uint8_t out[16])
{
    uint8_t block[16];
    uint8_t tmp[16];
    aead_status st;
    unsigned j;
    int decrypt = xts_decrypting(s);

    if (decrypt) {
        /* P = D(C xor T) xor T: the tweak is applied on BOTH sides, so it must
         * be folded in before the block cipher call, not after it. */
        for (j = 0u; j < 16u; j++) {
            block[j] = (uint8_t)(in[j] ^ s->tweak[j]);
        }
        st = xts_dec_block(s, s->rk1, tmp, block);
        if (st != AEAD_OK) {
            return st;
        }
        for (j = 0u; j < 16u; j++) {
            block[j] = (uint8_t)(tmp[j] ^ s->tweak[j]);
        }
    } else {
        for (j = 0u; j < 16u; j++) {
            block[j] = (uint8_t)(in[j] ^ s->tweak[j]);
        }
        st = xts_enc_block(s, s->rk1, tmp, block);
        if (st != AEAD_OK) {
            return st;
        }
        for (j = 0u; j < 16u; j++) {
            block[j] = (uint8_t)(tmp[j] ^ s->tweak[j]);
        }
    }
    memcpy(out, block, 16u);
    xts_tweak_mul_alpha(s->tweak);
    aead_store_le64(s->next_blk, aead_load_le64(s->next_blk) + 1u);
    aead_secure_zero(block, sizeof(block));
    aead_secure_zero(tmp, sizeof(tmp));
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Ciphertext stealing for one pair (the only place the rule lives)     */
/* ------------------------------------------------------------------ */

/*
 * `prev` is block n-1 (16 bytes), `tail_in` the m-byte partial block
 * (1 <= m < 16).  On return `out_prev` receives C_{n-1} (16 bytes) and
 * `out_tail` the m-byte C_n.  T_{n-1} is s->tweak, T_n is alpha * T_{n-1}.
 *
 * IEEE 1619 section 5.3.2, exactly:
 *   CC    = E(P_{n-1} xor T_{n-1}) xor T_{n-1}
 *   C_{n-1} = E((P_tail || CC[m..16)) xor T_n) xor T_n
 *   C_n     = CC[0..m)                      <- the stolen head of CC
 * so the 16-byte output is the FULL block and the m-byte tail is the HEAD of
 * CC.  Getting these two the other way round produces a self-consistent but
 * wrong ciphertext (round trip still passes, every KAT fails).
 */
static aead_status xts_cts_pair(aead_xts_layout *s, int decrypt,
                                const uint8_t prev[16],
                                const uint8_t *tail_in, size_t m,
                                uint8_t out_prev[16], uint8_t *out_tail)
{
    uint8_t t_prev[16];
    uint8_t t_next[16];
    uint8_t cc[16];
    uint8_t ct[16];
    uint8_t block[16];
    aead_status st;
    unsigned j;

    memcpy(t_prev, s->tweak, 16u);
    memcpy(t_next, s->tweak, 16u);
    xts_tweak_mul_alpha(t_next);

    if (!decrypt) {
        /* CC = E(P_{n-1} xor T_{n-1}) xor T_{n-1}. */
        for (j = 0u; j < 16u; j++) {
            block[j] = (uint8_t)(prev[j] ^ t_prev[j]);
        }
        st = xts_enc_block(s, s->rk1, cc, block);
        if (st != AEAD_OK) {
            return st;
        }
        for (j = 0u; j < 16u; j++) {
            cc[j] = (uint8_t)(cc[j] ^ t_prev[j]);
        }
        /* C_{n-1} = E((P_tail || CC[m..16)) xor T_n) xor T_n.  The tweak is
         * applied on BOTH sides of the block cipher call. */
        memset(block, 0, sizeof(block));
        memcpy(block, tail_in, m);
        memcpy(block + m, cc + m, 16u - m);
        for (j = 0u; j < 16u; j++) {
            block[j] = (uint8_t)(block[j] ^ t_next[j]);
        }
        st = xts_enc_block(s, s->rk1, ct, block);
        if (st != AEAD_OK) {
            return st;
        }
        for (j = 0u; j < 16u; j++) {
            ct[j] = (uint8_t)(ct[j] ^ t_next[j]);
        }
        memcpy(out_prev, ct, 16u);
        memcpy(out_tail, cc, m);
    } else {
        /* PP = D(C_{n-1} xor T_n) xor T_n = P_tail || CC[m..16). */
        for (j = 0u; j < 16u; j++) {
            block[j] = (uint8_t)(prev[j] ^ t_next[j]);
        }
        st = xts_dec_block(s, s->rk1, ct, block);
        if (st != AEAD_OK) {
            return st;
        }
        for (j = 0u; j < 16u; j++) {
            ct[j] = (uint8_t)(ct[j] ^ t_next[j]);
        }
        /* Rebuild CC = C_n || PP[m..16) and decrypt with T_{n-1}.  T_{n-1} is
         * applied on both sides again. */
        memset(block, 0, sizeof(block));
        memcpy(block, tail_in, m);
        memcpy(block + m, ct + m, 16u - m);
        for (j = 0u; j < 16u; j++) {
            block[j] = (uint8_t)(block[j] ^ t_prev[j]);
        }
        st = xts_dec_block(s, s->rk1, cc, block);
        if (st != AEAD_OK) {
            return st;
        }
        for (j = 0u; j < 16u; j++) {
            cc[j] = (uint8_t)(cc[j] ^ t_prev[j]);
        }
        memcpy(out_prev, cc, 16u);
        memcpy(out_tail, ct, m);
    }

    /* Two blocks consumed. */
    aead_store_le64(s->next_blk, aead_load_le64(s->next_blk) + 2u);
    memcpy(s->tweak, t_next, 16u);
    xts_tweak_mul_alpha(s->tweak);
    aead_secure_zero(t_prev, sizeof(t_prev));
    aead_secure_zero(t_next, sizeof(t_next));
    aead_secure_zero(cc, sizeof(cc));
    aead_secure_zero(ct, sizeof(ct));
    aead_secure_zero(block, sizeof(block));
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* One-shot data unit (uses its own tweak walk)                         */
/* ------------------------------------------------------------------ */

static aead_status xts_unit(aead_xts_layout *s, int decrypt,
                            const uint8_t *in, size_t len, uint8_t *out)
{
    size_t blocks = len / 16u;
    size_t tail = len % 16u;
    /* Number of blocks that are NOT part of the CTS pair.  With a partial tail
     * the pair is (last full block, tail), so one block is held back. */
    size_t plain = tail != 0u ? blocks - 1u : blocks;
    size_t i;
    aead_status st;

    /*
     * Bulk path.  The per-block loop below calls the block primitive through a
     * function pointer and XORs the tweak byte by byte; on 64 KiB that measured
     * 22.5x slower than OpenSSL.  When the backend has a bulk XTS kernel we hand
     * it all the whole blocks at once.  The tweak must be advanced to the first
     * block of the CTS pair, so the bulk call is limited to `plain` blocks and
     * the CTS pair keeps using the scalar path.
     */
    if (plain != 0u) {
        const aead_backend_ops *ops =
            aead_ops_for((aead_backend)AEAD_HDR_OF(s)->backend);

        if (ops->xts_bulk != NULL
            && AEAD_HDR_OF(s)->cipher != (uint8_t)AEAD_CIPHER_SM4
            && !aead_backend_is_poison(
                   (aead_backend)AEAD_HDR_OF(s)->backend)) {
            ops->xts_bulk(out, in, plain * 16u, s->tweak, s->rk1,
                          (unsigned)AEAD_HDR_OF(s)->rounds, decrypt);
            aead_store_le64(s->next_blk,
                            aead_load_le64(s->next_blk) + (uint64_t)plain);
            i = plain;
        } else {
            i = 0u;
        }
    } else {
        i = 0u;
    }

    for (; i < plain; i++) {
        st = xts_emit_block(s, in + i * 16u, out + i * 16u);
        if (st != AEAD_OK) {
            return st;
        }
    }
    if (tail != 0u) {
        st = xts_cts_pair(s, decrypt, in + plain * 16u,
                          in + (plain + 1u) * 16u, tail,
                          out + plain * 16u, out + (plain + 1u) * 16u);
        if (st != AEAD_OK) {
            return st;
        }
    }
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Init                                                               */
/* ------------------------------------------------------------------ */

static aead_status xts_init_common(aead_xts_ctx *ctx, const aead_key *key1,
                                   const aead_key *key2, aead_dir dir,
                                   uint64_t unit_idx, uint64_t unit_idx_high,
                                   size_t unit_len, uint32_t flags)
{
    aead_xts_layout *s;
    const aead_hdr *h1;
    const aead_hdr *h2;
    aead_status st;

    if (ctx == NULL || key1 == NULL || key2 == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
    if (flags != AEAD_FLAG_NONE) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (dir != AEAD_ENCRYPT && dir != AEAD_DECRYPT) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (unit_len < (size_t)AEAD_XTS_MIN_BYTES ||
        unit_len > (size_t)AEAD_XTS_MAX_BYTES) {
        return AEAD_ERR_DATA_UNIT_LEN;
    }
    if (!aead_hdr_valid(key1, AEAD_CTX_KIND_KEY) ||
        !aead_hdr_valid(key2, AEAD_CTX_KIND_KEY)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    h1 = AEAD_KEY_HDR(key1);
    h2 = AEAD_KEY_HDR(key2);
    if (h1->cipher != h2->cipher) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (h1->cipher != (uint8_t)AEAD_CIPHER_AES_128 &&
        h1->cipher != (uint8_t)AEAD_CIPHER_AES_256 &&
        h1->cipher != (uint8_t)AEAD_CIPHER_SM4) {
        /* IEEE 1619 defines AES-192-XTS, but no CAVP file and no registry entry
         * exist for it here; refusing is honest (see src/api/CONTRACT_NOTES.md
         * item 4). */
        return AEAD_ERR_NOT_SUPPORTED;
    }
    /* IEEE 1619 section 5.3.5: key1 and key2 must be independent.  Compared in
     * constant time so the check does not leak where they differ.
     *
     * Compared over the SCHEDULE, not over the raw key bytes, because the
     * schedule is what actually feeds the block cipher.  This is not stricter
     * than comparing key_len raw bytes: the AES and SM4 key schedules are
     * invertible (the raw key is recoverable from the expanded schedule), so
     * "schedules equal" and "raw keys equal" accept exactly the same inputs.
     * A raw-byte comparison would additionally need to know where the caller
     * stored the key, which the aead_key layout does not guarantee.
     *
     * The length is the SCHEDULE length: (rounds+1)*16 for AES (the last round
     * key is part of the schedule), and AEAD_SM4_RK_BYTES for SM4 -- NOT
     * rounds*16, because SM4 reports 32 rounds but expands to only 128 bytes,
     * so rounds*16 would read 512 bytes out of the 240-byte round-key area
     * (caught by ASan). */
    {
        size_t rk_len = h1->cipher == (uint8_t)AEAD_CIPHER_SM4
                      ? (size_t)AEAD_SM4_RK_BYTES
                      : ((size_t)h1->rounds + 1u) * 16u;

        if (aead_ct_memcmp(AEAD_KEY_RK(key1), AEAD_KEY_RK(key2), rk_len) == 0) {
            return AEAD_ERR_INVALID_ARG;
        }
    }

    s = xts_of(ctx);
    memcpy(s->rk1, AEAD_KEY_RK(key1), AEAD_AES_RK_BYTES);
    memcpy(s->rk2, AEAD_KEY_RK(key2), AEAD_AES_RK_BYTES);
    aead_store_le64(s->unit_len, (uint64_t)unit_len);
    s->held = 0u;
    s->flags = 0u;
    /* Direction goes in the header's flags byte so the public flag word stays
     * AEAD_FLAG_NONE, as aead_modes.h requires. */
    aead_hdr_init(ctx, AEAD_CTX_KIND_XTS, (aead_cipher)h1->cipher,
                  (aead_backend)h1->backend, h1->rounds, h1->key_len,
                  (dir == AEAD_DECRYPT) ? 1u : 0u);

    st = xts_set_tweak(s, unit_idx, unit_idx_high);
    if (st != AEAD_OK) {
        aead_secure_zero(ctx, sizeof(*ctx));
        return st;
    }
    return AEAD_OK;
}

aead_status aead_xts_init(aead_xts_ctx *ctx, const aead_key *key1,
                          const aead_key *key2, aead_dir dir,
                          uint64_t unit_idx, uint64_t unit_idx_high,
                          size_t unit_len, uint32_t flags)
{
    return xts_init_common(ctx, key1, key2, dir, unit_idx, unit_idx_high,
                           unit_len, flags);
}

aead_status aead_xts_init_encrypt(aead_xts_ctx *ctx, const aead_key *key1,
                                  const aead_key *key2, uint64_t unit_idx,
                                  uint64_t unit_idx_high, size_t unit_len)
{
    return xts_init_common(ctx, key1, key2, AEAD_ENCRYPT, unit_idx,
                           unit_idx_high, unit_len, AEAD_FLAG_NONE);
}

aead_status aead_xts_init_decrypt(aead_xts_ctx *ctx, const aead_key *key1,
                                  const aead_key *key2, uint64_t unit_idx,
                                  uint64_t unit_idx_high, size_t unit_len)
{
    return xts_init_common(ctx, key1, key2, AEAD_DECRYPT, unit_idx,
                           unit_idx_high, unit_len, AEAD_FLAG_NONE);
}

/* ------------------------------------------------------------------ */
/* Streaming                                                          */
/* ------------------------------------------------------------------ */

aead_status aead_xts_update(aead_xts_ctx *ctx, const uint8_t *in, size_t len,
                            uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_xts_layout *s;
    size_t unit_len;
    size_t fed;
    size_t in_pos = 0u;
    size_t emit = 0u;

    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_XTS)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = xts_of(ctx);
    if ((s->flags & AEAD_XTS_F_FINAL) != 0u) {
        return AEAD_ERR_STATE;
    }
    if (len == 0u) {
        return AEAD_OK;          /* I7: a zero-length update is a no-op */
    }
    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    unit_len = xts_unit_len(s);
    fed = xts_fed(s);
    if (len > unit_len - fed) {
        return AEAD_ERR_DATA_UNIT_LEN;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (in != out && aead_ranges_overlap(in, len, out, len)) {
        return AEAD_ERR_OVERLAP;
    }

    /*
     * Invariant: at the top of the loop `held + remaining > 32`, so at least
     * one whole block can be emitted and at least 32 bytes stay buffered.  On
     * exit `held + remaining <= 32`, which is exactly the amount the final
     * one or two blocks need.
     *
     * Bulk path: once the 32-byte hold is drained, the remaining whole blocks
     * can go to the backend's bulk kernel in one call.  The scalar path below
     * costs a function-pointer call plus a byte-at-a-time tweak XOR per block
     * and measured 22.5x slower than OpenSSL on 64 KiB.
     */
    {
        const aead_backend_ops *ops =
            aead_ops_for((aead_backend)AEAD_HDR_OF(s)->backend);
        int bulk_ok = ops->xts_bulk != NULL
                   && AEAD_HDR_OF(s)->cipher != (uint8_t)AEAD_CIPHER_SM4
                   && !aead_backend_is_poison(
                          (aead_backend)AEAD_HDR_OF(s)->backend);

        if (bulk_ok) {
            /* Drain the hold one block at a time first, so the tweak and the
             * block index stay in step. */
            while ((size_t)s->held + (len - in_pos) > 32u && s->held >= 16u) {
                aead_status st = xts_emit_block(s, s->hold, out + emit);

                if (st != AEAD_OK) {
                    return st;
                }
                emit += 16u;
                memmove(s->hold, s->hold + 16u, s->held - 16u);
                s->held -= 16u;
            }
            /* Now the input is block-aligned (held == 0) and at least 32 bytes
             * must stay buffered for CTS, so send everything except the last
             * 32 bytes through the bulk kernel. */
            if (s->held == 0u && (len - in_pos) > 32u) {
                size_t bulk = ((len - in_pos) - 32u) & ~(size_t)15u;

                if (bulk != 0u) {
                    ops->xts_bulk(out + emit, in + in_pos, bulk, s->tweak,
                                  s->rk1, (unsigned)AEAD_HDR_OF(s)->rounds,
                                  xts_decrypting(s));
                    aead_store_le64(
                        s->next_blk,
                        aead_load_le64(s->next_blk) + (uint64_t)(bulk / 16u));
                    in_pos += bulk;
                    emit += bulk;
                }
            }
        }
    }

    while ((size_t)s->held + (len - in_pos) > 32u) {
        aead_status st;

        if (s->held < 16u) {
            size_t take = 16u - (size_t)s->held;

            memcpy(s->hold + s->held, in + in_pos, take);
            s->held = 16u;
            in_pos += take;
        }
        st = xts_emit_block(s, s->hold, out + emit);
        if (st != AEAD_OK) {
            return st;
        }
        emit += 16u;
        memmove(s->hold, s->hold + 16u, s->held - 16u);
        s->held -= 16u;
    }
    if (in_pos < len) {
        size_t rest = len - in_pos;

        memcpy(s->hold + s->held, in + in_pos, rest);
        s->held += (uint32_t)rest;
    }

    aead_store_le64(s->fed, (uint64_t)(fed + len));
    *out_len = emit;
    return AEAD_OK;
}

aead_status aead_xts_final(aead_xts_ctx *ctx, uint8_t *out, size_t out_cap,
                           size_t *out_len)
{
    aead_xts_layout *s;
    size_t unit_len;
    size_t fed;
    size_t tail;
    size_t want;
    aead_status st = AEAD_OK;

    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_XTS)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = xts_of(ctx);
    if ((s->flags & AEAD_XTS_F_FINAL) != 0u) {
        return AEAD_ERR_STATE;
    }
    unit_len = xts_unit_len(s);
    fed = xts_fed(s);
    if (fed != unit_len) {
        return AEAD_ERR_STATE;
    }
    tail = unit_len % 16u;
    want = (size_t)s->held;
    if (tail != 0u) {
        if (want != 16u + tail) {
            return AEAD_ERR_INTERNAL;
        }
    } else if (want != 16u && want != 32u) {
        return AEAD_ERR_INTERNAL;
    }
    if (out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out_cap < want) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    if (tail != 0u) {
        st = xts_cts_pair(s, xts_decrypting(s), s->hold, s->hold + 16u, tail,
                          out, out + 16u);
    } else {
        size_t n = want / 16u;
        size_t i;

        for (i = 0u; i < n; i++) {
            st = xts_emit_block(s, s->hold + i * 16u, out + i * 16u);
            if (st != AEAD_OK) {
                break;
            }
        }
    }
    if (st != AEAD_OK) {
        return st;
    }

    s->flags |= AEAD_XTS_F_FINAL;
    aead_store_le64(s->emitted,
                    aead_load_le64(s->emitted) + (uint64_t)want);
    *out_len = want;
    return AEAD_OK;
}

void aead_xts_clear(aead_xts_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

/* ------------------------------------------------------------------ */
/* One-shot data unit                                                  */
/* ------------------------------------------------------------------ */

static aead_status xts_oneshot(const aead_key *key1, const aead_key *key2,
                               uint64_t unit_idx, uint64_t unit_idx_high,
                               int decrypt, const uint8_t *in, size_t len,
                               uint8_t *out, size_t out_cap)
{
    aead_xts_ctx ctx;
    aead_xts_layout *s;
    aead_status st;

    if (in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len < (size_t)AEAD_XTS_MIN_BYTES || len > (size_t)AEAD_XTS_MAX_BYTES) {
        return AEAD_ERR_DATA_UNIT_LEN;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (in != out && aead_ranges_overlap(in, len, out, len)) {
        return AEAD_ERR_OVERLAP;
    }
    st = xts_init_common(&ctx, key1, key2,
                         decrypt ? AEAD_DECRYPT : AEAD_ENCRYPT, unit_idx,
                         unit_idx_high, len, AEAD_FLAG_NONE);
    if (st != AEAD_OK) {
        return st;
    }
    s = xts_of(&ctx);
    st = xts_unit(s, decrypt, in, len, out);
    aead_xts_clear(&ctx);
    return st;
}

aead_status aead_xts_encrypt_unit(const aead_key *key1, const aead_key *key2,
                                  uint64_t unit_idx, uint64_t unit_idx_high,
                                  const uint8_t *in, size_t len, uint8_t *out,
                                  size_t out_cap)
{
    return xts_oneshot(key1, key2, unit_idx, unit_idx_high, 0, in, len, out,
                       out_cap);
}

aead_status aead_xts_decrypt_unit(const aead_key *key1, const aead_key *key2,
                                  uint64_t unit_idx, uint64_t unit_idx_high,
                                  const uint8_t *in, size_t len, uint8_t *out,
                                  size_t out_cap)
{
    return xts_oneshot(key1, key2, unit_idx, unit_idx_high, 1, in, len, out,
                       out_cap);
}
