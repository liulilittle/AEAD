/*
 * aead_version.c -- version, ABI revision, capability bits and the published
 * size table check.
 *
 * aead_check_abi() is the single startup guard the public header promises: it
 * compares the runtime ABI revision and every published AEAD_*_BYTES against
 * the library's own table, so a caller that was compiled against a different
 * header fails once, loudly, instead of corrupting memory later.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_internal.h"
#include "aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Version                                                             */
/* ------------------------------------------------------------------ */

uint32_t aead_version_number(void)
{
    return (uint32_t)AEAD_VERSION_NUMBER;
}

uint32_t aead_abi_version(void)
{
    return (uint32_t)AEAD_ABI_VERSION;
}

/* ------------------------------------------------------------------ */
/* ABI check                                                           */
/* ------------------------------------------------------------------ */

/*
 * Every published context size, keyed by its aead_ctx_kind.  A mismatch here
 * means the caller's header and this library disagree about the layout, which
 * is exactly what AEAD_ERR_ABI_MISMATCH reports.
 */
static int aead_size_table_ok(void)
{
    static const struct {
        aead_ctx_kind kind;
        size_t        bytes;
    } table[] = {
        { AEAD_CTX_KIND_KEY,          AEAD_KEY_BYTES },
        { AEAD_CTX_KIND_SIV_KEY,      AEAD_SIV_KEY_BYTES },
        { AEAD_CTX_KIND_STREAM,       AEAD_STREAM_CTX_BYTES },
        { AEAD_CTX_KIND_XTS,          AEAD_XTS_CTX_BYTES },
        { AEAD_CTX_KIND_CMAC,         AEAD_CMAC_CTX_BYTES },
        { AEAD_CTX_KIND_GHASH,        AEAD_GHASH_CTX_BYTES },
        { AEAD_CTX_KIND_POLYVAL,      AEAD_POLYVAL_CTX_BYTES },
        { AEAD_CTX_KIND_CHACHA20,     AEAD_CHACHA20_CTX_BYTES },
        { AEAD_CTX_KIND_POLY1305,     AEAD_POLY1305_CTX_BYTES },
        { AEAD_CTX_KIND_SHA256,       AEAD_SHA256_CTX_BYTES },
        { AEAD_CTX_KIND_HMAC_SHA256,  AEAD_HMAC_SHA256_CTX_BYTES },
        { AEAD_CTX_KIND_HKDF_SHA256,  AEAD_HKDF_SHA256_CTX_BYTES },
        { AEAD_CTX_KIND_GCM_STREAM,   AEAD_GCM_STREAM_BYTES },
        { AEAD_CTX_KIND_CCM_STREAM,   AEAD_CCM_STREAM_BYTES },
        { AEAD_CTX_KIND_EAX_STREAM,   AEAD_EAX_STREAM_BYTES },
        { AEAD_CTX_KIND_OCB_STREAM,   AEAD_OCB_STREAM_BYTES },
        { AEAD_CTX_KIND_CCP_STREAM,   AEAD_CCP_STREAM_BYTES },
        { AEAD_CTX_KIND_ANY_STREAM,   AEAD_ANY_STREAM_BYTES }
    };
    size_t i;

    for (i = 0u; i < sizeof(table) / sizeof(table[0]); i++) {
        if (aead_ctx_bytes(table[i].kind) != table[i].bytes) {
            return 0;
        }
    }
    return 1;
}

aead_status aead_check_abi(void)
{
    if (aead_abi_version() != (uint32_t)AEAD_ABI_VERSION) {
        return AEAD_ERR_ABI_MISMATCH;
    }
    /* The aead_hdr size is asserted at compile time in aead_internal.h
     * (hdr_is_16).  Re-checking sizeof() against the same constant here makes
     * the condition constant, which MSVC /W4 reports as C4127 and /WX turns
     * into an error on the CMake path. */
    if (!aead_size_table_ok()) {
        return AEAD_ERR_ABI_MISMATCH;
    }
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Capability bits                                                     */
/* ------------------------------------------------------------------ */

/*
 * A bit means "this build contains the capability".  SIMD is set only when an
 * accelerated kernel table is actually compiled in, which a default build of
 * this tree does not have; reporting it unconditionally would be a lie.
 */
uint32_t aead_features(void)
{
    uint32_t f = 0u;

    f |= (uint32_t)AEAD_FEATURE_AES;
    f |= (uint32_t)AEAD_FEATURE_SM4;
    f |= (uint32_t)AEAD_FEATURE_CHACHA20;
    f |= (uint32_t)AEAD_FEATURE_XTS;
    f |= (uint32_t)AEAD_FEATURE_GCM;
    f |= (uint32_t)AEAD_FEATURE_CCM;
    f |= (uint32_t)AEAD_FEATURE_EAX;
    f |= (uint32_t)AEAD_FEATURE_OCB;
    f |= (uint32_t)AEAD_FEATURE_SIV;
    f |= (uint32_t)AEAD_FEATURE_GCM_SIV;
    f |= (uint32_t)AEAD_FEATURE_SHA256;
    f |= (uint32_t)AEAD_FEATURE_HKDF;

    if (aead_backend_has_table(AEAD_BACKEND_AESNI) ||
        aead_backend_has_table(AEAD_BACKEND_AVX2) ||
        aead_backend_has_table(AEAD_BACKEND_VAES) ||
        aead_backend_has_table(AEAD_BACKEND_AVX512) ||
        aead_backend_has_table(AEAD_BACKEND_GFNI) ||
        aead_backend_has_table(AEAD_BACKEND_NEON)) {
        f |= (uint32_t)AEAD_FEATURE_SIMD;
    }
    return f;
}
