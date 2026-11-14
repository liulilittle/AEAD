/*
 * aead_stream.c -- the stateful streaming layer for ECB / CBC / CFB128 / OFB /
 * CTR over any 128-bit block cipher (AES-128/192/256 and SM4).
 *
 * STATE MODEL (this is the whole point of the file)
 * -------------------------------------------------
 * Every call continues exactly where the previous one stopped, the way an EVP
 * context does: the feedback register, the keystream position inside the
 * current block, the counter value, the partial-block buffer and the byte
 * total all live in the context and are updated in place.  Splitting one
 * message into fragments therefore produces the same bytes as a single call,
 * byte for byte, for every fragment length including 1 and lengths that are
 * not multiples of 16.
 *
 * The three keystream modes follow the OpenSSL reference layout, which is what
 * makes them EVP-compatible across fragment boundaries:
 *
 *   CFB128  reg holds the 16-byte feedback block; byte reg[pos] is the next
 *           keystream byte; the ciphertext byte is written back into reg[pos]
 *           (encrypt: the output byte, decrypt: the input byte) and pos
 *           advances modulo 16.  When pos wraps to 0, reg is re-encrypted.
 *   OFB     reg holds the current keystream block; reg is replaced by
 *           E(reg) whenever pos wraps to 0.
 *   CTR     reg is the counter block, ks the keystream generated from it; the
 *           counter is incremented immediately after generation.
 *
 * ECB and CBC are block modes: they consume whole 16-byte blocks and keep the
 * remaining 0..15 input bytes in a residual buffer.  A padded ECB/CBC decrypt
 * additionally holds back one whole plaintext block so final() can verify and
 * strip the PKCS#7 padding without ever having released unverified plaintext.
 *
 * CAPACITY RULE (the one place this file cannot satisfy the header literally)
 * ---------------------------------------------------------------------------
 * The header says `out_cap >= len` and `*out_len <= len` on every update().
 * Those two cannot both hold for a buffering block mode: a 1-byte fragment can
 * complete a block carried over from earlier calls, and 16 bytes then have to
 * go somewhere.  Three ways out exist, and only one of them is safe:
 *
 *   (a) write the 16 bytes anyway -> overflows a buffer sized exactly `len`;
 *   (b) park them in the context -> the amount parked grows without bound for
 *       a caller that keeps fragmenting below the block size (each call can
 *       add up to 15 bytes of backlog), so a fixed context cannot hold it;
 *   (c) report AEAD_ERR_BUFFER_TOO_SMALL and consume nothing -> the caller
 *       retries with a larger buffer, exactly as EVP_EncryptUpdate documents
 *       ("out must have inl + cipher_block_size - 1 bytes").
 *
 * This implementation takes (c), which is the only bounded, non-corrupting
 * choice, and therefore enforces:
 *
 *   - `out_cap >= len`                      (the header's floor, always)
 *   - `out_cap >= 16 * blocks_available`    (what the call actually needs)
 *   - `*out_len <= out_cap`                 (never writes past the buffer)
 *
 * A caller that fragments below the block size must therefore pass
 * `out_cap >= len + 15`, the same allowance EVP documents.  See
 * src/modes/CONTRACT_NOTES.md item 3 for the full argument and the two
 * alternatives that were rejected.
 *
 * In every other respect `*out_len <= len` holds: for CFB128/OFB/CTR exactly
 * `*out_len == len`, and for a block mode any call whose fragment is at least
 * one block long returns `*out_len <= len`.
 *
 * IN-PLACE SAFETY
 * ---------------
 * With in == out the write cursor can pass the read cursor by up to 15 bytes,
 * because the last residual bytes are not consumed by the block that just got
 * written.  Those bytes are saved into a 16-byte local BEFORE the first write
 * and restored afterwards, so no unread input is ever destroyed.  Every block
 * is copied into a local before being written, which covers the rest.  Partial
 * overlap (anything other than exact equality) is rejected up front.
 *
 * CONTEXT LAYOUT (448 bytes; see also src/modes/CONTRACT_NOTES.md)
 * ---------------------------------------------------------------
 *   0   16  header
 *   16  240 embedded AES/SM4 round keys (copied from the aead_key)
 *   256 16  IV / feedback register / CTR counter
 *   272 16  residual input buffer (0..15 bytes)
 *   288 16  CTR keystream block
 *   304 4   full latched flag word
 *   308 1   mode, 309 dir, 310 keystream position, 311 residual length
 *   312 1   failed, 313 held-block-present, 314 counter wrapped, 315 pad
 *   316 4   unused
 *   320 8   total bytes fed
 *   328 16  held plaintext block (padded decrypt)
 *   344 104 reserved
 *   448
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Layout                                                              */
/* ------------------------------------------------------------------ */

typedef struct aead_stream_layout {
    uint8_t  hdr[AEAD_HDR_BYTES];   /*   0 */
    uint8_t  rk[AEAD_AES_RK_BYTES]; /*  16 */
    uint8_t  reg[16];               /* 256 */
    uint8_t  buf[16];               /* 272 */
    uint8_t  ks[16];                /* 288 */
    uint32_t flags;                 /* 304 */
    uint8_t  mode;                  /* 308 */
    uint8_t  dir;                   /* 309 */
    uint8_t  pos;                   /* 310 */
    uint8_t  buflen;                /* 311 */
    uint8_t  failed;                /* 312 */
    uint8_t  have;                  /* 313 */
    uint8_t  wrapped;               /* 314 */
    uint8_t  pad0;                  /* 315 */
    uint32_t unused0;               /* 316 */
    uint64_t total;                 /* 320 */
    uint8_t  hold[16];              /* 328 */
    uint8_t  reserved[104];         /* 344 */
} aead_stream_layout;

AEAD_STATIC_ASSERT(sizeof(aead_stream_layout) == AEAD_STREAM_CTX_BYTES,
                   stream_layout_is_ctx_size);
AEAD_STATIC_ASSERT(offsetof(aead_stream_layout, reg) == 256u, stream_reg_off);
AEAD_STATIC_ASSERT(offsetof(aead_stream_layout, buf) == 272u, stream_buf_off);
AEAD_STATIC_ASSERT(offsetof(aead_stream_layout, ks) == 288u, stream_ks_off);
AEAD_STATIC_ASSERT(offsetof(aead_stream_layout, flags) == 304u, stream_flags_off);
AEAD_STATIC_ASSERT(offsetof(aead_stream_layout, mode) == 308u, stream_mode_off);
AEAD_STATIC_ASSERT(offsetof(aead_stream_layout, total) == 320u, stream_total_off);
AEAD_STATIC_ASSERT(offsetof(aead_stream_layout, hold) == 328u, stream_hold_off);
AEAD_STATIC_ASSERT(offsetof(aead_stream_layout, hold) + 16u <=
                   AEAD_STREAM_CTX_BYTES, stream_hold_fits);
AEAD_STATIC_ASSERT(AEAD_HDR_BYTES + AEAD_AES_RK_BYTES == 256u, stream_rk_ends);
AEAD_STATIC_ASSERT(AEAD_STREAM_CTX_ALIGN >= 8u, stream_align_ok);

static aead_stream_layout *stream_of(aead_stream_ctx *ctx)
{
    return (aead_stream_layout *)(void *)ctx->opaque;
}

static const aead_stream_layout *stream_of_c(const aead_stream_ctx *ctx)
{
    return (const aead_stream_layout *)(const void *)ctx->opaque;
}

static aead_hdr *stream_hdr(aead_stream_ctx *ctx)
{
    return (aead_hdr *)(void *)ctx->opaque;
}

/* ------------------------------------------------------------------ */
/* Block primitives through the latched backend                        */
/* ------------------------------------------------------------------ */

static void stream_encrypt_block(const aead_hdr *h, const uint8_t *rk,
                                 uint8_t out[16], const uint8_t in[16])
{
    const aead_backend_ops *ops = aead_ops_for((aead_backend)h->backend);

    if (h->cipher == (uint8_t)AEAD_CIPHER_SM4) {
        ops->sm4_encrypt_block(out, in, rk);
    } else {
        ops->aes_encrypt_block(out, in, rk, (unsigned)h->rounds);
    }
}

static void stream_decrypt_block(const aead_hdr *h, const uint8_t *rk,
                                 uint8_t out[16], const uint8_t in[16])
{
    const aead_backend_ops *ops = aead_ops_for((aead_backend)h->backend);

    if (h->cipher == (uint8_t)AEAD_CIPHER_SM4) {
        ops->sm4_decrypt_block(out, in, rk);
    } else {
        ops->aes_decrypt_block(out, in, rk, (unsigned)h->rounds);
    }
}

/* ------------------------------------------------------------------ */
/* CTR helpers                                                         */
/* ------------------------------------------------------------------ */

/* Increment the 128-bit big-endian counter, low 32 bits only when asked.
 * Returns 1 when the incremented field wrapped to zero. */
static int stream_ctr_inc(uint8_t ctr[16], int low32)
{
    if (low32) {
        return aead_inc_be32(ctr + 12);
    }
    if (aead_inc_be64(ctr + 8)) {
        return aead_inc_be64(ctr);
    }
    return 0;
}

/*
 * Exact number of keystream bytes left before the counter domain is used up,
 * saturated to UINT64_MAX when the true value does not fit in 64 bits:
 *
 *   remaining = (pos ? 16 - pos : 0) + (2^N - value(reg)) * 16
 *
 * with N = 128, or 32 for AEAD_FLAG_CTR_LOW32.  A counter that has already
 * wrapped leaves only the unconsumed tail of the block in `ks`.
 */
static uint64_t stream_ctr_remaining_calc(const aead_stream_layout *s)
{
    uint64_t extra = (s->pos != 0u) ? (uint64_t)(16u - s->pos) : 0u;

    if (s->wrapped != 0u) {
        return extra;
    }
    if ((s->flags & AEAD_FLAG_CTR_LOW32) != 0u) {
        uint64_t v = (uint64_t)aead_load_be32(s->reg + 12);
        uint64_t blocks = (uint64_t)0x100000000ull - v;

        return blocks * 16u + extra;
    }

    {
        uint64_t hi = aead_load_be64(s->reg);
        uint64_t lo = aead_load_be64(s->reg + 8);
        uint64_t lo2;
        uint64_t hi2;
        uint64_t rem;

        if (hi == 0u && lo == 0u) {
            /* 2^128 blocks: far beyond anything uint64_t can hold. */
            return ~(uint64_t)0;
        }
        lo2 = (uint64_t)0u - lo;
        hi2 = ~hi + ((lo == 0u) ? 1u : 0u);
        if (hi2 != 0u) {
            return ~(uint64_t)0;
        }
        if (lo2 > ((~(uint64_t)0) >> 4)) {
            return ~(uint64_t)0;
        }
        rem = lo2 << 4;
        if (rem > ((~(uint64_t)0) - extra)) {
            return ~(uint64_t)0;
        }
        return rem + extra;
    }
}

/* ------------------------------------------------------------------ */
/* PKCS#7 padding (public helpers from aead_modes.h)                   */
/* ------------------------------------------------------------------ */

size_t aead_pkcs7_pad_len(size_t len)
{
    size_t r = len % AEAD_BLOCK_BYTES;

    return AEAD_BLOCK_BYTES - r; /* 1..16, a whole block when len % 16 == 0 */
}

aead_status aead_pkcs7_pad(uint8_t *buf, size_t cap, size_t len,
                           size_t *out_len)
{
    size_t pad;
    size_t i;

    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (buf == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    pad = aead_pkcs7_pad_len(len);
    if (cap < len || cap - len < pad) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    for (i = 0u; i < pad; i++) {
        buf[len + i] = (uint8_t)pad;
    }
    *out_len = len + pad;
    return AEAD_OK;
}

/* Constant-time PKCS#7 validation over `len` bytes (len >= 16).  Returns 1 when
 * well formed and writes the pad length. */
static int stream_pad_ok(const uint8_t *buf, size_t len, unsigned *pad_len)
{
    uint32_t pad = (uint32_t)buf[len - 1u];
    uint32_t diff = 0u;
    uint32_t ok;
    unsigned i;

    for (i = 1u; i <= 16u; i++) {
        uint32_t in_pad = (i <= pad) ? 0xFFFFFFFFu : 0u;

        diff |= (uint32_t)(buf[len - (size_t)i] ^ (uint8_t)pad) & in_pad;
    }
    ok = aead_ct_is_zero_u32(diff);
    ok &= (pad != 0u) ? 1u : 0u;
    ok &= (pad <= 16u) ? 1u : 0u;
    *pad_len = pad;
    return (int)ok;
}

aead_status aead_pkcs7_unpad(const uint8_t *buf, size_t len, size_t *out_len)
{
    unsigned pad = 0u;

    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;
    if (buf == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len == 0u) {
        return AEAD_ERR_AUTH_FAILED;
    }
    if (len < 16u) {
        /* Padding is defined on a whole block.  Validate the short buffer as
         * if it were the tail of a zero-filled block, so the check stays
         * branch-free with respect to the padding contents, then require the
         * claimed pad length to fit in what the caller actually supplied. */
        uint8_t block[16];
        int ok;

        memset(block, 0, sizeof(block));
        memcpy(block + (16u - len), buf, len);
        ok = stream_pad_ok(block, 16u, &pad);
        aead_secure_zero(block, sizeof(block));
        if (ok == 0 || (size_t)pad > len) {
            return AEAD_ERR_AUTH_FAILED;
        }
        *out_len = len - (size_t)pad;
        return AEAD_OK;
    }
    if (stream_pad_ok(buf, len, &pad) == 0) {
        return AEAD_ERR_AUTH_FAILED;
    }
    *out_len = len - (size_t)pad;
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* One complete block                                                  */
/* ------------------------------------------------------------------ */

/*
 * Transform one 16-byte block.  `obuf` receives 16 bytes and *produced is 16,
 * except for a padded decrypt, where the block is held back in `hold` (the
 * previous held block, if any, is released first) and *produced is 0 or 16.
 */
static void stream_one_block(aead_stream_layout *s, const aead_hdr *h,
                             const uint8_t *blk, uint8_t *obuf,
                             size_t *produced)
{
    uint8_t tmp[16];
    int encrypting = (s->dir == (uint8_t)AEAD_ENCRYPT);

    *produced = 0u;
    switch (s->mode) {
    case (uint8_t)AEAD_MODE_ECB:
        if (encrypting) {
            stream_encrypt_block(h, s->rk, tmp, blk);
        } else {
            stream_decrypt_block(h, s->rk, tmp, blk);
        }
        break;
    case (uint8_t)AEAD_MODE_CBC:
        if (encrypting) {
            uint8_t x[16];
            unsigned i;

            for (i = 0u; i < 16u; i++) {
                x[i] = (uint8_t)(blk[i] ^ s->reg[i]);
            }
            stream_encrypt_block(h, s->rk, tmp, x);
            memcpy(s->reg, tmp, 16u);
            aead_secure_zero(x, sizeof(x));
        } else {
            uint8_t ct[16];
            unsigned i;

            memcpy(ct, blk, 16u);
            stream_decrypt_block(h, s->rk, tmp, ct);
            for (i = 0u; i < 16u; i++) {
                tmp[i] = (uint8_t)(tmp[i] ^ s->reg[i]);
            }
            memcpy(s->reg, ct, 16u);
            aead_secure_zero(ct, sizeof(ct));
        }
        break;
    default:
        /* Callers only reach here for ECB/CBC. */
        memset(tmp, 0, sizeof(tmp));
        break;
    }

    if (!encrypting && (s->flags & AEAD_FLAG_NO_PADDING) == 0u) {
        if (s->have != 0u) {
            memcpy(obuf, s->hold, 16u);
            *produced = 16u;
        }
        memcpy(s->hold, tmp, 16u);
        s->have = 1u;
    } else {
        memcpy(obuf, tmp, 16u);
        *produced = 16u;
    }

    aead_secure_zero(tmp, sizeof(tmp));
}

/* ------------------------------------------------------------------ */
/* Block-mode update                                                   */
/* ------------------------------------------------------------------ */

/* Whole blocks this call will process: all of them, because the residual is
 * flushed and every 16-byte group is transformed. */
static size_t stream_blocks_available(const aead_stream_layout *s, size_t len)
{
    return ((size_t)s->buflen + len) / AEAD_BLOCK_BYTES;
}

/* Bytes this call will hand back.  A padded decrypt keeps the last plaintext
 * block in `hold` for padding verification, so it emits one block less. */
static size_t stream_bytes_expected(const aead_stream_layout *s, size_t blocks)
{
    size_t bytes = blocks * AEAD_BLOCK_BYTES;

    if (s->dir == (uint8_t)AEAD_DECRYPT &&
        (s->flags & AEAD_FLAG_NO_PADDING) == 0u) {
        if (blocks == 0u) {
            return 0u;
        }
        /*
         * A pending `hold` block changes the arithmetic: this call emits it
         * before doing anything else (see stream_block_update()), so it
         * produces a full `blocks` blocks instead of holding one back.  Without
         * this the caller would size its buffer one block short and the flush
         * would write past it.
         */
        if (s->have != 0u) {
            return bytes;
        }
        return bytes - AEAD_BLOCK_BYTES;
    }
    return bytes;
}

/*
 * In-place variant of stream_block_update().
 *
 * A block write covers out[16i, 16i+16).  With exact aliasing the read cursor
 * is only at 16i - residual + 16, so the write would destroy the first
 * `residual` bytes of the NEXT block (and on the last iteration the residual
 * itself).  Keeping one block of lookahead in a private buffer fixes that:
 * block i+1 is copied into `nxt` before block i is written, so the write can
 * only damage bytes that are already copied aside.
 *
 * This is only called when the caller's write window is contained in its own
 * input window (required <= len); see the guard in aead_stream_update().  The
 * lookahead protects the bytes of the CURRENT window that the write would
 * otherwise land on.
 *
 * The accounting is: v counts bytes of `in` already taken (either into `cur`
 * for the first block or into `nxt` for the lookahead), and every refill reads
 * at in + v, which is strictly beyond the region the previous write touched.
 */
static size_t stream_block_update_ip(aead_stream_layout *s, const aead_hdr *h,
                                     const uint8_t *in, size_t len,
                                     size_t blocks, uint8_t *out)
{
    uint8_t cur[16];
    uint8_t nxt[16];
    uint8_t obuf[16];
    size_t cur_len = (size_t)s->buflen;
    size_t nxt_len;
    size_t v = 0u;
    size_t produced = 0u;
    size_t got;
    size_t take;
    size_t i;

    if (blocks == 0u) {
        memcpy(s->buf + cur_len, in, len);
        s->buflen = (uint8_t)(cur_len + len);
        return 0u;
    }

    /* First block: residual prefix plus the head of `in`. */
    memcpy(cur, s->buf, cur_len);
    s->buflen = 0u;
    take = 16u - cur_len;
    memcpy(cur + cur_len, in, take);
    cur_len += take;
    v += take;

    nxt_len = ((len - v) < 16u) ? (len - v) : 16u;
    memcpy(nxt, in + v, nxt_len);
    v += nxt_len;

    for (i = 0u; i < blocks; i++) {
        stream_one_block(s, h, cur, obuf, &got);
        if (got != 0u) {
            memcpy(out + produced, obuf, got);
            produced += got;
        }
        /* `nxt` is a private copy taken before the write, so moving it into
         * `cur` is safe and the refill reads past everything already written. */
        memcpy(cur, nxt, 16u);
        cur_len = nxt_len;
        nxt_len = ((len - v) < 16u) ? (len - v) : 16u;
        if (nxt_len != 0u) {
            memcpy(nxt, in + v, nxt_len);
            v += nxt_len;
        }
    }

    if (cur_len != 0u) {
        memcpy(s->buf, cur, cur_len);
        s->buflen = (uint8_t)cur_len;
    }

    aead_secure_zero(cur, sizeof(cur));
    aead_secure_zero(nxt, sizeof(nxt));
    aead_secure_zero(obuf, sizeof(obuf));
    return produced;
}

/*
 * Process exactly `blocks` whole blocks from (residual || in) and emit
 * `stream_bytes_expected()` bytes into `out`.  The caller has already checked
 * the capacity, so no bound check is needed here.  The unread remainder
 * (0..15 bytes) becomes the new residual.
 *
 * When blocks == 0 nothing is consumed from `in`, so `off` is 0 and the whole
 * input is appended to the residual.  Otherwise
 *     off = 16 * blocks - residual_at_entry
 * which is always <= len because 16 * blocks <= residual + len.
 */
static size_t stream_block_update(aead_stream_layout *s, const aead_hdr *h,
                                  const uint8_t *in, size_t len, size_t blocks,
                                  uint8_t *out)
{
    uint8_t blk[16];
    uint8_t obuf[16];
    size_t entry_buflen = (size_t)s->buflen;
    size_t off = (blocks == 0u) ? 0u
                                : blocks * AEAD_BLOCK_BYTES - entry_buflen;
    size_t remainder = len - off;
    size_t produced = 0u;
    size_t consumed = 0u;
    size_t got;
    size_t i;

    /*
     * Bulk CBC.  The per-block loop below costs a function-pointer call and a
     * 16-byte copy per block; the backend kernels process whole buffers and
     * had no callers before this, so every vectorised CBC kernel was dead
     * code.
     *
     * Requires: no residual block, whole blocks only, AES (the SM4 kernels
     * take no rounds argument), and a non-NULL backend slot.
     *
     * A padded decrypt is NOT excluded any more.  It used to be, on the theory
     * that final() must see the last plaintext block to verify the padding.
     * But `hold` already delays by exactly one block (stream_one_block() emits
     * the previous block and stores the current one), so update() only has to
     * keep that one-block delay intact -- the bulk kernel can run over every
     * block except the last, and the scalar loop below then processes the final
     * block, which leaves `hold` in exactly the state final() expects.
     *
     * Excluding it made the common `aead_cbc_decrypt()` path 30x slower than
     * the same work with AEAD_FLAG_NO_PADDING (measured 3.60 vs 0.121 cpb at
     * 64 KiB): the bulk kernel was reachable only by callers who opted out of
     * padding.
     */
    if (entry_buflen == 0u && blocks != 0u
        && s->mode == (uint8_t)AEAD_MODE_CBC
        && h->cipher != (uint8_t)AEAD_CIPHER_SM4) {
        const aead_backend_ops *ops = aead_ops_for((aead_backend)h->backend);
        size_t nbytes = blocks * AEAD_BLOCK_BYTES;
        int encrypting = (s->dir == (uint8_t)AEAD_ENCRYPT);
        /*
         * Padded decrypt delays output by one block: stream_one_block() emits
         * `hold` (the previous plaintext block) and stores the current one, so
         * after processing N blocks `hold` contains block N and blocks 0..N-1
         * have been emitted.  The bulk kernel knows nothing about `hold`, so
         * the scalar loop must be given at least TWO blocks afterwards: the
         * first fills `hold` with a real block, the second emits it.
         */
        int hold_last = (!encrypting
                         && (s->flags & AEAD_FLAG_NO_PADDING) == 0u);

        /*
         * A `hold` block left over from an earlier update() must be emitted
         * BEFORE anything the bulk kernel writes.  Otherwise its plaintext
         * lands after the bulk region's output and the whole stream is
         * permuted -- and stream_bytes_expected() would have promised one block
         * less than this call actually writes.  Emitting it here is safe
         * because this path is only reached with `out != in` (the in-place
         * caller uses stream_block_update_ip()), so the write cannot clobber
         * unread ciphertext.  Once flushed, `have` is 0 and the usual
         * one-block compensation below applies unchanged.
         */
        if (hold_last && s->have != 0u) {
            memcpy(out, s->hold, AEAD_BLOCK_BYTES);
            produced += AEAD_BLOCK_BYTES;
            s->have = 0u;
            aead_secure_zero(s->hold, AEAD_BLOCK_BYTES);
        }

        if (hold_last) {
            nbytes = (blocks < 3u) ? 0u
                                   : (blocks - 2u) * AEAD_BLOCK_BYTES;
        }

        if (nbytes != 0u
            && (encrypting ? (ops->aes_cbc_encrypt != NULL)
                           : (ops->aes_cbc_decrypt != NULL))) {
            uint8_t iv[16];

            memcpy(iv, s->reg, 16u);
            if (encrypting) {
                ops->aes_cbc_encrypt(out + produced, in, nbytes, iv, s->rk,
                                     (unsigned)h->rounds);
            } else {
                ops->aes_cbc_decrypt(out + produced, in, nbytes, iv, s->rk,
                                     (unsigned)h->rounds);
            }
            /* The kernel updates `iv` to the last ciphertext block. */
            memcpy(s->reg, iv, 16u);
            aead_secure_zero(iv, sizeof(iv));
            consumed = nbytes;
            produced += nbytes;
            blocks -= nbytes / AEAD_BLOCK_BYTES;
        }
    }

    for (i = 0u; i < blocks; i++) {
        size_t need = 16u - (size_t)s->buflen;

        memcpy(blk, s->buf, (size_t)s->buflen);
        memcpy(blk + s->buflen, in + consumed, need);
        consumed += need;
        s->buflen = 0u;

        stream_one_block(s, h, blk, obuf, &got);
        if (got != 0u) {
            memcpy(out + produced, obuf, got);
            produced += got;
        }
    }

    if (remainder != 0u) {
        /* When no block was processed the buffered prefix is still valid, so
         * append; otherwise the loop drained the buffer. */
        memcpy(s->buf + (blocks == 0u ? entry_buflen : 0u), in + off,
               remainder);
        s->buflen = (uint8_t)((blocks == 0u ? entry_buflen : 0u) + remainder);
    }

    aead_secure_zero(blk, sizeof(blk));
    aead_secure_zero(obuf, sizeof(obuf));
    return produced;
}

/* ------------------------------------------------------------------ */
/* update() for the keystream modes                                    */
/* ------------------------------------------------------------------ */

static void stream_keystream_update(aead_stream_layout *s, const aead_hdr *h,
                                    const uint8_t *in, size_t len, uint8_t *out)
{
    size_t i;
    unsigned pos = (unsigned)s->pos;
    uint8_t tmp[16];

    if (s->mode == (uint8_t)AEAD_MODE_CTR) {
        const aead_backend_ops *ops = aead_ops_for((aead_backend)h->backend);
        size_t off = 0u;
        int is_sm4 = (h->cipher == (uint8_t)AEAD_CIPHER_SM4);

        /*
         * Finish a carried-over partial block first.  A call that enters with
         * pos != 0 still has the rest of the current keystream block in `ks`;
         * consuming those bytes (at most 15) drives pos back to 0 and leaves
         * `reg` already pointing at the next block, which is exactly the
         * precondition the bulk kernel below needs.  Doing this first is what
         * lets a first fragment that ends mid-block still reach the vectorised
         * kernel for the bulk of the message instead of forcing the whole call
         * through the per-byte loop.
         */
        if (pos != 0u) {
            size_t prefix = 16u - (size_t)pos;

            if (prefix > len) {
                prefix = len;
            }
            for (i = 0u; i < prefix; i++) {
                out[i] = (uint8_t)(in[i] ^ s->ks[pos]);
                pos = (pos + 1u) & 15u;
            }
            off = prefix;
        }

        /*
         * Bulk CTR.  The backend kernel is several times faster than the
         * per-byte loop below (measured: 0.25 vs 3.6 cpb), and before this
         * existed ops->aes_ctr had no callers at all, so the vectorised CTR
         * kernels were dead code.
         *
         * Both ciphers are handled: AES through ops->aes_ctr, SM4 through
         * ops->sm4_ctr.  SM4 used to be excluded here, which left its GFNI
         * bulk kernel unreachable from the public API and forced the per-byte
         * loop (measured 1.34x SLOWER than OpenSSL instead of ~0.2x faster).
         *
         * Reachable whenever the keystream position is block-aligned, which
         * after the prefix above means any call with at least one whole block
         * left.  The low-32-bits-only counter variant is skipped because the
         * bulk kernel increments all 128 bits, which differs once the low 32
         * bits wrap.
         */
        if (pos == 0u && (len - off) >= 16u
            && (s->flags & AEAD_FLAG_CTR_LOW32) == 0u
            && (is_sm4 ? (ops->sm4_ctr != NULL)
                       : (ops->aes_ctr != NULL))) {
            size_t blocks = (len - off) / 16u;
            size_t nbytes = blocks * 16u;
            uint8_t ctr[16];
            uint64_t add = (uint64_t)blocks;

            memcpy(ctr, s->reg, 16u);
            /*
             * Only whole blocks are handed to the kernel: the trailing partial
             * block is left to the byte loop below so `pos`/`ks` stay valid and
             * the next fragment continues inside the SAME keystream block.  (A
             * kernel call that consumed the partial tail would advance the
             * counter past bytes still needed for the next fragment, which is
             * why this mirrors the AES path exactly.)
             */
            if (is_sm4) {
                ops->sm4_ctr(out + off, in + off, nbytes, ctr, s->rk);
            } else {
                ops->aes_ctr(out + off, in + off, nbytes, ctr, s->rk,
                             (unsigned)h->rounds);
            }
            /*
             * The kernel advances `ctr` (full 128-bit big-endian increment,
             * matching stream_ctr_inc with low32 == 0).  Store the advanced
             * value so a later fragment continues where this one stopped, and
             * set `wrapped` if the batch crossed 2^128.
             */
            {
                uint64_t hi = aead_load_be64(s->reg);
                uint64_t lo = aead_load_be64(s->reg + 8);

                lo += add;
                if (lo < add) {
                    hi += 1u;
                    if (hi == 0u) {
                        s->wrapped = 1u;
                    }
                }
            }
            memcpy(s->reg, ctr, 16u);
            aead_secure_zero(ctr, sizeof(ctr));
            off += nbytes;
        }

        for (i = off; i < len; i++) {
            if (pos == 0u) {
                stream_encrypt_block(h, s->rk, s->ks, s->reg);
                if (stream_ctr_inc(s->reg,
                                   (s->flags & AEAD_FLAG_CTR_LOW32) != 0u)) {
                    s->wrapped = 1u;
                }
            }
            out[i] = (uint8_t)(in[i] ^ s->ks[pos]);
            pos = (pos + 1u) & 15u;
        }
    } else if (s->mode == (uint8_t)AEAD_MODE_OFB) {
        for (i = 0u; i < len; i++) {
            if (pos == 0u) {
                stream_encrypt_block(h, s->rk, tmp, s->reg);
                memcpy(s->reg, tmp, 16u);
            }
            out[i] = (uint8_t)(in[i] ^ s->reg[pos]);
            pos = (pos + 1u) & 15u;
        }
    } else { /* CFB128 */
        for (i = 0u; i < len; i++) {
            uint8_t src = in[i];
            uint8_t c;

            if (pos == 0u) {
                stream_encrypt_block(h, s->rk, tmp, s->reg);
                memcpy(s->reg, tmp, 16u);
            }
            c = (uint8_t)(src ^ s->reg[pos]);
            out[i] = c;
            /* Feedback is the ciphertext byte, whichever direction we run.
             * `src` is captured first so in-place CFB decrypt still feeds back
             * the ORIGINAL ciphertext byte rather than the plaintext just
             * written over it. */
            s->reg[pos] = (s->dir == (uint8_t)AEAD_ENCRYPT) ? c : src;
            pos = (pos + 1u) & 15u;
        }
    }

    aead_secure_zero(tmp, sizeof(tmp));
    s->pos = (uint8_t)pos;
}

/* ------------------------------------------------------------------ */
/* Initialisation                                                      */
/* ------------------------------------------------------------------ */

static int stream_mode_supported(aead_mode mode)
{
    return mode == AEAD_MODE_ECB || mode == AEAD_MODE_CBC ||
           mode == AEAD_MODE_CFB128 || mode == AEAD_MODE_OFB ||
           mode == AEAD_MODE_CTR;
}

static int stream_mode_is_block(aead_mode mode)
{
    return mode == AEAD_MODE_ECB || mode == AEAD_MODE_CBC;
}

aead_status aead_stream_init(aead_stream_ctx *ctx, const aead_key *key,
                             aead_mode mode, aead_dir dir,
                             const uint8_t *iv, size_t iv_len, uint32_t flags)
{
    aead_stream_layout *s;
    const aead_hdr *kh;
    const aead_backend_ops *ops;
    aead_cipher cipher;
    aead_backend backend;
    unsigned rounds;

    if (ctx == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    aead_secure_zero(ctx, sizeof(*ctx));

    if (!stream_mode_supported(mode)) {
        return AEAD_ERR_NOT_SUPPORTED;
    }
    if (dir != AEAD_ENCRYPT && dir != AEAD_DECRYPT) {
        return AEAD_ERR_INVALID_ARG;
    }
    if ((flags & ~(AEAD_FLAG_NO_PADDING | AEAD_FLAG_CTR_LOW32)) != 0u) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (mode != AEAD_MODE_CTR && (flags & AEAD_FLAG_CTR_LOW32) != 0u) {
        /* The bit only means something for CTR; silently ignoring it would
         * hide a caller bug the same way a silently ignored IV would. */
        return AEAD_ERR_INVALID_ARG;
    }

    if (!aead_hdr_valid(key, AEAD_CTX_KIND_KEY)) {
        return AEAD_ERR_STATE;
    }
    kh = (const aead_hdr *)(const void *)key->opaque;
    cipher = (aead_cipher)kh->cipher;
    if (cipher != AEAD_CIPHER_AES_128 && cipher != AEAD_CIPHER_AES_192 &&
        cipher != AEAD_CIPHER_AES_256 && cipher != AEAD_CIPHER_SM4) {
        /* ChaCha20 is a 64-byte-block stream cipher, not a block mode. */
        return AEAD_ERR_NOT_SUPPORTED;
    }
    backend = (aead_backend)kh->backend;
    if (!aead_backend_has_table(backend)) {
        return AEAD_ERR_BACKEND_UNAVAILABLE;
    }
    ops = aead_ops_for(backend);
    if (cipher == AEAD_CIPHER_SM4) {
        if (ops->sm4_encrypt_block == NULL || ops->sm4_decrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
    } else if (ops->aes_encrypt_block == NULL ||
               ops->aes_decrypt_block == NULL) {
        return AEAD_ERR_BACKEND_UNAVAILABLE;
    }
    rounds = (unsigned)kh->rounds;

    if (mode == AEAD_MODE_ECB) {
        if (iv != NULL || iv_len != 0u) {
            return AEAD_ERR_INVALID_ARG;
        }
    } else {
        if (iv_len != 16u) {
            return AEAD_ERR_NONCE_LEN;
        }
        if (iv == NULL) {
            return AEAD_ERR_NULL_PTR;
        }
    }

    aead_hdr_init(ctx, AEAD_CTX_KIND_STREAM, cipher, backend,
                  (uint8_t)rounds, kh->key_len, (uint8_t)(flags & 0xFFu));

    s = stream_of(ctx);
    memcpy(s->rk, (const uint8_t *)key->opaque + AEAD_KEY_OFF_RK,
           AEAD_AES_RK_BYTES);
    if (iv != NULL) {
        memcpy(s->reg, iv, 16u);
    }
    s->flags = flags;
    s->mode = (uint8_t)mode;
    s->dir = (uint8_t)dir;
    return AEAD_OK;
}

aead_status aead_stream_init_encrypt(aead_stream_ctx *ctx,
                                     const aead_key *key, aead_mode mode,
                                     const uint8_t *iv, size_t iv_len,
                                     uint32_t flags)
{
    return aead_stream_init(ctx, key, mode, AEAD_ENCRYPT, iv, iv_len, flags);
}

aead_status aead_stream_init_decrypt(aead_stream_ctx *ctx,
                                     const aead_key *key, aead_mode mode,
                                     const uint8_t *iv, size_t iv_len,
                                     uint32_t flags)
{
    return aead_stream_init(ctx, key, mode, AEAD_DECRYPT, iv, iv_len, flags);
}

/* ------------------------------------------------------------------ */
/* update()                                                            */
/* ------------------------------------------------------------------ */

aead_status aead_stream_update(aead_stream_ctx *ctx,
                               const uint8_t *in, size_t len,
                               uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_stream_layout *s;
    aead_hdr *h;

    if (out_len != NULL) {
        *out_len = 0u;
    }
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_STREAM)) {
        return AEAD_ERR_STATE;
    }
    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (len != 0u && (in == NULL || out == NULL)) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out_cap < len) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }

    s = stream_of(ctx);
    h = stream_hdr(ctx);
    if (s->failed != 0u || h->state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }
    if (len == 0u) {
        /* Invariant I7: a pure no-op that does not advance the phase. */
        return AEAD_OK;
    }
    /*
     * Partial overlap is rejected; exact equality (in == out) is supported.
     * For a block mode the write can extend past this call's own `len` (a
     * fragment that completes a carried-over block), so the overlap test uses
     * the actual output extent rather than `len`.
     *
     * Exact aliasing is only safe when NO residual is pending: then every
     * completed block starts at the same offset in `in` and `out`, so writing
     * block i over its own input block is fine (each block is copied to a local
     * first).  If a residual is pending, the first completed block starts
     * `buflen` bytes BEFORE `in`, so its output belongs before `out`; writing it
     * at `out` shifts the whole result and clobbers unread input.  That is a
     * partial overlap in disguise, so it is rejected rather than silently
     * corrupting the message.
     *
     * Note this is keyed on the residual, not on the output extent: a padded
     * in-place decrypt of whole blocks legitimately emits one block less than
     * `len` (the last block is held for padding verification) and must still be
     * allowed.
     */
    if (stream_mode_is_block((aead_mode)s->mode)) {
        size_t avail = stream_blocks_available(s, len);
        size_t out_extent = stream_bytes_expected(s, avail);

        if (in == out) {
            /* A pending residual plus at least one completed block means the
             * write starts before `out`; nothing is written when avail == 0, so
             * that case stays allowed. */
            if (s->buflen != 0u && avail != 0u) {
                return AEAD_ERR_OVERLAP;
            }
        } else if (aead_ranges_overlap(in, len, out, out_extent) != 0) {
            return AEAD_ERR_OVERLAP;
        }
    } else if (in != out && aead_ranges_overlap(in, len, out, len) != 0) {
        return AEAD_ERR_OVERLAP;
    }
    if (s->total > (~(uint64_t)0) - (uint64_t)len) {
        return AEAD_ERR_LENGTH_LIMIT;
    }

    if (s->mode == (uint8_t)AEAD_MODE_CTR) {
        /* Counter exhaustion is detected before the first byte is written, so
         * `out` stays untouched on this error. */
        if (stream_ctr_remaining_calc(s) < (uint64_t)len) {
            s->failed = 1u;
            return AEAD_ERR_COUNTER_EXHAUSTED;
        }
    }

    if (!stream_mode_is_block((aead_mode)s->mode)) {
        stream_keystream_update(s, h, in, len, out);
        *out_len = len;
    } else {
        size_t blocks = stream_blocks_available(s, len);
        size_t required = stream_bytes_expected(s, blocks);

        if (blocks > ((~(size_t)0) / AEAD_BLOCK_BYTES)) {
            return AEAD_ERR_LENGTH_LIMIT;
        }
        if (out_cap < required) {
            /* Nothing consumed and nothing written: the caller may retry with
             * a larger buffer (see the CAPACITY RULE above). */
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        if (in == out) {
            *out_len = stream_block_update_ip(s, h, in, len, blocks, out);
        } else {
            *out_len = stream_block_update(s, h, in, len, blocks, out);
        }
    }

    s->total += (uint64_t)len;
    h->state = (uint8_t)AEAD_STATE_DATA;
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* final()                                                             */
/* ------------------------------------------------------------------ */

aead_status aead_stream_final(aead_stream_ctx *ctx,
                              uint8_t *out, size_t out_cap, size_t *out_len)
{
    aead_stream_layout *s;
    aead_hdr *h;

    if (out_len != NULL) {
        *out_len = 0u;
    }
    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_STREAM)) {
        return AEAD_ERR_STATE;
    }
    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && out_cap != 0u) {
        return AEAD_ERR_NULL_PTR;
    }

    s = stream_of(ctx);
    h = stream_hdr(ctx);
    if (s->failed != 0u || h->state == (uint8_t)AEAD_STATE_FINAL) {
        return AEAD_ERR_STATE;
    }

    if (!stream_mode_is_block((aead_mode)s->mode)) {
        /* CFB/OFB/CTR have no residual input: every byte was emitted by
         * update().  `pos` is only the keystream offset. */
        h->state = (uint8_t)AEAD_STATE_FINAL;
        return AEAD_OK;
    }

    if ((s->flags & AEAD_FLAG_NO_PADDING) != 0u) {
        if (s->buflen != 0u) {
            return AEAD_ERR_INCOMPLETE_BLOCK;
        }
        h->state = (uint8_t)AEAD_STATE_FINAL;
        return AEAD_OK;
    }

    if (s->dir == (uint8_t)AEAD_ENCRYPT) {
        size_t pad = aead_pkcs7_pad_len((size_t)s->buflen);
        uint8_t block[16];
        uint8_t tmp[16];
        size_t got = 0u;

        if (out_cap < 16u) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        memcpy(block, s->buf, (size_t)s->buflen);
        memset(block + s->buflen, (int)pad, pad);
        stream_one_block(s, h, block, tmp, &got);
        memcpy(out, tmp, 16u);
        *out_len = 16u;
        s->buflen = 0u;
        aead_secure_zero(block, sizeof(block));
        aead_secure_zero(tmp, sizeof(tmp));
        h->state = (uint8_t)AEAD_STATE_FINAL;
        return AEAD_OK;
    }

    /* Padded decrypt: the last whole block is still in `hold`. */
    {
        unsigned pad = 0u;
        uint8_t block[16];

        if (s->buflen != 0u || s->have == 0u) {
            /* Not a whole number of blocks, or nothing fed at all: there is
             * no PKCS#7 structure to verify.  Same code as a bad pad, so no
             * padding oracle can be built out of the distinction. */
            aead_secure_zero(out, out_cap);
            aead_secure_zero(ctx, sizeof(*ctx));
            return AEAD_ERR_AUTH_FAILED;
        }
        memcpy(block, s->hold, 16u);
        if (stream_pad_ok(block, 16u, &pad) == 0) {
            aead_secure_zero(block, sizeof(block));
            aead_secure_zero(out, out_cap);
            aead_secure_zero(ctx, sizeof(*ctx));
            return AEAD_ERR_AUTH_FAILED;
        }
        if (out_cap < (size_t)(16u - pad)) {
            aead_secure_zero(block, sizeof(block));
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        memcpy(out, block, (size_t)(16u - pad));
        *out_len = (size_t)(16u - pad);
        aead_secure_zero(block, sizeof(block));
        s->have = 0u;
        h->state = (uint8_t)AEAD_STATE_FINAL;
        return AEAD_OK;
    }
}

/* ------------------------------------------------------------------ */
/* Clear and introspection                                             */
/* ------------------------------------------------------------------ */

void aead_stream_clear(aead_stream_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

aead_mode aead_stream_mode(const aead_stream_ctx *ctx)
{
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_STREAM)) {
        return AEAD_MODE_NONE;
    }
    return (aead_mode)stream_of_c(ctx)->mode;
}

uint64_t aead_ctr_remaining(const aead_stream_ctx *ctx)
{
    const aead_stream_layout *s;

    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_STREAM)) {
        return 0u;
    }
    s = stream_of_c(ctx);
    if (s->mode != (uint8_t)AEAD_MODE_CTR) {
        return AEAD_CTR_REMAINING_UNLIMITED;
    }
    if (s->failed != 0u) {
        return 0u;
    }
    return stream_ctr_remaining_calc(s);
}
