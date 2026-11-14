/*
 * aead_chacha20.c -- stateful ChaCha20 / XChaCha20 stream and HChaCha20.
 *
 * STATE MODEL
 * -----------
 * The context keeps the 16-word ChaCha state (constants, key words, counter,
 * nonce), the current 64-byte keystream block, a byte position inside it and
 * the counter of the NEXT block to generate.  Every call continues exactly
 * where the previous one stopped, which is what makes any fragmentation of the
 * input produce the same bytes as a single call.
 *
 *   keystream() writes the raw keystream and advances the same counter/position
 *   state that update() uses, so the two may be interleaved.
 *
 *   update() XORs that keystream into the input.  `in == out` is supported;
 *   partial overlap is rejected before the first write.
 *
 * The key and nonce are never kept as separate fields: the 16-word state holds
 * the key words (4..11) and the nonce words (13..15 or 14..15), and the block
 * generator re-serialises them on each 64-byte boundary.  There is no separate
 * copy to keep in sync.
 *
 * COUNTER DOMAIN
 * --------------
 * The 8-byte nonce form uses a 64-bit counter; the 12/24-byte forms use a
 * 32-bit counter (RFC 8439).  The next-block counter is kept as a uint64_t so
 * the 32-bit form can represent the exclusive end value 2^32 exactly instead of
 * wrapping to 0.  Exhaustion is reported before the first byte of a call is
 * written, never wrapped.
 *
 * CONTEXT LAYOUT (192 bytes; from aead_chacha20.h)
 *   0   16  header
 *   16  64  state[16] u32 (key/nonce words; state[12..13] is a mirror)
 *   80  64  current keystream block
 *   144  8  initial counter
 *   152  8  next-block counter (uint64_t; may be 2^32 for the IETF forms)
 *   160 24  reserved
 *   184  4  byte position inside the current block
 *   188  4  flags (nonce form, "block loaded")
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

#define AEAD_CHACHA_F_NONCE_MASK 0x03u
#define AEAD_CHACHA_N8           0u
#define AEAD_CHACHA_N12          1u
#define AEAD_CHACHA_N24          2u
#define AEAD_CHACHA_F_LOADED     0x100u

typedef struct aead_chacha_layout {
    uint8_t  hdr[AEAD_HDR_BYTES];   /*   0 */
    uint32_t state[16];             /*  16 */
    uint8_t  ks[64];                /*  80 */
    uint8_t  init_ctr[8];           /* 144 */
    uint8_t  next_ctr[8];           /* 152 */
    uint8_t  reserved[24];          /* 160 */
    uint32_t pos;                   /* 184 */
    uint32_t flags;                 /* 188 */
} aead_chacha_layout;

AEAD_STATIC_ASSERT(sizeof(aead_chacha_layout) == AEAD_CHACHA20_CTX_BYTES,
                   chacha_layout_is_ctx_size);
AEAD_STATIC_ASSERT(offsetof(aead_chacha_layout, ks) == 80u, chacha_ks_off);
AEAD_STATIC_ASSERT(offsetof(aead_chacha_layout, init_ctr) == 144u,
                   chacha_ctr_off);
AEAD_STATIC_ASSERT(offsetof(aead_chacha_layout, next_ctr) == 152u,
                   chacha_next_ctr_off);
AEAD_STATIC_ASSERT(offsetof(aead_chacha_layout, pos) == 184u, chacha_pos_off);
AEAD_STATIC_ASSERT(offsetof(aead_chacha_layout, flags) == 188u,
                   chacha_flags_off);

static aead_chacha_layout *chacha_of(aead_chacha20_ctx *ctx)
{
    return (aead_chacha_layout *)(void *)ctx->opaque;
}

static const aead_chacha_layout *chacha_of_c(const aead_chacha20_ctx *ctx)
{
    return (const aead_chacha_layout *)(const void *)ctx->opaque;
}

static unsigned chacha_form(const aead_chacha_layout *s)
{
    return (unsigned)(s->flags & AEAD_CHACHA_F_NONCE_MASK);
}

/* ------------------------------------------------------------------ */
/* State construction                                                  */
/* ------------------------------------------------------------------ */

static void chacha_state_init(uint32_t st[16], const uint8_t key[32])
{
    unsigned i;

    st[0] = 0x61707865u;
    st[1] = 0x3320646eu;
    st[2] = 0x79622d32u;
    st[3] = 0x6b206574u;
    for (i = 0u; i < 8u; i++) {
        st[4u + i] = aead_load_le32(key + 4u * i);
    }
    for (i = 12u; i < 16u; i++) {
        st[i] = 0u;
    }
}

/* Serialise the key words back out (the block generator needs bytes). */
static void chacha_key_of_state(uint8_t key[32], const uint32_t st[16])
{
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        aead_store_le32(key + 4u * i, st[4u + i]);
    }
}

/* Counter of the next block to generate. */
static uint64_t chacha_next_counter(const aead_chacha_layout *s)
{
    return aead_load_le64(s->next_ctr);
}

static void chacha_set_next_counter(aead_chacha_layout *s, uint64_t v)
{
    aead_store_le64(s->next_ctr, v);
    /* Keep the mirror in the state block in sync so a debugger dump of the
     * 16-word state shows the value actually used.  The 32-bit forms may hold
     * 2^32 here, which truncates to 0 in the mirror; the real value lives in
     * next_ctr and is what the domain logic reads. */
    s->state[12] = (uint32_t)(v & 0xffffffffu);
    s->state[13] = (uint32_t)(v >> 32);
}

/* Generate the next 64-byte block into s->ks and advance the counter. */
static void chacha_next_block(aead_chacha_layout *s)
{
    uint8_t key[32];
    uint8_t nonce[12];
    uint64_t ctr = chacha_next_counter(s);

    chacha_key_of_state(key, s->state);
    if (chacha_form(s) == AEAD_CHACHA_N8) {
        uint8_t nonce8[8];

        aead_store_le32(nonce8 + 0u, s->state[14]);
        aead_store_le32(nonce8 + 4u, s->state[15]);
        aead_chacha20_block_djb(s->ks, key, nonce8, ctr);
    } else {
        aead_store_le32(nonce + 0u, s->state[13]);
        aead_store_le32(nonce + 4u, s->state[14]);
        aead_store_le32(nonce + 8u, s->state[15]);
        aead_chacha20_block_ietf(s->ks, key, nonce, (uint32_t)ctr);
    }
    chacha_set_next_counter(s, ctr + 1u);
    s->pos = 0u;
    s->flags |= AEAD_CHACHA_F_LOADED;

    aead_secure_zero(key, sizeof(key));
    aead_secure_zero(nonce, sizeof(nonce));
}

/* ------------------------------------------------------------------ */
/* Init                                                                */
/* ------------------------------------------------------------------ */

aead_status aead_chacha20_init(aead_chacha20_ctx *ctx, const uint8_t *key,
                               const uint8_t *nonce, size_t nonce_len,
                               uint64_t counter)
{
    aead_chacha_layout *s;
    uint8_t subkey[32];
    uint8_t keybuf[32];

    if (ctx == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    /* From here on every failure leaves a zeroised context. */
    aead_secure_zero(ctx, sizeof(*ctx));

    if (nonce == NULL) {
        /* Every ChaCha20 layout needs a nonce, so nonce_len == 0 is refused
         * rather than treated as "no nonce". */
        return AEAD_ERR_NONCE_LEN;
    }
    if (nonce_len != AEAD_CHACHA20_NONCE_DJB &&
        nonce_len != AEAD_CHACHA20_NONCE_IETF &&
        nonce_len != AEAD_CHACHA20_NONCE_X) {
        return AEAD_ERR_NONCE_LEN;
    }
    if (nonce_len != AEAD_CHACHA20_NONCE_DJB && counter > 0xffffffffu) {
        return AEAD_ERR_COUNTER_EXHAUSTED;
    }

    s = chacha_of(ctx);
    memcpy(keybuf, key, 32u);

    if (nonce_len == AEAD_CHACHA20_NONCE_X) {
        /* 24-byte form: HChaCha20 subkey from the first 16 nonce bytes, then
         * the IETF layout with four zero bytes prefixed to the last 8 bytes
         * (aead_chacha20.h). */
        aead_hchacha20_core(subkey, keybuf, nonce);
        chacha_state_init(s->state, subkey);
        s->flags = AEAD_CHACHA_N24;
        s->state[13] = 0u;
        s->state[14] = aead_load_le32(nonce + 16u);
        s->state[15] = aead_load_le32(nonce + 20u);
    } else if (nonce_len == AEAD_CHACHA20_NONCE_IETF) {
        chacha_state_init(s->state, keybuf);
        s->flags = AEAD_CHACHA_N12;
        s->state[13] = aead_load_le32(nonce + 0u);
        s->state[14] = aead_load_le32(nonce + 4u);
        s->state[15] = aead_load_le32(nonce + 8u);
    } else {
        chacha_state_init(s->state, keybuf);
        s->flags = AEAD_CHACHA_N8;
        s->state[14] = aead_load_le32(nonce + 0u);
        s->state[15] = aead_load_le32(nonce + 4u);
    }

    aead_store_le64(s->init_ctr, counter);
    chacha_set_next_counter(s, counter);
    s->pos = 0u;
    /* The first block is generated lazily, so a context that is never used
     * costs no work. */

    aead_hdr_init(ctx, AEAD_CTX_KIND_CHACHA20, AEAD_CIPHER_CHACHA20,
                  AEAD_BACKEND_SOFT, 0u, 32u, 0u);
    aead_secure_zero(subkey, sizeof(subkey));
    aead_secure_zero(keybuf, sizeof(keybuf));
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Domain queries                                                      */
/* ------------------------------------------------------------------ */

/*
 * Bytes of keystream still available.  next_ctr is the counter of the next
 * block to generate and `pos` bytes of the previous block are already used, so
 *
 *   remaining = (limit - next_ctr) * 64 + (loaded ? 64 - pos : 0)
 *
 * with limit = 2^32 for the IETF/XChaCha forms and 2^64 for the 8-byte form
 * (saturated, because the true value does not fit in uint64_t).
 */
static uint64_t chacha_remaining_of(const aead_chacha_layout *s)
{
    uint64_t ctr = chacha_next_counter(s);
    uint64_t blocks;
    uint64_t pos_rem = 0u;

    if ((s->flags & AEAD_CHACHA_F_LOADED) != 0u) {
        pos_rem = 64u - (uint64_t)s->pos;
    }
    if (chacha_form(s) == AEAD_CHACHA_N8) {
        if (ctr != 0u && ctr > (~(uint64_t)0) / 64u) {
            return ~(uint64_t)0;
        }
        blocks = ~(uint64_t)0 - ctr;
        if (blocks > ((~(uint64_t)0) / 64u)) {
            return ~(uint64_t)0;
        }
        return blocks * 64u + pos_rem;
    }
    if (ctr >= 0x100000000ull) {
        return pos_rem;          /* only the tail of the last block is left */
    }
    blocks = 0x100000000ull - ctr;
    return blocks * 64u + pos_rem;
}

uint64_t aead_chacha20_remaining(const aead_chacha20_ctx *ctx)
{
    const aead_chacha_layout *s;

    if (ctx == NULL || !aead_hdr_valid(ctx, AEAD_CTX_KIND_CHACHA20)) {
        return 0u;
    }
    s = chacha_of_c(ctx);
    return chacha_remaining_of(s);
}

uint64_t aead_chacha20_consumed(const aead_chacha20_ctx *ctx)
{
    const aead_chacha_layout *s;
    uint64_t base;
    uint64_t ctr;
    uint64_t blocks;

    if (ctx == NULL || !aead_hdr_valid(ctx, AEAD_CTX_KIND_CHACHA20)) {
        return 0u;
    }
    s = chacha_of_c(ctx);
    base = aead_load_le64(s->init_ctr);
    ctr = chacha_next_counter(s);
    if (ctr < base) {
        return 0u;               /* cannot happen; the counter never wraps */
    }
    blocks = ctr - base;
    if ((s->flags & AEAD_CHACHA_F_LOADED) != 0u) {
        /* next_ctr already points past the loaded block. */
        if (blocks == 0u) {
            return 0u;
        }
        blocks -= 1u;
        if (blocks > ((~(uint64_t)0) - (uint64_t)s->pos) / 64u) {
            return ~(uint64_t)0;
        }
        return blocks * 64u + (uint64_t)s->pos;
    }
    if (blocks > (~(uint64_t)0) / 64u) {
        return ~(uint64_t)0;
    }
    return blocks * 64u;
}

/* ------------------------------------------------------------------ */
/* Keystream / XOR                                                     */
/* ------------------------------------------------------------------ */

/* Emit `len` raw keystream bytes, advancing the state. */
static void chacha_emit_keystream(aead_chacha_layout *s, uint8_t *out,
                                  size_t len)
{
    size_t off = 0u;

    while (off < len) {
        size_t n;

        if ((s->flags & AEAD_CHACHA_F_LOADED) == 0u || s->pos == 64u) {
            chacha_next_block(s);
        }
        n = 64u - (size_t)s->pos;
        if (n > len - off) {
            n = len - off;
        }
        memcpy(out + off, s->ks + s->pos, n);
        s->pos += (uint32_t)n;
        off += n;
    }
}

static aead_status chacha_prepare(aead_chacha20_ctx *ctx, size_t len,
                                  const uint8_t *in, uint8_t *out,
                                  size_t out_cap,
                                  aead_chacha_layout **out_s)
{
    aead_chacha_layout *s;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_CHACHA20)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = chacha_of(ctx);
    if (aead_backend_is_poison((aead_backend)AEAD_HDR_OF(ctx)->backend)) {
        aead_backend_note_use((aead_backend)AEAD_HDR_OF(ctx)->backend);
        return AEAD_ERR_INTERNAL;
    }
    if (len != 0u) {
        if (in == NULL || out == NULL) {
            return AEAD_ERR_NULL_PTR;
        }
        if (out_cap < len) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        if (in != out && aead_ranges_overlap(in, len, out, len)) {
            return AEAD_ERR_OVERLAP;
        }
        /* Exhaustion is detected before the first byte is written. */
        if ((uint64_t)len > chacha_remaining_of(s)) {
            return AEAD_ERR_COUNTER_EXHAUSTED;
        }
    }
    *out_s = s;
    return AEAD_OK;
}

aead_status aead_chacha20_keystream(aead_chacha20_ctx *ctx, uint8_t *out,
                                    size_t len, size_t out_cap)
{
    aead_chacha_layout *s;
    aead_status st;

    st = chacha_prepare(ctx, len, out, out, out_cap, &s);
    if (st != AEAD_OK) {
        return st;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    chacha_emit_keystream(s, out, len);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
    return AEAD_OK;
}

aead_status aead_chacha20_update(aead_chacha20_ctx *ctx, const uint8_t *in,
                                 size_t len, uint8_t *out, size_t out_cap)
{
    aead_chacha_layout *s;
    aead_status st;
    size_t off = 0u;

    st = chacha_prepare(ctx, len, in, out, out_cap, &s);
    if (st != AEAD_OK) {
        return st;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    while (off < len) {
        size_t n;
        size_t i;

        if ((s->flags & AEAD_CHACHA_F_LOADED) == 0u || s->pos == 64u) {
            chacha_next_block(s);
        }
        n = 64u - (size_t)s->pos;
        if (n > len - off) {
            n = len - off;
        }
        for (i = 0u; i < n; i++) {
            out[off + i] = (uint8_t)(in[off + i] ^ s->ks[s->pos + i]);
        }
        s->pos += (uint32_t)n;
        off += n;
    }
    aead_backend_note_use(AEAD_BACKEND_SOFT);
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Clear                                                               */
/* ------------------------------------------------------------------ */

void aead_chacha20_clear(aead_chacha20_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

/* ------------------------------------------------------------------ */
/* HChaCha20                                                           */
/* ------------------------------------------------------------------ */

aead_status aead_hchacha20(const uint8_t *key, const uint8_t *nonce16,
                           uint8_t *subkey)
{
    if (key == NULL || nonce16 == NULL || subkey == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    /* aead_chacha20.h: `subkey` must not overlap `key` or `nonce16`. */
    if (aead_ranges_overlap(subkey, 32u, key, 32u) ||
        aead_ranges_overlap(subkey, 32u, nonce16, 16u)) {
        return AEAD_ERR_OVERLAP;
    }
    aead_hchacha20_core(subkey, key, nonce16);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
    return AEAD_OK;
}
