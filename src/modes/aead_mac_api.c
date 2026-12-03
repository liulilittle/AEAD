/*
 * aead_mac_api.c -- streaming CMAC (SP 800-38B, AES and SM4), GHASH
 * (SP 800-38D) and POLYVAL (RFC 8452), plus their one-shot and single-block
 * helpers.
 *
 * DISPATCH.  CMAC's block cipher is called through aead_ops_for(), the same
 * table every other mode uses, so an accelerated backend takes over without a
 * change here and the poison test backend is reached on the dispatch path.
 * GHASH and POLYVAL use the portable field multipliers from src/soft, which are
 * the reference for both conventions.
 *
 * STREAMING SEMANTICS
 * -------------------
 * GHASH and POLYVAL hold a partial 16-byte block in the context and only
 * zero-pad it at final().  Padding at the end of every update() would make the
 * result depend on how the caller fragmented the message, which is exactly the
 * defect the streaming API exists to avoid.  The header's "a trailing partial
 * block is zero-padded internally" therefore describes the result, not the
 * moment: the padding happens when the message is known to be over.
 *
 * aead_ghash_update_strict() rejects len % 16 != 0 up front and leaves the
 * context untouched, so a caller that wants "exactly these blocks" gets
 * AEAD_ERR_LENGTH_LIMIT instead of silent padding.
 *
 * CONTEXT LAYOUT (320 bytes; from aead_modes.h)
 *   0    16  header
 *   16   16  H (the hash subkey)
 *   32   16  partial block buffer
 *   48  256  field-multiply scratch (the header calls this the 4-bit table;
 *            the portable path uses a bit-serial multiplier, so the space is
 *            reserved rather than filled.  See src/api/CONTRACT_NOTES.md)
 *   304  16  state (the running accumulator)
 *   320 end
 * The byte counter lives in the header's reserved word: GCM/POLYVAL do not need
 * a length accumulator to compute the digest, so it is diagnostic only.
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
/* Shared GHASH / POLYVAL layout                                       */
/* ------------------------------------------------------------------ */

#define AEAD_MAC_F_FINAL 0x00000001u

typedef struct aead_mac_layout {
    uint8_t  hdr[AEAD_HDR_BYTES];   /*   0 */
    uint8_t  h[16];                 /*  16 */
    uint8_t  buf[16];               /*  32 */
    uint8_t  state[16];             /*  48 */
    uint32_t buflen;                /*  64 */
    uint32_t flags;                 /*  68 */
    uint8_t  total[8];              /*  72 */
    uint8_t  scratch[240];          /*  80 */
} aead_mac_layout;

AEAD_STATIC_ASSERT(sizeof(aead_mac_layout) == AEAD_GHASH_CTX_BYTES,
                   mac_layout_is_ghash_size);
AEAD_STATIC_ASSERT(AEAD_GHASH_CTX_BYTES == AEAD_POLYVAL_CTX_BYTES,
                   mac_sizes_match);

static aead_mac_layout *mac_of(void *opaque)
{
    return (aead_mac_layout *)(void *)opaque;
}

static void mac_count_add(aead_mac_layout *s, size_t len)
{
    uint64_t v = aead_load_le64(s->total);

    aead_store_le64(s->total, v + (uint64_t)len);
}

static unsigned mac_buflen(const aead_mac_layout *s)
{
    return (unsigned)s->buflen;
}

static void mac_set_buflen(aead_mac_layout *s, unsigned n)
{
    s->buflen = (uint32_t)n;
}

/* ------------------------------------------------------------------ */
/* CMAC layout                                                         */
/* ------------------------------------------------------------------ */

/*
 * 448 bytes.  The embedded schedule is the 240-byte AES/SM4 round-key area
 * (AEAD_KEY_BYTES is 384, not the 1408 the header comment still says; the same
 * stale comment appears on aead_stream_ctx and is recorded in
 * src/modes/CONTRACT_NOTES.md item 1).  Only the round keys plus the header's
 * cipher/rounds/backend fields are needed to keep operating, which is what lets
 * the caller clear its aead_key right after init.
 */
typedef struct aead_cmac_layout {
    uint8_t  hdr[AEAD_HDR_BYTES];       /*   0 */
    uint8_t  rk[AEAD_AES_RK_BYTES];     /*  16 */
    uint8_t  chain[16];                 /* 256 */
    uint8_t  buf[16];                   /* 272 */
    uint32_t buflen;                    /* 288 */
    uint32_t flags;                     /* 292 */
    uint8_t  k1[16];                    /* 296 */
    uint8_t  k2[16];                    /* 312 */
    uint8_t  pad[120];                  /* 328 */
} aead_cmac_layout;

AEAD_STATIC_ASSERT(sizeof(aead_cmac_layout) == AEAD_CMAC_CTX_BYTES,
                   cmac_layout_is_ctx_size);
AEAD_STATIC_ASSERT(AEAD_HDR_BYTES + AEAD_AES_RK_BYTES == 256u, cmac_rk_ends);

static aead_cmac_layout *cmac_of(aead_cmac_ctx *ctx)
{
    return (aead_cmac_layout *)(void *)ctx->opaque;
}

static int cmac_is_sm4(const aead_cmac_layout *s)
{
    const aead_hdr *h = (const aead_hdr *)(const void *)s->hdr;

    return h->cipher == (uint8_t)AEAD_CIPHER_SM4 ? 1 : 0;
}

/* Encrypt one block through the latched backend. */
static aead_status cmac_encrypt(const aead_cmac_layout *s, uint8_t out[16],
                                const uint8_t in[16])
{
    const aead_hdr *h = (const aead_hdr *)(const void *)s->hdr;
    const aead_backend_ops *ops = aead_ops_for((aead_backend)h->backend);

    if (aead_backend_is_poison((aead_backend)h->backend)) {
        aead_backend_note_use((aead_backend)h->backend);
        return AEAD_ERR_INTERNAL;
    }
    if (cmac_is_sm4(s)) {
        if (ops->sm4_encrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        ops->sm4_encrypt_block(out, in, s->rk);
    } else {
        if (ops->aes_encrypt_block == NULL) {
            return AEAD_ERR_BACKEND_UNAVAILABLE;
        }
        ops->aes_encrypt_block(out, in, s->rk, (unsigned)h->rounds);
    }
    return AEAD_OK;
}

/* dbl() in the CMAC convention: left shift, xor 0x87 when the top bit was 1. */
static void cmac_dbl(uint8_t out[16], const uint8_t in[16])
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

/* chain = E(chain xor block). */
static aead_status cmac_chain_block(aead_cmac_layout *s, const uint8_t block[16])
{
    uint8_t x[16];
    uint8_t y[16];
    aead_status st;
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        x[i] = (uint8_t)(s->chain[i] ^ block[i]);
    }
    st = cmac_encrypt(s, y, x);
    if (st == AEAD_OK) {
        memcpy(s->chain, y, 16u);
    }
    aead_secure_zero(x, sizeof(x));
    aead_secure_zero(y, sizeof(y));
    return st;
}

aead_status aead_cmac_init(aead_cmac_ctx *ctx, const aead_key *key)
{
    aead_cmac_layout *s;
    const aead_hdr *kh;
    aead_cipher cipher;
    uint8_t zero[16];
    uint8_t l[16];
    aead_status st;

    if (ctx == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
    if (!aead_hdr_valid(key, AEAD_CTX_KIND_KEY)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    kh = AEAD_KEY_HDR(key);
    cipher = (aead_cipher)kh->cipher;
    if (cipher != AEAD_CIPHER_SM4 && cipher != AEAD_CIPHER_AES_128 &&
        cipher != AEAD_CIPHER_AES_192 && cipher != AEAD_CIPHER_AES_256) {
        return AEAD_ERR_STATE;
    }

    s = cmac_of(ctx);
    aead_hdr_init(ctx, AEAD_CTX_KIND_CMAC, cipher, (aead_backend)kh->backend,
                  kh->rounds, kh->key_len, 0u);
    memcpy(s->rk, AEAD_KEY_RK(key), AEAD_AES_RK_BYTES);
    memset(s->chain, 0, 16u);
    memset(s->buf, 0, 16u);
    s->buflen = 0u;
    s->flags = 0u;

    /* K1 = dbl(E(K, 0)), K2 = dbl(K1).  Deriving them here through the
     * latched backend keeps CMAC independent of the soft subkey helpers and
     * makes the SM4 path structurally identical to the AES one. */
    memset(zero, 0, sizeof(zero));
    st = cmac_encrypt(s, l, zero);
    if (st != AEAD_OK) {
        aead_secure_zero(ctx, sizeof(*ctx));
        aead_secure_zero(l, sizeof(l));
        return st;
    }
    cmac_dbl(s->k1, l);
    cmac_dbl(s->k2, s->k1);
    aead_secure_zero(l, sizeof(l));
    aead_secure_zero(zero, sizeof(zero));
    return AEAD_OK;
}

aead_status aead_cmac_update(aead_cmac_ctx *ctx, const uint8_t *data,
                             size_t len)
{
    aead_cmac_layout *s;
    size_t off = 0u;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_CMAC)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = cmac_of(ctx);
    if ((s->flags & AEAD_MAC_F_FINAL) != 0u) {
        return AEAD_ERR_STATE;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    if (data == NULL) {
        return AEAD_ERR_NULL_PTR;
    }

    /* The last block is special (K1 when complete, K2 + 0x80 padding
     * otherwise), so a full buffer is held back until at least one more byte
     * arrives.  Flushing it eagerly would produce plain CBC-MAC. */
    if (s->buflen != 0u) {
        size_t space = 16u - (size_t)s->buflen;

        if (len <= space) {
            memcpy(s->buf + s->buflen, data, len);
            s->buflen += (uint32_t)len;
            return AEAD_OK;
        }
        memcpy(s->buf + s->buflen, data, space);
        {
            aead_status st = cmac_chain_block(s, s->buf);

            if (st != AEAD_OK) {
                return st;
            }
        }
        s->buflen = 0u;
        off = space;
    }
    while (len - off > 16u) {
        aead_status st = cmac_chain_block(s, data + off);

        if (st != AEAD_OK) {
            return st;
        }
        off += 16u;
    }
    {
        size_t n = len - off;

        memcpy(s->buf, data + off, n);
        s->buflen = (uint32_t)n;
    }
    return AEAD_OK;
}

aead_status aead_cmac_final(aead_cmac_ctx *ctx, uint8_t *tag, size_t tag_len)
{
    aead_cmac_layout *s;
    uint8_t last[16];
    aead_status st;
    unsigned i;

    if (ctx == NULL || tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (tag_len < 1u || tag_len > 16u) {
        return AEAD_ERR_TAG_LEN;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_CMAC)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = cmac_of(ctx);
    if ((s->flags & AEAD_MAC_F_FINAL) != 0u) {
        return AEAD_ERR_STATE;
    }

    if (s->buflen == 16u) {
        for (i = 0u; i < 16u; i++) {
            last[i] = (uint8_t)(s->buf[i] ^ s->k1[i]);
        }
    } else {
        memset(last, 0, sizeof(last));
        memcpy(last, s->buf, s->buflen);
        last[s->buflen] = 0x80u;
        for (i = 0u; i < 16u; i++) {
            last[i] = (uint8_t)(last[i] ^ s->k2[i]);
        }
    }
    st = cmac_chain_block(s, last);
    if (st != AEAD_OK) {
        aead_secure_zero(last, sizeof(last));
        return st;
    }
    /* Truncation takes the leftmost bytes (SP 800-38B section 6.3). */
    memcpy(tag, s->chain, tag_len);
    s->flags |= AEAD_MAC_F_FINAL;
    aead_secure_zero(last, sizeof(last));
    return AEAD_OK;
}

aead_status aead_cmac(const aead_key *key, const uint8_t *data, size_t len,
                      uint8_t *tag, size_t tag_len)
{
    aead_cmac_ctx ctx;
    aead_status st;

    if (tag == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    st = aead_cmac_init(&ctx, key);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_cmac_update(&ctx, data, len);
    if (st == AEAD_OK) {
        st = aead_cmac_final(&ctx, tag, tag_len);
    }
    aead_cmac_clear(&ctx);
    return st;
}

void aead_cmac_clear(aead_cmac_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

/* ------------------------------------------------------------------ */
/* GHASH                                                               */
/* ------------------------------------------------------------------ */

/*
 * BACKEND-USE COUNTING.  The public GHASH entry points deliberately do NOT
 * call aead_backend_note_use() themselves: ghash_block()/ghash_absorb() reach
 * the kernel through aead_ops_for(), whose table entries are the counting
 * shims (soft_count_ghash in src/core/aead_dispatch.c, *_c_ghash in
 * src/x86/x86_ops.c).  The shim increments the counter of the kernel that
 * actually ran, which is the per-kernel-invocation contract (aead_cpu.h;
 * src/api/CONTRACT_NOTES.md item 10).  An extra note_use() here would either
 * double-count SOFT when the context latched SOFT, or credit SOFT for work an
 * accelerated kernel performed (shared defect S1).  The one-shot aead_ghash()
 * already relied on the shim alone; the streaming entries now do too.
 */

static void ghash_block(aead_mac_layout *s, const uint8_t block[16])
{
    const aead_backend_ops *ops =
        aead_ops_for((aead_backend)AEAD_HDR_OF(s)->backend);

    /*
     * Route through the latched backend.  Calling aead_ghash_mul_soft()
     * directly here pinned the public aead_ghash_* API to the portable
     * bitwise multiply while the PCLMUL/VPCLMUL kernels sat unreachable in
     * the dispatch table.  Measured before the fix: ~332 cpb versus ~0.25
     * cpb for the kernel.
     *
     * SCOPE.  This helper is private to aead_mac_api.c, so ONLY the public
     * GHASH API reaches it (aead_ghash_init/update/_strict/final and the
     * one-shot aead_ghash).  GCM has its own GHASH step, gcm_ghash_block()
     * in src/aead/aead_gcm.c, which routes through the same latched backend
     * independently and never calls this function -- the earlier wording
     * ("and, indirectly, the GCM AAD path") was wrong.
     */
    if (ops->ghash != NULL) {
        ops->ghash(s->state, s->h, block, 16u);
    } else {
        unsigned i;

        for (i = 0u; i < 16u; i++) {
            s->state[i] = (uint8_t)(s->state[i] ^ block[i]);
        }
        aead_ghash_mul_soft(s->state, s->h);
    }
}

/* Absorb whole blocks, then stash the remainder. */
static void ghash_absorb(aead_mac_layout *s, const uint8_t *data, size_t len)
{
    size_t off = 0u;
    unsigned have = mac_buflen(s);

    if (have != 0u) {
        size_t space = 16u - (size_t)have;

        if (len < space) {
            memcpy(s->buf + have, data, len);
            mac_set_buflen(s, have + (unsigned)len);
            return;
        }
        memcpy(s->buf + have, data, space);
        ghash_block(s, s->buf);
        have = 0u;
        off = space;
    }

    /*
     * Feed the whole-block run to the backend's bulk GHASH kernel in ONE call.
     * The per-block loop this replaces called ops->ghash() once per 16 bytes,
     * so the kernel rebuilt its H-power table and did one reduction per block:
     * ~357 cycles/block, which is what made the public GHASH API measure
     * ~21-28 cpb while the kernel itself runs at ~0.12 cpb.  A single call
     * over N blocks costs one table build and one reduction per group.  The
     * kernel zero-pads only a trailing partial block, and we never pass one
     * here: the remainder is stashed below, exactly as before.
     */
    {
        size_t whole = (len - off) & ~(size_t)15u;

        if (whole != 0u) {
            const aead_backend_ops *ops =
                aead_ops_for((aead_backend)AEAD_HDR_OF(s)->backend);

            if (ops->ghash != NULL) {
                ops->ghash(s->state, s->h, data + off, whole);
            } else {
                /* No accelerated kernel: the portable kernel is itself a bulk
                 * loop, so call it directly rather than paying the per-block
                 * bit-serial multiply. */
                aead_ghash_soft(s->state, s->h, data + off, whole);
            }
            off += whole;
        }
    }

    if (off < len) {
        size_t n = len - off;

        memcpy(s->buf, data + off, n);
        mac_set_buflen(s, (unsigned)n);
    } else {
        mac_set_buflen(s, 0u);
    }
    (void)have;
}

aead_status aead_ghash_init(aead_ghash_ctx *ctx, const uint8_t h[16])
{
    aead_mac_layout *s;

    if (ctx == NULL || h == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
    s = mac_of(ctx->opaque);
    memcpy(s->h, h, 16u);
    memset(s->state, 0, 16u);
    memset(s->buf, 0, 16u);
    /*
     * Latch the best available backend so ghash_block() can reach the
     * PCLMUL/VPCLMUL kernel.  This used to hardcode AEAD_BACKEND_SOFT, which
     * made the accelerated GHASH unreachable even though the dispatch table
     * carried it.
     *
     * KNOWN LIMITATION (documented, behaviour unchanged): aead_backend_best()
     * does NOT apply the AEAD_FORCE_BACKEND override -- only
     * aead_backend_resolve() does (src/core/aead_dispatch.c) -- so the public
     * GHASH API always latches the CPU's best backend.  A caller therefore
     * cannot force a GHASH context onto the portable kernel through the public
     * API (e.g. for a backend-parity or counter check).  The portable path is
     * still reachable via aead_ghash_mul(), which is bit-serial by
     * construction.  See src/api/CONTRACT_NOTES.md item 11.
     */
    /*
     * The poison test hook must be observable here too.  aead_backend_best()
     * answers "which backend is fastest on this CPU" and deliberately ignores
     * both the AEAD_FORCE_BACKEND override and the poison arm (see the KNOWN
     * LIMITATION above), so a GHASH context built while the test hook is armed
     * used to latch a perfectly usable backend and ghash_update() returned
     * AEAD_OK (measured).  aead_cpu.h promises the opposite: while the hook is
     * armed, every context created afterwards latches the poison id.  Read the
     * arm state explicitly rather than widening aead_backend_best(), whose
     * other callers (aead_init.c feature reporting) legitimately want the real
     * CPU answer.
     */
    aead_hdr_init(ctx, AEAD_CTX_KIND_GHASH, AEAD_CIPHER_NONE,
                  aead_backend_poison_armed()
                      ? (aead_backend)AEAD_POISON_BACKEND_ID
                      : aead_backend_best(),
                  0u, 0u, 0u);
    return AEAD_OK;
}

aead_status aead_ghash_update(aead_ghash_ctx *ctx, const uint8_t *data,
                              size_t len)
{
    aead_mac_layout *s;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_GHASH)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = mac_of(ctx->opaque);
    if ((AEAD_HDR_OF(ctx)->flags & AEAD_MAC_F_FINAL) != 0u) {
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
    ghash_absorb(s, data, len);
    mac_count_add(s, len);
    return AEAD_OK;
}

aead_status aead_ghash_update_strict(aead_ghash_ctx *ctx, const uint8_t *data,
                                     size_t len)
{
    aead_mac_layout *s;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_GHASH)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = mac_of(ctx->opaque);
    if ((AEAD_HDR_OF(ctx)->flags & AEAD_MAC_F_FINAL) != 0u) {
        return AEAD_ERR_STATE;
    }
    if (aead_backend_is_poison((aead_backend)AEAD_HDR_OF(ctx)->backend)) {
        aead_backend_note_use((aead_backend)AEAD_HDR_OF(ctx)->backend);
        return AEAD_ERR_INTERNAL;
    }
    if ((len % 16u) != 0u) {
        /* Rejected before anything is absorbed, so the context is unchanged
         * and the caller can retry with a correct length. */
        return AEAD_ERR_LENGTH_LIMIT;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    if (data == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (mac_buflen(s) != 0u) {
        /* A pending partial block cannot be completed by whole blocks without
         * changing where the block boundaries fall, which is exactly what the
         * strict entry point forbids. */
        return AEAD_ERR_LENGTH_LIMIT;
    }
    ghash_absorb(s, data, len);
    mac_count_add(s, len);
    return AEAD_OK;
}

aead_status aead_ghash_final(aead_ghash_ctx *ctx, uint8_t out[16])
{
    aead_mac_layout *s;
    unsigned have;

    if (ctx == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_GHASH)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = mac_of(ctx->opaque);
    if ((AEAD_HDR_OF(ctx)->flags & AEAD_MAC_F_FINAL) != 0u) {
        return AEAD_ERR_STATE;
    }
    if (aead_backend_is_poison((aead_backend)AEAD_HDR_OF(ctx)->backend)) {
        aead_backend_note_use((aead_backend)AEAD_HDR_OF(ctx)->backend);
        return AEAD_ERR_INTERNAL;
    }
    have = mac_buflen(s);
    if (have != 0u) {
        unsigned i;

        for (i = have; i < 16u; i++) {
            s->buf[i] = 0u;
        }
        ghash_block(s, s->buf);
        mac_set_buflen(s, 0u);
    }
    memcpy(out, s->state, 16u);
    AEAD_HDR_OF(ctx)->flags |= AEAD_MAC_F_FINAL;
    return AEAD_OK;
}

void aead_ghash_clear(aead_ghash_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

aead_status aead_ghash(const uint8_t h[16], const uint8_t *aad,
                       size_t aad_len, const uint8_t *ct, size_t ct_len,
                       uint8_t out[16])
{
    uint8_t lb[16];

    if (h == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if ((aad == NULL && aad_len != 0u) || (ct == NULL && ct_len != 0u)) {
        return AEAD_ERR_NULL_PTR;
    }
    {
        /* No context is needed for a one-shot: work on a stack layout. */
        aead_mac_layout local;

        memset(&local, 0, sizeof(local));
        memcpy(local.h, h, 16u);
        /* ghash_block() reads the backend from the header, so initialise it
         * to the best available one instead of leaving it zero (= SOFT).
         * As in aead_ghash_init(), aead_backend_best() ignores the
         * AEAD_FORCE_BACKEND override, so the one-shot cannot be forced onto
         * the portable kernel either (src/api/CONTRACT_NOTES.md item 11). */
        aead_hdr_init((void *)&local, AEAD_CTX_KIND_GHASH, AEAD_CIPHER_NONE,
                      aead_backend_poison_armed()
                          ? (aead_backend)AEAD_POISON_BACKEND_ID
                          : aead_backend_best(),
                      0u, 0u, 0u);
        if (aead_backend_is_poison(
                (aead_backend)AEAD_HDR_OF(&local)->backend)) {
            aead_backend_note_use((aead_backend)AEAD_HDR_OF(&local)->backend);
            aead_secure_zero(&local, sizeof(local));
            return AEAD_ERR_INTERNAL;
        }
        if (aad_len != 0u) {
            ghash_absorb(&local, aad, aad_len);
            /* GCM pads the AAD to a block boundary before the ciphertext
             * starts, so a partial AAD block must be flushed here rather than
             * carried into the ciphertext. */
            if (mac_buflen(&local) != 0u) {
                unsigned i;
                unsigned have = mac_buflen(&local);

                for (i = have; i < 16u; i++) {
                    local.buf[i] = 0u;
                }
                ghash_block(&local, local.buf);
                mac_set_buflen(&local, 0u);
            }
        }
        if (ct_len != 0u) {
            ghash_absorb(&local, ct, ct_len);
        }
        if (mac_buflen(&local) != 0u) {
            unsigned i;
            unsigned have = mac_buflen(&local);

            for (i = have; i < 16u; i++) {
                local.buf[i] = 0u;
            }
            ghash_block(&local, local.buf);
            mac_set_buflen(&local, 0u);
        }
        /* GCM length block: 64-bit big-endian BIT lengths of AAD and CT. */
        aead_store_be64(lb, (uint64_t)aad_len * 8u);
        aead_store_be64(lb + 8u, (uint64_t)ct_len * 8u);
        ghash_block(&local, lb);
        memcpy(out, local.state, 16u);
        aead_secure_zero(&local, sizeof(local));
    }
    return AEAD_OK;
}

aead_status aead_ghash_mul(const uint8_t h[16], const uint8_t x[16],
                           uint8_t out[16])
{
    if (h == NULL || x == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    memcpy(out, x, 16u);
    aead_ghash_mul_soft(out, h);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
    return AEAD_OK;
}

void aead_ghash_mulx(uint8_t block[16])
{
    if (block == NULL) {
        return;
    }
    aead_ghash_mulx_soft(block);
}

/* ------------------------------------------------------------------ */
/* POLYVAL                                                             */
/* ------------------------------------------------------------------ */

static void polyval_block(aead_mac_layout *s, const uint8_t block[16])
{
    unsigned i;

    for (i = 0u; i < 16u; i++) {
        s->state[i] = (uint8_t)(s->state[i] ^ block[i]);
    }
    /* aead_polyval_mul_soft() computes dot(state, h) = state * h * x^-128,
     * which is exactly POLYVAL's iteration step. */
    aead_polyval_mul_soft(s->state, s->h);
}

static void polyval_absorb(aead_mac_layout *s, const uint8_t *data, size_t len)
{
    size_t off = 0u;
    unsigned have = mac_buflen(s);

    if (have != 0u) {
        size_t space = 16u - (size_t)have;

        if (len < space) {
            memcpy(s->buf + have, data, len);
            mac_set_buflen(s, have + (unsigned)len);
            return;
        }
        memcpy(s->buf + have, data, space);
        polyval_block(s, s->buf);
        off = space;
    }
    while (off + 16u <= len) {
        polyval_block(s, data + off);
        off += 16u;
    }
    if (off < len) {
        size_t n = len - off;

        memcpy(s->buf, data + off, n);
        mac_set_buflen(s, (unsigned)n);
    } else {
        mac_set_buflen(s, 0u);
    }
}

aead_status aead_polyval_init(aead_polyval_ctx *ctx, const uint8_t h[16])
{
    aead_mac_layout *s;

    if (ctx == NULL || h == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
    s = mac_of(ctx->opaque);
    memcpy(s->h, h, 16u);
    memset(s->state, 0, 16u);
    memset(s->buf, 0, 16u);
    aead_hdr_init(ctx, AEAD_CTX_KIND_POLYVAL, AEAD_CIPHER_NONE,
                  AEAD_BACKEND_SOFT, 0u, 0u, 0u);
    return AEAD_OK;
}

aead_status aead_polyval_update(aead_polyval_ctx *ctx, const uint8_t *data,
                                size_t len)
{
    aead_mac_layout *s;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_POLYVAL)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = mac_of(ctx->opaque);
    if ((AEAD_HDR_OF(ctx)->flags & AEAD_MAC_F_FINAL) != 0u) {
        return AEAD_ERR_STATE;
    }
    if (len == 0u) {
        return AEAD_OK;
    }
    if (data == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    polyval_absorb(s, data, len);
    mac_count_add(s, len);
    aead_backend_note_use(AEAD_BACKEND_SOFT);
    return AEAD_OK;
}

aead_status aead_polyval_final(aead_polyval_ctx *ctx, uint8_t out[16])
{
    aead_mac_layout *s;
    unsigned have;

    if (ctx == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!aead_hdr_valid(ctx, AEAD_CTX_KIND_POLYVAL)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    s = mac_of(ctx->opaque);
    if ((AEAD_HDR_OF(ctx)->flags & AEAD_MAC_F_FINAL) != 0u) {
        return AEAD_ERR_STATE;
    }
    have = mac_buflen(s);
    if (have != 0u) {
        unsigned i;

        for (i = have; i < 16u; i++) {
            s->buf[i] = 0u;
        }
        polyval_block(s, s->buf);
        mac_set_buflen(s, 0u);
    }
    memcpy(out, s->state, 16u);
    AEAD_HDR_OF(ctx)->flags |= AEAD_MAC_F_FINAL;
    aead_backend_note_use(AEAD_BACKEND_SOFT);
    return AEAD_OK;
}

void aead_polyval_clear(aead_polyval_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx, sizeof(*ctx));
}

aead_status aead_polyval(const uint8_t h[16], const uint8_t *data, size_t len,
                         uint8_t out[16])
{
    aead_mac_layout local;

    if (h == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }
    memset(&local, 0, sizeof(local));
    memcpy(local.h, h, 16u);
    if (len != 0u) {
        polyval_absorb(&local, data, len);
    }
    if (mac_buflen(&local) != 0u) {
        unsigned i;
        unsigned have = mac_buflen(&local);

        for (i = have; i < 16u; i++) {
            local.buf[i] = 0u;
        }
        polyval_block(&local, local.buf);
        mac_set_buflen(&local, 0u);
    }
    memcpy(out, local.state, 16u);
    aead_secure_zero(&local, sizeof(local));
    return AEAD_OK;
}

aead_status aead_polyval_mul(const uint8_t h[16], const uint8_t x[16],
                             uint8_t out[16])
{
    uint8_t acc[16];
    uint8_t v[16];
    unsigned i;
    unsigned j;

    if (h == NULL || x == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    /*
     * POLYVAL's plain product (not dot()): bit-serial over x, LSB of byte 0
     * first (RFC 8452 section 3).  The multiplier is mulX_POLYVAL, which is
     * the normative helper and is tested against the RFC's worked values.
     */
    memset(acc, 0, sizeof(acc));
    memcpy(v, h, 16u);
    for (i = 0u; i < 128u; i++) {
        uint32_t byte = (uint32_t)x[i >> 3];
        uint32_t bit = (byte >> (i & 7u)) & 1u;
        uint32_t mask = 0u - bit;

        for (j = 0u; j < 16u; j++) {
            acc[j] = (uint8_t)(acc[j] ^ (uint8_t)(v[j] & mask));
        }
        aead_polyval_mulx_soft(v);
    }
    memcpy(out, acc, 16u);
    aead_secure_zero(acc, sizeof(acc));
    aead_secure_zero(v, sizeof(v));
    aead_backend_note_use(AEAD_BACKEND_SOFT);
    return AEAD_OK;
}

void aead_polyval_mulx(uint8_t block[16])
{
    if (block == NULL) {
        return;
    }
    aead_polyval_mulx_soft(block);
}
