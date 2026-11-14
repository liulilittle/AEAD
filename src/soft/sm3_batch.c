/*
 * sm3_batch.c -- additive multi-message SM3 batch API.
 *
 * The public contract is in include/aead/aead_sm3_batch.h.  This file holds
 * the portable half: the scalar single-message helper, the runtime backend
 * choice, the chunked multi-lane one-shot driver, and the streaming context.
 *
 * The scalar compression is the same primitive the frozen aead_sm3() path
 * uses (aead_sm3_compress, defined in digest_api.c), so the batch cannot
 * drift from the single-message contract.  When x86 AVX2 is usable the driver
 * routes the common full-block prefix and the aligned tails through the
 * 8-lane kernel in src/x86/sm3_avx2.c; otherwise it runs entirely on the
 * portable kernel.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_digest_internal.h"
#include "../core/aead_atomic.h"

#include <aead/aead_cpu.h>
#include <aead/aead_sm3_batch.h>

#if defined(AEAD_ARCH_X86_64)
#  include "../x86/aead_x86_digest_internal.h"
#endif

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Portable SM3                                                        */
/* ------------------------------------------------------------------ */

#define AEAD_SM3B_BLOCK 64u
#define AEAD_SM3B_OUT   32u

static const uint32_t g_sm3b_iv[8] = {
    0x7380166fu, 0x4914b2b9u, 0x172442d7u, 0xda8a0600u,
    0xa96f30bcu, 0x163138aau, 0xe38dee4du, 0xb0fb0e4eu
};

static void sm3b_store_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static void sm3b_store_be64(uint8_t *p, uint64_t v)
{
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        p[i] = (uint8_t)(v >> (56u - 8u * i));
    }
}

/* Build the padded tail.  *two is 1 when an extra zero block is needed. */
static void sm3b_pad(const uint8_t *d, size_t len, uint8_t *b1, uint8_t *b2,
                     int *two)
{
    size_t rem = len % AEAD_SM3B_BLOCK;
    size_t off = len - rem;
    uint64_t bits = (uint64_t)len * 8u;

    memset(b1, 0, AEAD_SM3B_BLOCK);
    if (rem != 0u) {
        memcpy(b1, d + off, rem);
    }
    b1[rem] = 0x80u;
    if (rem >= 56u) {
        *two = 1;
        memset(b2, 0, AEAD_SM3B_BLOCK);
        sm3b_store_be64(b2 + 56, bits);
    } else {
        *two = 0;
        sm3b_store_be64(b1 + 56, bits);
    }
}

static aead_status sm3b_hash_one(const uint8_t *d, size_t n, uint8_t out[32])
{
    uint32_t st[8];
    uint8_t b1[AEAD_SM3B_BLOCK];
    uint8_t b2[AEAD_SM3B_BLOCK];
    size_t off = 0u;
    int two = 0;
    unsigned i;

    for (i = 0u; i < 8u; i++) {
        st[i] = g_sm3b_iv[i];
    }
    while (n - off >= AEAD_SM3B_BLOCK) {
        aead_sm3_compress(st, d + off);
        off += AEAD_SM3B_BLOCK;
    }
    sm3b_pad(d, n, b1, b2, &two);
    aead_sm3_compress(st, b1);
    if (two != 0) {
        aead_sm3_compress(st, b2);
    }
    for (i = 0u; i < 8u; i++) {
        sm3b_store_be32(out + 4u * i, st[i]);
    }
    aead_secure_zero(st, sizeof(st));
    aead_secure_zero(b1, sizeof(b1));
    aead_secure_zero(b2, sizeof(b2));
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Backend selection                                                   */
/* ------------------------------------------------------------------ */

/*
 * Number of messages the one-shot driver can compress with a single kernel
 * call.  Returns 1 when no multi-lane kernel is usable, which makes the
 * driver take the portable path.
 */
static size_t sm3b_simd_lanes(void)
{
#if defined(AEAD_ARCH_X86_64)
    int valid = 0;

    /* Honour the same process-start pin as the digest layer: a forced soft
     * backend must keep the batch on the portable kernel. */
    if (aead_digest_override(&valid) == AEAD_DIGEST_IMPL_SOFT && valid != 0) {
        return 1u;
    }
    aead_cpu_init();
    if (aead_cpu_has(AEAD_CPU_AVX512F | AEAD_CPU_AVX512VL) != 0) {
        return 16u;
    }
    if (aead_cpu_has(AEAD_CPU_AVX2) != 0) {
        return 8u;
    }
#endif
    return 1u;
}

#if defined(AEAD_ARCH_X86_64)
/* Route a chunk to the widest usable multi-lane kernel. */
static void sm3b_blocks(uint32_t *states, const uint8_t *const *data,
                        size_t lanes, size_t blocks)
{
    if (lanes == 16u) {
        aead_sm3_avx512_blocks(states, data, 16u, blocks);
        return;
    }
    aead_sm3_avx2_blocks(states, data, 8u, blocks);
}
#else
/* Unreachable on a non-x86 build (sm3b_simd_lanes() returns 1 there); present
 * only so the driver body compiles everywhere. */
static void sm3b_blocks(uint32_t *states, const uint8_t *const *data,
                        size_t lanes, size_t blocks)
{
    (void)states;
    (void)data;
    (void)lanes;
    (void)blocks;
}
#endif

/* ------------------------------------------------------------------ */
/* One-shot multi-message batch                                        */
/* ------------------------------------------------------------------ */

aead_status aead_sm3_batch(const uint8_t *const *msgs, const size_t *lens,
                           size_t n, uint8_t *outs)
{
    size_t simd;
    size_t base;
    size_t i;

    if (msgs == NULL || outs == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (lens == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (n == 0u || n > AEAD_SM3_BATCH_MAX) {
        return AEAD_ERR_INVALID_ARG;
    }
    for (i = 0u; i < n; i++) {
        if (lens[i] != 0u && msgs[i] == NULL) {
            return AEAD_ERR_NULL_PTR;
        }
    }

    if (n == 1u) {
        return sm3b_hash_one(msgs[0], lens[0], outs);
    }

    simd = sm3b_simd_lanes();
    if (simd <= 1u) {
        for (i = 0u; i < n; i++) {
            aead_status st = sm3b_hash_one(msgs[i], lens[i], outs + 32u * i);

            if (st != AEAD_OK) {
                return st;
            }
        }
        return AEAD_OK;
    }

    for (base = 0u; base < n; base += simd) {
        size_t clanes = (n - base < simd) ? (n - base) : simd;
        uint32_t states[16 * 8];
        const uint8_t *ptrs[16];
        uint8_t tails[16][AEAD_SM3B_BLOCK];
        uint8_t tails2[16][AEAD_SM3B_BLOCK];
        size_t common;
        size_t l;
        unsigned w;
        int two_any = 0;
        int two_all = 1;

        for (l = 0u; l < clanes; l++) {
            for (w = 0u; w < 8u; w++) {
                states[w * simd + l] = g_sm3b_iv[w];
            }
            ptrs[l] = msgs[base + l];
        }
        /*
         * Dummy lanes (l >= clanes) have no message: their states are zeroed
         * and their outputs are discarded.  The multi-lane kernel still reads
         * `common` 64-byte blocks from every lane pointer, so a dummy pointer
         * must reference at least `common` blocks.  The first real lane is
         * guaranteed to have >= common blocks (common is the minimum over the
         * real lanes), so alias the dummy lanes onto it.  When common == 0 the
         * kernel is not called and the pointer is never dereferenced.
         */
        for (l = clanes; l < simd; l++) {
            for (w = 0u; w < 8u; w++) {
                states[w * simd + l] = 0u;
            }
            ptrs[l] = msgs[base];
        }

        common = (size_t)-1;
        for (l = 0u; l < clanes; l++) {
            size_t f = lens[base + l] / AEAD_SM3B_BLOCK;

            if (f < common) {
                common = f;
            }
        }
        if (common > 0u) {
            sm3b_blocks(states, ptrs, simd, common);
            for (l = 0u; l < clanes; l++) {
                ptrs[l] += AEAD_SM3B_BLOCK * common;
            }
        }

        for (l = 0u; l < clanes; l++) {
            uint32_t st[8];
            size_t full = lens[base + l] / AEAD_SM3B_BLOCK;
            size_t done = common;

            for (w = 0u; w < 8u; w++) {
                st[w] = states[w * simd + l];
            }
            for (; done < full; done++) {
                aead_sm3_compress(st, ptrs[l] + AEAD_SM3B_BLOCK * (done - common));
            }
            for (w = 0u; w < 8u; w++) {
                states[w * simd + l] = st[w];
            }
        }

        for (l = 0u; l < clanes; l++) {
            int two = 0;

            sm3b_pad(msgs[base + l], lens[base + l], tails[l], tails2[l],
                     &two);
            if (two != 0) {
                two_any = 1;
            } else {
                two_all = 0;
            }
        }
        for (l = clanes; l < simd; l++) {
            memset(tails[l], 0, AEAD_SM3B_BLOCK);
            memset(tails2[l], 0, AEAD_SM3B_BLOCK);
        }

        if (two_all != 0) {
            const uint8_t *tp[16];
            const uint8_t *tp2[16];

            for (l = 0u; l < simd; l++) {
                tp[l] = tails[l];
                tp2[l] = tails2[l];
            }
            sm3b_blocks(states, tp, simd, 1u);
            sm3b_blocks(states, tp2, simd, 1u);
        } else if (two_any == 0) {
            const uint8_t *tp[16];

            for (l = 0u; l < simd; l++) {
                tp[l] = tails[l];
            }
            sm3b_blocks(states, tp, simd, 1u);
        } else {
            for (l = 0u; l < clanes; l++) {
                uint32_t st[8];
                int two = 0;
                uint8_t b1[AEAD_SM3B_BLOCK];
                uint8_t b2[AEAD_SM3B_BLOCK];

                sm3b_pad(msgs[base + l], lens[base + l], b1, b2, &two);
                for (w = 0u; w < 8u; w++) {
                    st[w] = states[w * simd + l];
                }
                aead_sm3_compress(st, b1);
                if (two != 0) {
                    aead_sm3_compress(st, b2);
                }
                for (w = 0u; w < 8u; w++) {
                    states[w * simd + l] = st[w];
                }
                aead_secure_zero(st, sizeof(st));
                aead_secure_zero(b1, sizeof(b1));
                aead_secure_zero(b2, sizeof(b2));
            }
        }

        for (l = 0u; l < clanes; l++) {
            for (w = 0u; w < 8u; w++) {
                sm3b_store_be32(outs + 32u * (base + l) + 4u * w,
                                states[w * simd + l]);
            }
        }
    }

    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Streaming batch context                                             */
/* ------------------------------------------------------------------ */

#define AEAD_SM3B_MAGIC   0x424D5333u   /* "SM3B" little endian */
#define AEAD_SM3B_HDR_BYTES 16u
#define AEAD_SM3B_LANE_BYTES 112u
#define AEAD_SM3B_FREE    0u
#define AEAD_SM3B_ABSORB  1u
#define AEAD_SM3B_END     (AEAD_SM3B_HDR_BYTES + AEAD_SM3_BATCH_MAX * AEAD_SM3B_LANE_BYTES)

typedef struct sm3b_hdr {
    uint32_t magic;
    uint32_t n_lanes;
    uint32_t state;
    uint32_t rsv;
} sm3b_hdr;

typedef struct sm3b_lane {
    uint32_t state[8];
    uint64_t bits;
    uint32_t buflen;
    uint32_t done;
    uint8_t buf[AEAD_SM3B_BLOCK];
} sm3b_lane;

/* Type-punning through memcpy: the opaque bytes are 64-byte aligned, but
 * GCC's -Wcast-align warns on any uint8_t[] -> struct pointer cast because it
 * cannot see the alignment attribute.  memcpy is the strictly-conforming way
 * to reinterpret the bytes (and is optimised away at -O2 and above). */
static void sm3b_hdr_load(sm3b_hdr *h, const uint8_t *p)
{
    memcpy(h, p, sizeof(*h));
}

static void sm3b_hdr_store(uint8_t *p, const sm3b_hdr *h)
{
    memcpy(p, h, sizeof(*h));
}

static void sm3b_lane_load(sm3b_lane *L, const uint8_t *p)
{
    memcpy(L, p, sizeof(*L));
}

static void sm3b_lane_store(uint8_t *p, const sm3b_lane *L)
{
    memcpy(p, L, sizeof(*L));
}

AEAD_STATIC_ASSERT(sizeof(sm3b_hdr) == AEAD_SM3B_HDR_BYTES, sm3b_hdr_size);
AEAD_STATIC_ASSERT(sizeof(sm3b_lane) == AEAD_SM3B_LANE_BYTES, sm3b_lane_size);
AEAD_STATIC_ASSERT(AEAD_SM3B_END <= AEAD_SM3_BATCH_CTX_BYTES, sm3b_ctx_fits);

static int sm3b_hdr_valid(const aead_sm3_batch_ctx *ctx, uint32_t *n_lanes,
                          uint32_t *state)
{
    sm3b_hdr h;

    sm3b_hdr_load(&h, ctx->opaque);

    if (h.magic != AEAD_SM3B_MAGIC) {
        return 0;
    }
    *n_lanes = h.n_lanes;
    *state = h.state;
    return 1;
}

static uint8_t *sm3b_lane_at(aead_sm3_batch_ctx *ctx, size_t lane)
{
    return ctx->opaque + AEAD_SM3B_HDR_BYTES + lane * AEAD_SM3B_LANE_BYTES;
}

aead_status aead_sm3_batch_init(aead_sm3_batch_ctx *ctx, size_t n)
{
    sm3b_hdr h;
    sm3b_lane L;
    size_t i;
    unsigned w;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (n == 0u || n > AEAD_SM3_BATCH_MAX) {
        return AEAD_ERR_INVALID_ARG;
    }

    aead_secure_zero(ctx->opaque, AEAD_SM3_BATCH_CTX_BYTES);
    memset(&h, 0, sizeof(h));
    h.magic = AEAD_SM3B_MAGIC;
    h.n_lanes = (uint32_t)n;
    h.state = AEAD_SM3B_ABSORB;
    sm3b_hdr_store(ctx->opaque, &h);

    memset(&L, 0, sizeof(L));
    for (w = 0u; w < 8u; w++) {
        L.state[w] = g_sm3b_iv[w];
    }
    L.bits = 0u;
    L.buflen = 0u;
    L.done = 0u;
    for (i = 0u; i < n; i++) {
        sm3b_lane_store(sm3b_lane_at(ctx, i), &L);
    }
    return AEAD_OK;
}

aead_status aead_sm3_batch_update(aead_sm3_batch_ctx *ctx, size_t lane,
                                  const uint8_t *data, size_t len)
{
    sm3b_lane L;
    uint32_t n_lanes;
    uint32_t state;
    size_t buffered;

    if (ctx == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!sm3b_hdr_valid(ctx, &n_lanes, &state)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (state != AEAD_SM3B_ABSORB) {
        return AEAD_ERR_STATE;
    }
    if (lane >= n_lanes) {
        return AEAD_ERR_INVALID_ARG;
    }
    if (data == NULL && len != 0u) {
        return AEAD_ERR_NULL_PTR;
    }

    sm3b_lane_load(&L, sm3b_lane_at(ctx, lane));
    if (L.done != 0u) {
        return AEAD_ERR_STATE;
    }

    buffered = L.buflen;
    if (buffered != 0u && len != 0u) {
        size_t take = AEAD_SM3B_BLOCK - buffered;

        if (take > len) {
            take = len;
        }
        memcpy(L.buf + buffered, data, take);
        buffered += take;
        data += take;
        len -= take;
        L.bits += (uint64_t)take * 8u;
        L.buflen = (uint32_t)buffered;
        if (buffered == AEAD_SM3B_BLOCK) {
            aead_sm3_compress(L.state, L.buf);
            L.buflen = 0u;
        }
    }
    while (len >= AEAD_SM3B_BLOCK) {
        aead_sm3_compress(L.state, data);
        data += AEAD_SM3B_BLOCK;
        len -= AEAD_SM3B_BLOCK;
        L.bits += 512u;
    }
    if (len != 0u) {
        memcpy(L.buf, data, len);
        L.buflen = (uint32_t)len;
        L.bits += (uint64_t)len * 8u;
    }
    sm3b_lane_store(sm3b_lane_at(ctx, lane), &L);
    return AEAD_OK;
}

aead_status aead_sm3_batch_final(aead_sm3_batch_ctx *ctx, size_t lane,
                                 uint8_t out[32])
{
    sm3b_lane L;
    uint32_t n_lanes;
    uint32_t state;
    uint32_t buffered;
    unsigned w;

    if (ctx == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (!sm3b_hdr_valid(ctx, &n_lanes, &state)) {
        return AEAD_ERR_CTX_CORRUPT;
    }
    if (state != AEAD_SM3B_ABSORB) {
        return AEAD_ERR_STATE;
    }
    if (lane >= n_lanes) {
        return AEAD_ERR_INVALID_ARG;
    }

    sm3b_lane_load(&L, sm3b_lane_at(ctx, lane));
    if (L.done != 0u) {
        return AEAD_ERR_STATE;
    }

    buffered = L.buflen;
    L.buf[buffered] = 0x80u;
    buffered++;
    if (buffered > 56u) {
        while (buffered < AEAD_SM3B_BLOCK) {
            L.buf[buffered] = 0u;
            buffered++;
        }
        aead_sm3_compress(L.state, L.buf);
        buffered = 0u;
    }
    while (buffered < 56u) {
        L.buf[buffered] = 0u;
        buffered++;
    }
    sm3b_store_be64(L.buf + 56, L.bits);
    aead_sm3_compress(L.state, L.buf);

    for (w = 0u; w < 8u; w++) {
        sm3b_store_be32(out + 4u * w, L.state[w]);
    }
    L.done = 1u;
    aead_secure_zero(L.state, sizeof(L.state));
    aead_secure_zero(L.buf, sizeof(L.buf));
    sm3b_lane_store(sm3b_lane_at(ctx, lane), &L);
    return AEAD_OK;
}

void aead_sm3_batch_clear(aead_sm3_batch_ctx *ctx)
{
    if (ctx == NULL) {
        return;
    }
    aead_secure_zero(ctx->opaque, AEAD_SM3_BATCH_CTX_BYTES);
}
