/*
 * aead_modes_oneshot.c -- the one-shot wrappers declared in aead_modes.h.
 *
 * There is exactly ONE implementation of every mode in this library: the
 * streaming layer in aead_stream.c.  These functions are thin init/update/final
 * drivers, so a one-shot call and a fragmented stream call can never diverge
 * (the alternative -- a second, "optimised" bulk path -- is how a library ends
 * up with two behaviours for one algorithm).
 *
 * Padding follows the public contract: ECB and CBC add PKCS#7 unless the
 * generic dispatcher is called with AEAD_FLAG_NO_PADDING, in which case the
 * length must already be a multiple of 16.  CFB128/OFB/CTR never pad.
 *
 * Copyright waived (CC0-1.0).
 */
#include "../core/aead_internal.h"
#include "../core/aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Common driver                                                       */
/* ------------------------------------------------------------------ */

static int oneshot_padded(aead_mode mode, uint32_t flags)
{
    return (mode == AEAD_MODE_ECB || mode == AEAD_MODE_CBC) &&
           (flags & AEAD_FLAG_NO_PADDING) == 0u;
}

static aead_status oneshot_run(aead_mode mode, aead_dir dir,
                               const aead_key *key,
                               const uint8_t *iv, size_t iv_len,
                               const uint8_t *in, size_t len,
                               uint8_t *out, size_t out_cap, size_t *out_len,
                               uint32_t flags)
{
    aead_stream_ctx ctx;
    aead_status st;
    size_t produced = 0u;
    size_t tail = 0u;
    size_t need;

    if (out_len == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    *out_len = 0u;

    /*
     * Padded ECB/CBC encryption needs room for one extra block (the padding);
     * padded decryption never grows.  Check the capacity up front so nothing
     * is written before an obvious capacity error is reported.
     */
    need = len;
    if (oneshot_padded(mode, flags) && dir == AEAD_ENCRYPT) {
        if (need > (~(size_t)0) - 16u) {
            return AEAD_ERR_BUFFER_TOO_SMALL;
        }
        need += 16u;
    }
    if (out_cap < need) {
        return AEAD_ERR_BUFFER_TOO_SMALL;
    }
    if (len != 0u && (in == NULL || out == NULL)) {
        return AEAD_ERR_NULL_PTR;
    }
    if (out == NULL && need != 0u) {
        return AEAD_ERR_NULL_PTR;
    }

    st = aead_stream_init(&ctx, key, mode, dir, iv, iv_len, flags);
    if (st != AEAD_OK) {
        return st;
    }
    st = aead_stream_update(&ctx, in, len, out, out_cap, &produced);
    if (st == AEAD_OK) {
        st = aead_stream_final(&ctx, (out == NULL) ? NULL : out + produced,
                               out_cap - produced, &tail);
    }
    aead_stream_clear(&ctx);
    if (st == AEAD_ERR_AUTH_FAILED) {
        /*
         * Invariant I9: a one-shot decrypt that fails authentication zeroises
         * the caller's WHOLE out buffer, not just the part this call had not
         * reached yet.  Streaming already released everything except the last
         * block, so the driver has to wipe it.
         */
        aead_secure_zero(out, out_cap);
        return st;
    }
    if (st == AEAD_OK) {
        *out_len = produced + tail;
    }
    return st;
}

/* ------------------------------------------------------------------ */
/* Fixed-mode wrappers                                                 */
/* ------------------------------------------------------------------ */

aead_status aead_ecb_encrypt(const aead_key *key,
                             const uint8_t *iv, size_t iv_len,
                             const uint8_t *in, size_t len,
                             uint8_t *out, size_t out_cap, size_t *out_len)
{
    return oneshot_run(AEAD_MODE_ECB, AEAD_ENCRYPT, key, iv, iv_len,
                       in, len, out, out_cap, out_len, AEAD_FLAG_NONE);
}

aead_status aead_ecb_decrypt(const aead_key *key,
                             const uint8_t *iv, size_t iv_len,
                             const uint8_t *in, size_t len,
                             uint8_t *out, size_t out_cap, size_t *out_len)
{
    return oneshot_run(AEAD_MODE_ECB, AEAD_DECRYPT, key, iv, iv_len,
                       in, len, out, out_cap, out_len, AEAD_FLAG_NONE);
}

aead_status aead_cbc_encrypt(const aead_key *key,
                             const uint8_t *iv, size_t iv_len,
                             const uint8_t *in, size_t len,
                             uint8_t *out, size_t out_cap, size_t *out_len)
{
    return oneshot_run(AEAD_MODE_CBC, AEAD_ENCRYPT, key, iv, iv_len,
                       in, len, out, out_cap, out_len, AEAD_FLAG_NONE);
}

aead_status aead_cbc_decrypt(const aead_key *key,
                             const uint8_t *iv, size_t iv_len,
                             const uint8_t *in, size_t len,
                             uint8_t *out, size_t out_cap, size_t *out_len)
{
    return oneshot_run(AEAD_MODE_CBC, AEAD_DECRYPT, key, iv, iv_len,
                       in, len, out, out_cap, out_len, AEAD_FLAG_NONE);
}

aead_status aead_cfb128_encrypt(const aead_key *key,
                                const uint8_t *iv, size_t iv_len,
                                const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len)
{
    return oneshot_run(AEAD_MODE_CFB128, AEAD_ENCRYPT, key, iv, iv_len,
                       in, len, out, out_cap, out_len, AEAD_FLAG_NONE);
}

aead_status aead_cfb128_decrypt(const aead_key *key,
                                const uint8_t *iv, size_t iv_len,
                                const uint8_t *in, size_t len,
                                uint8_t *out, size_t out_cap, size_t *out_len)
{
    return oneshot_run(AEAD_MODE_CFB128, AEAD_DECRYPT, key, iv, iv_len,
                       in, len, out, out_cap, out_len, AEAD_FLAG_NONE);
}

aead_status aead_ofb_crypt(const aead_key *key,
                           const uint8_t *iv, size_t iv_len,
                           const uint8_t *in, size_t len,
                           uint8_t *out, size_t out_cap, size_t *out_len)
{
    /* OFB keystream generation is direction independent; the direction is
     * latched as ENCRYPT for uniformity and does not affect the bytes. */
    return oneshot_run(AEAD_MODE_OFB, AEAD_ENCRYPT, key, iv, iv_len,
                       in, len, out, out_cap, out_len, AEAD_FLAG_NONE);
}

aead_status aead_ctr_crypt(const aead_key *key,
                           const uint8_t *iv, size_t iv_len,
                           const uint8_t *in, size_t len,
                           uint8_t *out, size_t out_cap, size_t *out_len)
{
    return oneshot_run(AEAD_MODE_CTR, AEAD_ENCRYPT, key, iv, iv_len,
                       in, len, out, out_cap, out_len, AEAD_FLAG_NONE);
}

/* ------------------------------------------------------------------ */
/* Generic dispatcher                                                  */
/* ------------------------------------------------------------------ */

aead_status aead_mode_oneshot(aead_mode mode, aead_dir dir,
                              const aead_key *key,
                              const uint8_t *iv, size_t iv_len,
                              const uint8_t *in, size_t len,
                              uint8_t *out, size_t out_cap, size_t *out_len,
                              uint32_t flags)
{
    switch (mode) {
    case AEAD_MODE_ECB:
    case AEAD_MODE_CBC:
    case AEAD_MODE_CFB128:
    case AEAD_MODE_OFB:
    case AEAD_MODE_CTR:
        return oneshot_run(mode, dir, key, iv, iv_len, in, len,
                           out, out_cap, out_len, flags);
    default:
        /* XTS has its own API (a unit length is required up front) and the
         * AEAD constructions live in aead_aead.h. */
        return AEAD_ERR_NOT_SUPPORTED;
    }
}
