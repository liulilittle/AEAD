/*
 * aead_poly1305.c -- stateful Poly1305 (RFC 8439 section 2.5).
 *
 * The context keeps r (already clamped), the running accumulator h, the pad s,
 * and a partial 16-byte block, so any number of update() calls before final()
 * is equivalent to one call over the concatenation.
 *
 * FINALISATION
 * ------------
 * final() writes the tag and latches the finalised state; every later update()
 * or final() returns AEAD_ERR_STATE.  aead_poly1305.h says the context is NOT
 * wiped by final() ("so the caller can compare the tag and then call clear()"),
 * so the arithmetic state survives final() and clear() is what erases it.  The
 * one-time key material is still not retained: only the clamped r, h and s that
 * the tag computation needs are kept.
 *
 * VERIFY
 * ------
 * aead_poly1305_verify() is a one-shot over a fresh context and compares with
 * aead_ct_memcmp(), which has memcmp polarity (0 == equal) and a running time
 * that depends only on the length.
 *
 * CONTEXT LAYOUT (192 bytes; from aead_poly1305.h)
 *   0   16  header
 *   16  24  r, radix 2^26 (5 x u32 + pad)
 *   40  24  h, radix 2^26 (5 x u32 + pad)
 *   64  16  pad s (4 x u32)
 *   80  16  partial block buffer
 *   96   8  buffered length (u32) + finalised flag (u32)
 *  104  88  reserved (the AVX2 44/44/42 representation lives here once an
 *           accelerated backend needs it; the portable path never does)
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"
#include "../core/aead_api_internal.h"

#if defined(AEAD_ARCH_X86_64)
/*
 * The 8-lane AVX-512 IFMA Poly1305 kernel (src/x86/poly1305_ifma.c).  It is an
 * incremental absorb over whole 8-block groups, which no aead_backend_ops slot
 * can express (the `poly1305` slot is one-shot), so it is not reachable through
 * the backend tables; the streaming path calls it directly.  aead_ccp.c reaches
 * it the same way.  Both symbols are ordinary baseline-callable functions --
 * the ISA contract lives on the kernel body, not on this declaration.
 *
 * aead_poly1305_ifma_ok() MUST be consulted before aead_poly1305_absorb_ifma():
 * the backend tables that could reach the kernel are gated on AVX512F/VL/BW but
 * not on IFMA, so a CPU without VPMADD52 must never execute it.
 */
int aead_poly1305_ifma_ok(void);
void aead_poly1305_absorb_ifma(uint32_t h[5], const uint32_t r[5],
                               const uint8_t *msg, size_t ngroups);
#endif

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Layout                                                              */
/* ------------------------------------------------------------------ */

#define AEAD_P1305_MASK26 ((uint32_t)0x3ffffffu)
#define AEAD_P1305_F_FINAL 0x00000001u

typedef struct aead_p1305_layout {
    uint8_t  hdr[AEAD_HDR_BYTES];   /*   0 */
    uint32_t r[5];                  /*  16 */
    uint32_t h[5];                  /*  36 */
    uint32_t pad[4];                /*  56 */
    uint8_t  buf[16];               /*  72 */
    uint32_t buflen;                /*  88 */
    uint32_t flags;                 /*  92 */
    uint8_t  reserved[96];          /*  96 */
} aead_p1305_layout;

AEAD_STATIC_ASSERT(sizeof(aead_p1305_layout) == AEAD_POLY1305_CTX_BYTES,
                   p1305_layout_is_ctx_size);

static aead_p1305_layout *p1305_of(aead_poly1305_ctx *ctx)
{
    return (aead_p1305_layout *)(void *)ctx->opaque;
}

/* ------------------------------------------------------------------ */
/* Arithmetic (RFC 8439 section 2.5, radix 2^26)                        */
/* ------------------------------------------------------------------ */

/* Absorb one 16-byte block.  `hibit` is 1 << 24 for a complete block (the
 * 2^128 bit, expressed in the top limb) and 0 for a zero-padded final block
 * whose padding byte has already been placed in `m`. */
static void p1305_block(aead_p1305_layout *s, const uint8_t m[16],
                        uint32_t hibit)
{
    uint32_t r0 = s->r[0];
    uint32_t r1 = s->r[1];
    uint32_t r2 = s->r[2];
    uint32_t r3 = s->r[3];
    uint32_t r4 = s->r[4];
    uint32_t s1 = r1 * 5u;
    uint32_t s2 = r2 * 5u;
    uint32_t s3 = r3 * 5u;
    uint32_t s4 = r4 * 5u;
    uint64_t d0;
    uint64_t d1;
    uint64_t d2;
    uint64_t d3;
    uint64_t d4;
    uint64_t c;

    s->h[0] += (aead_load_le32(m + 0)      ) & AEAD_P1305_MASK26;
    s->h[1] += (aead_load_le32(m + 3) >> 2 ) & AEAD_P1305_MASK26;
    s->h[2] += (aead_load_le32(m + 6) >> 4 ) & AEAD_P1305_MASK26;
    s->h[3] += (aead_load_le32(m + 9) >> 6 ) & AEAD_P1305_MASK26;
    s->h[4] += (aead_load_le32(m + 12) >> 8 ) | hibit;

    d0 = (uint64_t)s->h[0] * r0 + (uint64_t)s->h[1] * s4 +
         (uint64_t)s->h[2] * s3 + (uint64_t)s->h[3] * s2 +
         (uint64_t)s->h[4] * s1;
    d1 = (uint64_t)s->h[0] * r1 + (uint64_t)s->h[1] * r0 +
         (uint64_t)s->h[2] * s4 + (uint64_t)s->h[3] * s3 +
         (uint64_t)s->h[4] * s2;
    d2 = (uint64_t)s->h[0] * r2 + (uint64_t)s->h[1] * r1 +
         (uint64_t)s->h[2] * r0 + (uint64_t)s->h[3] * s4 +
         (uint64_t)s->h[4] * s3;
    d3 = (uint64_t)s->h[0] * r3 + (uint64_t)s->h[1] * r2 +
         (uint64_t)s->h[2] * r1 + (uint64_t)s->h[3] * r0 +
         (uint64_t)s->h[4] * s4;
    d4 = (uint64_t)s->h[0] * r4 + (uint64_t)s->h[1] * r3 +
         (uint64_t)s->h[2] * r2 + (uint64_t)s->h[3] * r1 +
         (uint64_t)s->h[4] * r0;

    c = d0 >> 26; d0 &= AEAD_P1305_MASK26;
    d1 += c;
    c = d1 >> 26; d1 &= AEAD_P1305_MASK26;
    d2 += c;
    c = d2 >> 26; d2 &= AEAD_P1305_MASK26;
    d3 += c;
    c = d3 >> 26; d3 &= AEAD_P1305_MASK26;
    d4 += c;
    c = d4 >> 26; d4 &= AEAD_P1305_MASK26;
    d0 += c * 5u;
    c = d0 >> 26; d0 &= AEAD_P1305_MASK26;
    d1 += c;

    s->h[0] = (uint32_t)d0;
    s->h[1] = (uint32_t)d1;
    s->h[2] = (uint32_t)d2;
    s->h[3] = (uint32_t)d3;
    s->h[4] = (uint32_t)d4;
}

/* Finish: carry, conditionally subtract p, add s, serialise little-endian. */
static void p1305_finish(const aead_p1305_layout *s, uint8_t tag[16])
{
    uint32_t h0 = s->h[0];
    uint32_t h1 = s->h[1];
    uint32_t h2 = s->h[2];
    uint32_t h3 = s->h[3];
    uint32_t h4 = s->h[4];
    uint32_t c;

    c = h1 >> 26; h1 &= AEAD_P1305_MASK26; h2 += c;
    c = h2 >> 26; h2 &= AEAD_P1305_MASK26; h3 += c;
    c = h3 >> 26; h3 &= AEAD_P1305_MASK26; h4 += c;
    c = h4 >> 26; h4 &= AEAD_P1305_MASK26; h0 += c * 5u;
    c = h0 >> 26; h0 &= AEAD_P1305_MASK26; h1 += c;

    {
        uint32_t g0 = h0 + 5u;
        uint32_t g1 = h1;
        uint32_t g2 = h2;
        uint32_t g3 = h3;
        uint32_t g4 = h4;
        uint32_t mask;

        c = g0 >> 26; g0 &= AEAD_P1305_MASK26; g1 += c;
        c = g1 >> 26; g1 &= AEAD_P1305_MASK26; g2 += c;
        c = g2 >> 26; g2 &= AEAD_P1305_MASK26; g3 += c;
        c = g3 >> 26; g3 &= AEAD_P1305_MASK26; g4 += c;
        g4 -= (1u << 26);        /* sign test: h >= p selects g */

        mask = (g4 >> 31) - 1u;
        g0 &= mask;
        g1 &= mask;
        g2 &= mask;
        g3 &= mask;
        g4 &= AEAD_P1305_MASK26 & mask;
        mask = ~mask;

        h0 = (h0 & mask) | g0;
        h1 = (h1 & mask) | g1;
        h2 = (h2 & mask) | g2;
        h3 = (h3 & mask) | g3;
        h4 = (h4 & mask) | g4;
    }

    {
        uint32_t w0 = (h0      ) | (h1 << 26);
        uint32_t w1 = (h1 >> 6 ) | (h2 << 20);
        uint32_t w2 = (h2 >> 12) | (h3 << 14);
        uint32_t w3 = (h3 >> 18) | (h4 << 8);
        uint32_t f;
        uint64_t f0;

        f0 = (uint64_t)w0 + s->pad[0];
        f = (uint32_t)(f0 >> 32); w0 = (uint32_t)f0;
        f0 = (uint64_t)w1 + s->pad[1] + f;
        f = (uint32_t)(f0 >> 32); w1 = (uint32_t)f0;
        f0 = (uint64_t)w2 + s->pad[2] + f;
        f = (uint32_t)(f0 >> 32); w2 = (uint32_t)f0;
        f0 = (uint64_t)w3 + s->pad[3] + f;
        w3 = (uint32_t)f0;

        aead_store_le32(tag + 0u, w0);
        aead_store_le32(tag + 4u, w1);
        aead_store_le32(tag + 8u, w2);
        aead_store_le32(tag + 12u, w3);
    }
}

/* ------------------------------------------------------------------ */
/* Init / update / final                                               */
/* ------------------------------------------------------------------ */

aead_status aead_poly1305_init(aead_poly1305_ctx *ctx,
                               const uint8_t key[AEAD_POLY1305_KEY_SIZE])
{
    aead_p1305_layout *s;

    if (ctx == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
    s = p1305_of(ctx);

    /* r, clamped exactly as RFC 8439 section 2.5 specifies. */
    s->r[0] = (aead_load_le32(key + 0)      ) & 0x3ffffffu;
    s->r[1] = (aead_load_le32(key + 3) >> 2 ) & 0x3ffff03u;
    s->r[2] = (aead_load_le32(key + 6) >> 4 ) & 0x3ffc0ffu;
    s->r[3] = (aead_load_le32(key + 9) >> 6 ) & 0x3f03fffu;
    s->r[4] = (aead_load_le32(key + 12) >> 8) & 0x00fffffu;

    s->pad[0] = aead_load_le32(key + 16);
    s->pad[1] = aead_load_le32(key + 20);
    s->pad[2] = aead_load_le32(key + 24);
    s->pad[3] = aead_load_le32(key + 28);

    s->buflen = 0u;
    s->flags = 0u;

    aead_hdr_init(ctx, AEAD_CTX_KIND_POLY1305, AEAD_CIPHER_NONE,
                  AEAD_BACKEND_SOFT, 0u, 32u, 0u);
    return AEAD_OK;
}

aead_status aead_poly1305_update(aead_poly1305_ctx *ctx, const uint8_t *data,
                                 size_t len)
{
    aead_p1305_layout *s;
    size_t off = 0u;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_POLY1305)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = p1305_of(ctx);
    if ((s->flags & AEAD_P1305_F_FINAL) != 0u) {
        return AEAD_ERR_STATE;
    }
    if (aead_backend_is_poison((aead_backend)AEAD_HDR_OF(ctx)->backend)) {
        aead_backend_note_use((aead_backend)AEAD_HDR_OF(ctx)->backend);
        return AEAD_ERR_INTERNAL;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    if (data == NULL) {
        return AEAD_ERR_NULL_PTR;
    }

    if (s->buflen != 0u) {
        size_t space = 16u - (size_t)s->buflen;

        if (len < space) {
            /* buflen must stay in 0..15: a buffer that reached 16 would be
             * treated by final() as a PARTIAL block and get the padding bit
             * instead of the 2^128 bit, which silently corrupts every message
             * whose length is a multiple of 16. */
            memcpy(s->buf + s->buflen, data, len);
            s->buflen += (uint32_t)len;
            return AEAD_OK;
        }
        memcpy(s->buf + s->buflen, data, space);
        p1305_block(s, s->buf, 1u << 24);
        s->buflen = 0u;
        off = space;
    }

#if defined(AEAD_ARCH_X86_64)
    /*
     * Bulk path: hand whole 8-block groups to the AVX-512 IFMA kernel.  The
     * kernel requires a group count divisible by four (its four interleaved
     * accumulators), so the tail groups stay on the scalar 2^26 path below.
     * The threshold is the same 512 bytes aead_ccp.c uses: below it the kernel
     * setup (r^1..r^8 and r^32) is not amortised, and the scalar path is at
     * least as fast.  Everything the kernel leaves -- the leftover groups, the
     * sub-block tail and any partial block -- is absorbed exactly as before, so
     * every fragmentation still produces the same tag.
     */
    if (len - off >= 512u && aead_poly1305_ifma_ok() != 0) {
        size_t blocks = (len - off) / 16u;
        size_t ngroups = (blocks / 8u) & ~(size_t)3u;

        if (ngroups != 0u) {
            aead_poly1305_absorb_ifma(s->h, s->r, data + off, ngroups);
            off += ngroups * 128u;
        }
    }
#endif

    while (len - off >= 16u) {
        p1305_block(s, data + off, 1u << 24);
        off += 16u;
    }
    if (off < len) {
        size_t n = len - off;

        memcpy(s->buf, data + off, n);
        s->buflen = (uint32_t)n;
    }
    aead_backend_note_use(AEAD_BACKEND_SOFT);
    return AEAD_OK;
}

aead_status aead_poly1305_final(aead_poly1305_ctx *ctx,
                                uint8_t tag[AEAD_POLY1305_TAG_SIZE])
{
    aead_p1305_layout *s;

    if (ctx == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_POLY1305)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = p1305_of(ctx);
    if ((s->flags & AEAD_P1305_F_FINAL) != 0u) {
        return AEAD_ERR_STATE;
    }
    if (aead_backend_is_poison((aead_backend)AEAD_HDR_OF(ctx)->backend)) {
        aead_backend_note_use((aead_backend)AEAD_HDR_OF(ctx)->backend);
        return AEAD_ERR_INTERNAL;
    }

    if (s->buflen != 0u) {
        uint8_t last[16];
        size_t i;
        size_t n = (size_t)s->buflen;

        memset(last, 0, sizeof(last));
        memcpy(last, s->buf, n);
        last[n] = 1u;            /* the 2^(8n) padding bit */
        p1305_block(s, last, 0u);
        aead_secure_zero(last, sizeof(last));
        for (i = 0u; i < 16u; i++) {
            s->buf[i] = 0u;
        }
        s->buflen = 0u;
    }

    p1305_finish(s, tag);
    s->flags |= AEAD_P1305_F_FINAL;
    aead_backend_note_use(AEAD_BACKEND_SOFT);
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* One-shot and verify                                                 */
/* ------------------------------------------------------------------ */

aead_status aead_poly1305(const uint8_t key[AEAD_POLY1305_KEY_SIZE],
                          const uint8_t *data, size_t len,
                          uint8_t tag[AEAD_POLY1305_TAG_SIZE])
{
    aead_poly1305_ctx ctx;
    aead_status st;

    if (key == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    st = aead_poly1305_init(&ctx, key);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_poly1305_update(&ctx, data, len);
    if (st == AEAD_OK) {
        st = aead_poly1305_final(&ctx, tag);
    }
    aead_poly1305_clear(&ctx);
    return st;
}

aead_status aead_poly1305_verify(const uint8_t key[AEAD_POLY1305_KEY_SIZE],
                                 const uint8_t *data, size_t len,
                                 const uint8_t tag[AEAD_POLY1305_TAG_SIZE])
{
    uint8_t want[AEAD_POLY1305_TAG_SIZE];
    aead_status st;
    int diff;

    if (key == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    st = aead_poly1305(key, data, len, want);
    if (st != AEAD_OK) {
        aead_secure_zero(want, sizeof(want));
        return st;
    }
    /* memcmp polarity: 0 == equal; the loop is length-only. */
    diff = aead_ct_memcmp(want, tag, sizeof(want));
    aead_secure_zero(want, sizeof(want));
    return diff == 0 ? AEAD_OK : AEAD_ERR_AUTH_FAILED;
}

void aead_poly1305_clear(aead_poly1305_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}
