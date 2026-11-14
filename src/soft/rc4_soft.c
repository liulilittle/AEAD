/*
 * rc4_soft.c -- RC4 stream cipher.
 *
 * DEPRECATED AND INSECURE.  Compatibility only; see aead_rc4.h.  This file is
 * named aead_rc4_* on every public symbol and is never called by any default
 * library path.
 *
 * Copyright waived (CC0-1.0).
 */
#include <aead/aead.h>
#include <aead/aead_rc4.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static void rc4_ksa(aead_rc4_ctx *ctx, const uint8_t *key, size_t key_len)
{
    uint32_t i;
    uint32_t j = 0u;

    for (i = 0u; i < 256u; i++) {
        ctx->s[i] = (uint8_t)i;
    }
    for (i = 0u; i < 256u; i++) {
        uint8_t t;

        j = (j + (uint32_t)ctx->s[i] + (uint32_t)key[i % key_len]) & 0xffu;
        t = ctx->s[i];
        ctx->s[i] = ctx->s[j];
        ctx->s[j] = t;
    }
    ctx->i = 0u;
    ctx->j = 0u;
}

static uint8_t rc4_byte(aead_rc4_ctx *ctx)
{
    uint8_t t;

    ctx->i = (uint8_t)(ctx->i + 1u);
    ctx->j = (uint8_t)(ctx->j + ctx->s[ctx->i]);
    t = ctx->s[ctx->i];
    ctx->s[ctx->i] = ctx->s[ctx->j];
    ctx->s[ctx->j] = t;
    return ctx->s[(uint8_t)(ctx->s[ctx->i] + ctx->s[ctx->j])];
}

aead_status aead_rc4_init(aead_rc4_ctx *ctx, const uint8_t *key,
                          size_t key_len)
{
    return aead_rc4_init_drop(ctx, key, key_len, 0u);
}

aead_status aead_rc4_init_drop(aead_rc4_ctx *ctx, const uint8_t *key,
                               size_t key_len, uint32_t drop)
{
    uint32_t i;

    if (ctx == NULL || key == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (key_len == 0u || key_len > AEAD_RC4_MAX_KEY_BYTES) {
        return AEAD_ERR_KEY_LEN;
    }
    rc4_ksa(ctx, key, key_len);
    for (i = 0u; i < drop; i++) {
        (void)rc4_byte(ctx);
    }
    return AEAD_OK;
}

aead_status aead_rc4_crypt(aead_rc4_ctx *ctx, const uint8_t *in, size_t len,
                           uint8_t *out)
{
    size_t i;

    if (ctx == NULL || in == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (in != out && aead_ranges_overlap(in, len, out, len)) {
        return AEAD_ERR_OVERLAP;
    }
    for (i = 0u; i < len; i++) {
        out[i] = (uint8_t)(in[i] ^ rc4_byte(ctx));
    }
    return AEAD_OK;
}

aead_status aead_rc4_keystream(aead_rc4_ctx *ctx, uint8_t *out, size_t len)
{
    size_t i;

    if (ctx == NULL || out == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    for (i = 0u; i < len; i++) {
        out[i] = rc4_byte(ctx);
    }
    return AEAD_OK;
}

void aead_rc4_clear(aead_rc4_ctx *ctx)
{
    if (ctx != NULL) {
        aead_secure_zero(ctx, sizeof(*ctx));
    }
}

aead_status aead_rc4(const uint8_t *key, size_t key_len, uint32_t drop,
                     const uint8_t *in, size_t len, uint8_t *out)
{
    aead_rc4_ctx ctx;
    aead_status st;

    st = aead_rc4_init_drop(&ctx, key, key_len, drop);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_rc4_crypt(&ctx, in, len, out);
    aead_rc4_clear(&ctx);
    return st;
}
