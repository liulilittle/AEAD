/*
 * aead_init.c -- optional explicit initialisation and the algorithm registry.
 *
 * aead_init() is the deterministic point at which a caller can pay the CPUID
 * cost and observe a self-test failure before any key is handled.  It is
 * idempotent and safe to call concurrently; the state word is published with
 * the same CAS + release/acquire discipline aead_cpu.c uses.
 *
 * The registry is a compile-time table of (cipher, mode) pairs.  Its order is
 * append-only within a major version (aead.h), so an index obtained from
 * aead_alg_get() keeps its meaning across minor releases.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_internal.h"
#include "aead_atomic.h"
#include "aead_soft_internal.h"

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Portable atomics (C99 has none; same policy as aead_cpu.c)           */
/* ------------------------------------------------------------------ */


#define AEAD_INIT_UNINIT 0u
#define AEAD_INIT_BUSY   1u
#define AEAD_INIT_OK     2u
#define AEAD_INIT_FAIL   3u

static uint32_t g_init_state = AEAD_INIT_UNINIT;

/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

aead_status aead_init(void)
{
    uint32_t state = aead_atomic_load_u32(&g_init_state);
    aead_status st;
    aead_backend best;

    if (state == AEAD_INIT_OK) {
        return AEAD_OK;
    }
    if (state == AEAD_INIT_FAIL) {
        return AEAD_ERR_INTERNAL;
    }

    if (aead_atomic_cas_u32(&g_init_state, AEAD_INIT_UNINIT, AEAD_INIT_BUSY)) {
        /* CPU detection is itself idempotent and thread-safe. */
        st = aead_cpu_init();
        if (st == AEAD_OK) {
            best = aead_backend_best();
            st = aead_backend_selftest(best);
        }
        if (st == AEAD_ERR_NOT_SUPPORTED) {
            /* A backend with no KAT table of its own is not a failure of the
             * library: SOFT is always present and always self-tested. */
            st = aead_backend_selftest(AEAD_BACKEND_SOFT);
        }
        if (st != AEAD_OK) {
            aead_atomic_store_u32(&g_init_state, AEAD_INIT_FAIL);
            return AEAD_ERR_INTERNAL;
        }
        aead_atomic_store_u32(&g_init_state, AEAD_INIT_OK);
        return AEAD_OK;
    }

    /* Another thread is initialising.  The window is bounded (CPUID plus one
     * AES block), so a spin on the published state is enough. */
    while (aead_atomic_load_u32(&g_init_state) == AEAD_INIT_BUSY) {
        /* nothing */
    }
    state = aead_atomic_load_u32(&g_init_state);
    return state == AEAD_INIT_OK ? AEAD_OK : AEAD_ERR_INTERNAL;
}

aead_status aead_selftest_all(void)
{
    static const aead_backend order[] = {
        AEAD_BACKEND_SOFT,
        AEAD_BACKEND_AESNI,
        AEAD_BACKEND_AVX2,
        AEAD_BACKEND_VAES,
        AEAD_BACKEND_AVX512,
        AEAD_BACKEND_GFNI,
        AEAD_BACKEND_NEON,
        AEAD_BACKEND_RISCV64,
        AEAD_BACKEND_PPC64LE,
        AEAD_BACKEND_S390X,
        AEAD_BACKEND_MIPS64,
        AEAD_BACKEND_LOONGARCH
    };
    size_t i;
    int ran = 0;

    for (i = 0u; i < sizeof(order) / sizeof(order[0]); i++) {
        aead_backend b = order[i];

        if (!aead_backend_compiled(b) || !aead_backend_available(b)) {
            continue;
        }
        ran = 1;
        if (aead_backend_selftest(b) != AEAD_OK) {
            return AEAD_ERR_INTERNAL;
        }
    }
    /* SOFT is compiled in and always available, so `ran` is always 1; the
     * guard keeps the function honest if that ever stops being true. */
    return ran != 0 ? AEAD_OK : AEAD_ERR_NOT_SUPPORTED;
}

/* ------------------------------------------------------------------ */
/* Algorithm registry                                                  */
/* ------------------------------------------------------------------ */

#define AEAD_ALG_FLAGS_COMMON \
    ((uint32_t)AEAD_ALG_AEAD | (uint32_t)AEAD_ALG_ONE_SHOT \
     | (uint32_t)AEAD_ALG_STREAMING | (uint32_t)AEAD_ALG_IN_PLACE)

#define AEAD_ALG_FLAGS_GCM \
    (AEAD_ALG_FLAGS_COMMON | (uint32_t)AEAD_ALG_VAR_TAG \
     | (uint32_t)AEAD_ALG_VAR_NONCE)

#define AEAD_ALG_FLAGS_CCM \
    (AEAD_ALG_FLAGS_COMMON | (uint32_t)AEAD_ALG_VAR_TAG \
     | (uint32_t)AEAD_ALG_VAR_NONCE)

#define AEAD_ALG_FLAGS_EAX \
    (AEAD_ALG_FLAGS_COMMON | (uint32_t)AEAD_ALG_VAR_TAG \
     | (uint32_t)AEAD_ALG_VAR_NONCE)

#define AEAD_ALG_FLAGS_OCB \
    (AEAD_ALG_FLAGS_COMMON | (uint32_t)AEAD_ALG_VAR_TAG \
     | (uint32_t)AEAD_ALG_VAR_NONCE)

#define AEAD_ALG_FLAGS_SIV \
    ((uint32_t)AEAD_ALG_AEAD | (uint32_t)AEAD_ALG_ONE_SHOT \
     | (uint32_t)AEAD_ALG_IN_PLACE | (uint32_t)AEAD_ALG_VAR_NONCE \
     | (uint32_t)AEAD_ALG_DETERMINISTIC | (uint32_t)AEAD_ALG_TWO_KEY)

#define AEAD_ALG_FLAGS_GCM_SIV \
    ((uint32_t)AEAD_ALG_AEAD | (uint32_t)AEAD_ALG_ONE_SHOT \
     | (uint32_t)AEAD_ALG_IN_PLACE | (uint32_t)AEAD_ALG_TWO_KEY)

#define AEAD_ALG_FLAGS_CCP \
    (AEAD_ALG_FLAGS_COMMON | (uint32_t)AEAD_ALG_RAW_KEY)

/*
 * (cipher, mode) pairs this build actually offers.  APPEND ONLY: a new pair
 * goes at the end so existing indices keep their meaning (aead.h).
 */
static const aead_alg_info g_algs[] = {
    /* AES-GCM: 128/192/256 */
    { AEAD_CIPHER_AES_128, AEAD_MODE_GCM, "AES-128-GCM", 16u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_GCM },
    { AEAD_CIPHER_AES_192, AEAD_MODE_GCM, "AES-192-GCM", 24u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_GCM },
    { AEAD_CIPHER_AES_256, AEAD_MODE_GCM, "AES-256-GCM", 32u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_GCM },

    /* AES-CCM */
    { AEAD_CIPHER_AES_128, AEAD_MODE_CCM, "AES-128-CCM", 16u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_CCM },
    { AEAD_CIPHER_AES_192, AEAD_MODE_CCM, "AES-192-CCM", 24u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_CCM },
    { AEAD_CIPHER_AES_256, AEAD_MODE_CCM, "AES-256-CCM", 32u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_CCM },

    /* AES-EAX */
    { AEAD_CIPHER_AES_128, AEAD_MODE_EAX, "AES-128-EAX", 16u, 16u, 16u, 16u,
      AEAD_ALG_FLAGS_EAX },
    { AEAD_CIPHER_AES_192, AEAD_MODE_EAX, "AES-192-EAX", 24u, 16u, 16u, 16u,
      AEAD_ALG_FLAGS_EAX },
    { AEAD_CIPHER_AES_256, AEAD_MODE_EAX, "AES-256-EAX", 32u, 16u, 16u, 16u,
      AEAD_ALG_FLAGS_EAX },

    /* AES-OCB */
    { AEAD_CIPHER_AES_128, AEAD_MODE_OCB, "AES-128-OCB", 16u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_OCB },
    { AEAD_CIPHER_AES_192, AEAD_MODE_OCB, "AES-192-OCB", 24u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_OCB },
    { AEAD_CIPHER_AES_256, AEAD_MODE_OCB, "AES-256-OCB", 32u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_OCB },

    /* AES-SIV (two keys, key_len is 2x the cipher key) */
    { AEAD_CIPHER_AES_128, AEAD_MODE_SIV, "AES-128-SIV", 32u, 0u, 16u, 16u,
      AEAD_ALG_FLAGS_SIV },
    { AEAD_CIPHER_AES_192, AEAD_MODE_SIV, "AES-192-SIV", 48u, 0u, 16u, 16u,
      AEAD_ALG_FLAGS_SIV },
    { AEAD_CIPHER_AES_256, AEAD_MODE_SIV, "AES-256-SIV", 64u, 0u, 16u, 16u,
      AEAD_ALG_FLAGS_SIV },

    /* AES-GCM-SIV (RFC 8452 defines AES-128 and AES-256 only) */
    { AEAD_CIPHER_AES_128, AEAD_MODE_GCM_SIV, "AES-128-GCM-SIV", 32u, 12u, 16u,
      16u, AEAD_ALG_FLAGS_GCM_SIV },
    { AEAD_CIPHER_AES_256, AEAD_MODE_GCM_SIV, "AES-256-GCM-SIV", 64u, 12u, 16u,
      16u, AEAD_ALG_FLAGS_GCM_SIV },

    /* SM4-GCM / SM4-CCM */
    { AEAD_CIPHER_SM4, AEAD_MODE_GCM, "SM4-GCM", 16u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_GCM },
    { AEAD_CIPHER_SM4, AEAD_MODE_CCM, "SM4-CCM", 16u, 12u, 16u, 16u,
      AEAD_ALG_FLAGS_CCM },

    /* ChaCha20-Poly1305 family (raw key, no schedule) */
    { AEAD_CIPHER_CHACHA20, AEAD_MODE_CHACHA20_POLY1305,
      "ChaCha20-Poly1305", 32u, 12u, 1u, 16u, AEAD_ALG_FLAGS_CCP },
    { AEAD_CIPHER_CHACHA20, AEAD_MODE_XCHACHA20_POLY1305,
      "XChaCha20-Poly1305", 32u, 24u, 1u, 16u, AEAD_ALG_FLAGS_CCP },

    /* Block modes and XTS/CMAC over AES */
    { AEAD_CIPHER_AES_128, AEAD_MODE_XTS, "AES-128-XTS", 32u, 16u, 16u, 0u,
      (uint32_t)AEAD_ALG_ONE_SHOT | (uint32_t)AEAD_ALG_STREAMING
      | (uint32_t)AEAD_ALG_IN_PLACE | (uint32_t)AEAD_ALG_TWO_KEY },
    { AEAD_CIPHER_AES_256, AEAD_MODE_XTS, "AES-256-XTS", 64u, 16u, 16u, 0u,
      (uint32_t)AEAD_ALG_ONE_SHOT | (uint32_t)AEAD_ALG_STREAMING
      | (uint32_t)AEAD_ALG_IN_PLACE | (uint32_t)AEAD_ALG_TWO_KEY },
    { AEAD_CIPHER_SM4, AEAD_MODE_XTS, "SM4-XTS", 32u, 16u, 16u, 0u,
      (uint32_t)AEAD_ALG_ONE_SHOT | (uint32_t)AEAD_ALG_STREAMING
      | (uint32_t)AEAD_ALG_IN_PLACE | (uint32_t)AEAD_ALG_TWO_KEY },
    { AEAD_CIPHER_AES_128, AEAD_MODE_CMAC, "AES-128-CMAC", 16u, 0u, 16u, 16u,
      (uint32_t)AEAD_ALG_ONE_SHOT | (uint32_t)AEAD_ALG_STREAMING
      | (uint32_t)AEAD_ALG_IN_PLACE | (uint32_t)AEAD_ALG_VAR_TAG },
    { AEAD_CIPHER_SM4, AEAD_MODE_CMAC, "SM4-CMAC", 16u, 0u, 16u, 16u,
      (uint32_t)AEAD_ALG_ONE_SHOT | (uint32_t)AEAD_ALG_STREAMING
      | (uint32_t)AEAD_ALG_IN_PLACE | (uint32_t)AEAD_ALG_VAR_TAG },
    { AEAD_CIPHER_AES_128, AEAD_MODE_CTR, "AES-128-CTR", 16u, 16u, 16u, 0u,
      (uint32_t)AEAD_ALG_ONE_SHOT | (uint32_t)AEAD_ALG_STREAMING
      | (uint32_t)AEAD_ALG_IN_PLACE | (uint32_t)AEAD_ALG_VAR_NONCE },
    { AEAD_CIPHER_SM4, AEAD_MODE_CTR, "SM4-CTR", 16u, 16u, 16u, 0u,
      (uint32_t)AEAD_ALG_ONE_SHOT | (uint32_t)AEAD_ALG_STREAMING
      | (uint32_t)AEAD_ALG_IN_PLACE | (uint32_t)AEAD_ALG_VAR_NONCE },
    { AEAD_CIPHER_AES_128, AEAD_MODE_CBC, "AES-128-CBC", 16u, 16u, 16u, 0u,
      (uint32_t)AEAD_ALG_ONE_SHOT | (uint32_t)AEAD_ALG_STREAMING
      | (uint32_t)AEAD_ALG_IN_PLACE },
    { AEAD_CIPHER_SM4, AEAD_MODE_CBC, "SM4-CBC", 16u, 16u, 16u, 0u,
      (uint32_t)AEAD_ALG_ONE_SHOT | (uint32_t)AEAD_ALG_STREAMING
      | (uint32_t)AEAD_ALG_IN_PLACE }
};

size_t aead_alg_count(void)
{
    return sizeof(g_algs) / sizeof(g_algs[0]);
}

aead_status aead_alg_get(size_t index, aead_alg_info *info)
{
    if (info == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    if (index >= aead_alg_count()) {
        return AEAD_ERR_INVALID_ARG;
    }
    *info = g_algs[index];
    return AEAD_OK;
}

/* ------------------------------------------------------------------ */
/* Name lookup                                                         */
/* ------------------------------------------------------------------ */

static char aead_lower(char c)
{
    if (c >= 'A' && c <= 'Z') {
        return (char)(c - 'A' + 'a');
    }
    return c;
}

/*
 * Separator-insensitive, case-insensitive comparison: '-', '_' and '/' are
 * ignored on both sides, so "AES128-GCM", "AES-128/GCM", "aes_128_gcm" and
 * "AES-128-GCM" all match the registry name.  The header requires the first
 * two spellings explicitly and this covers them without a table of aliases.
 */
static int aead_alg_name_eq(const char *a, const char *b)
{
    for (;;) {
        while (*a == '-' || *a == '_' || *a == '/') {
            a++;
        }
        while (*b == '-' || *b == '_' || *b == '/') {
            b++;
        }
        if (*a == '\0' || *b == '\0') {
            break;
        }
        if (aead_lower(*a) != aead_lower(*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

aead_status aead_alg_find(const char *name, aead_alg_info *info)
{
    size_t i;

    if (name == NULL || info == NULL) {
        return AEAD_ERR_NULL_PTR;
    }
    for (i = 0u; i < aead_alg_count(); i++) {
        if (aead_alg_name_eq(name, g_algs[i].name)) {
            *info = g_algs[i];
            return AEAD_OK;
        }
    }
    return AEAD_ERR_NOT_SUPPORTED;
}
