/*
 * test_xts_backend_parity.c -- prove every accelerated XTS backend produces the
 * same bytes as the portable path, at every size class that matters.
 *
 * Why this exists: the bulk XTS kernel (xts_vaes512.c) was added to fix a 22.5x
 * performance defect, and it processes eight blocks per VAES group with a
 * vectorised tweak walk.  Both the group size and the tweak arithmetic are easy
 * to get subtly wrong, and a wrong tweak still round-trips -- only a byte-exact
 * comparison against another implementation catches it.  This test therefore
 * compares accelerated backends against the portable kernel rather than
 * checking round-trip.
 *
 * The portable path is also the reference for the tweak byte order: IEEE 1619
 * encodes the tweak as a 128-bit LITTLE-endian integer, the opposite of the
 * big-endian dbl() that CMAC/OCB use.  Getting that backwards round-trips and
 * fails every CAVP vector.
 */
#include "runner.h"

#include <aead/aead.h>
#include <aead/aead_cpu.h>
#include <aead/aead_modes.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Sizes chosen to exercise: no full group (16..127), exactly one group (128,
 * 256), a group plus a sub-group tail, many groups, and the ciphertext-stealing
 * path (any length not a multiple of 16). */
static const size_t k_sizes[] = {
    16u, 17u, 31u, 32u, 33u, 48u, 63u, 64u, 80u, 96u,
    112u, 127u, 128u, 129u, 143u, 144u, 255u, 256u, 257u,
    272u, 384u, 512u, 1008u, 1024u, 1025u, 4096u, 65536u
};

static const aead_backend k_backends[] = {
    AEAD_BACKEND_AESNI, AEAD_BACKEND_AVX2, AEAD_BACKEND_VAES,
    AEAD_BACKEND_AVX512, AEAD_BACKEND_GFNI,
    /* SP157: the AArch64 bulk kernel (src/arm/xts_ce.c) was absent from this
     * list, so no build ever compared aead_xts_ce_bulk() against the portable
     * path.  The list is compiled on every target; aead_backend_available()
     * below skips it where it does not exist. */
    AEAD_BACKEND_NEON
};

/* Run one data unit through XTS with a fixed backend. */
static aead_status xts_run(aead_backend b, int decrypt, uint64_t unit,
                           const uint8_t *in, size_t len, uint8_t *out,
                           const uint8_t key[32])
{
    aead_key k1, k2;
    aead_xts_ctx ctx;
    size_t outl = 0u;
    size_t total = 0u;
    aead_status st;

    if (aead_key_init_ex(&k1, AEAD_CIPHER_AES_128, key, 16u, b) != AEAD_OK) {
        return AEAD_ERR_INTERNAL;
    }
    if (aead_key_init_ex(&k2, AEAD_CIPHER_AES_128, key + 16u, 16u, b)
        != AEAD_OK) {
        aead_key_clear(&k1);
        return AEAD_ERR_INTERNAL;
    }
    st = aead_xts_init(&ctx, &k1, &k2,
                       decrypt ? AEAD_DECRYPT : AEAD_ENCRYPT,
                       unit, 0u, len, AEAD_FLAG_NONE);
    if (st == AEAD_OK) {
        st = aead_xts_update(&ctx, in, len, out, len, &outl);
        total = outl;
    }
    if (st == AEAD_OK) {
        st = aead_xts_final(&ctx, out + total, len - total, &outl);
    }
    aead_key_clear(&k1);
    aead_key_clear(&k2);
    return st;
}

static uint8_t g_key[32];
static uint8_t g_plain[65536];
static uint8_t g_want[65536];
static uint8_t g_got[65536];
static uint8_t g_back[65536];

AEAD_TEST(xts_backend_parity)
{
    size_t s;
    size_t b;
    size_t i;

    for (i = 0u; i < sizeof(g_key); i++) {
        g_key[i] = (uint8_t)(0x3c + 7u * i);
    }
    for (i = 0u; i < sizeof(g_plain); i++) {
        g_plain[i] = (uint8_t)(i * 31u + 5u);
    }

    for (s = 0u; s < sizeof(k_sizes) / sizeof(k_sizes[0]); s++) {
        size_t len = k_sizes[s];
        uint64_t unit = 0x0123456789abcdefull;

        AEAD_CHECK(xts_run(AEAD_BACKEND_SOFT, 0, unit, g_plain, len, g_want,
                           g_key) == AEAD_OK);

        for (b = 0u; b < sizeof(k_backends) / sizeof(k_backends[0]); b++) {
            aead_backend be = k_backends[b];

            if (aead_backend_compiled(be) == 0 ||
                aead_backend_available(be) == 0) {
                continue;
            }
            /* A global AEAD_FORCE_BACKEND override applies to every context
             * (aead_dispatch.c: a requested backend that differs from the
             * force is refused, never silently replaced).  Honour it the same
             * way the parity loops in test_aead_backend_parity.c do, so the
             * test stays valid when the matrix runs with a forced backend. */
            if (aead_backend_forced() != AEAD_BACKEND_AUTO &&
                aead_backend_forced() != be) {
                continue;
            }
            /* Encrypt: must match the portable ciphertext byte for byte. */
            AEAD_CHECK_MSG(xts_run(be, 0, unit, g_plain, len, g_got, g_key)
                           == AEAD_OK, "accelerated XTS encrypt failed");
            AEAD_CHECK_MSG(memcmp(g_got, g_want, len) == 0,
                           "accelerated XTS ciphertext differs from portable");
            /* And it must decrypt its own output. */
            AEAD_CHECK_MSG(xts_run(be, 1, unit, g_got, len, g_back, g_key)
                           == AEAD_OK, "accelerated XTS decrypt failed");
            AEAD_CHECK_MSG(memcmp(g_back, g_plain, len) == 0,
                           "accelerated XTS decrypt mismatch");
        }

        /* Portable decrypt of the portable ciphertext. */
        AEAD_CHECK(xts_run(AEAD_BACKEND_SOFT, 1, unit, g_want, len, g_back,
                           g_key) == AEAD_OK);
        AEAD_CHECK(memcmp(g_back, g_plain, len) == 0);
    }
}

/* The tweak must differ per data unit; a backend that ignored the unit index
 * would still pass a single-unit round trip. */
AEAD_TEST(xts_unit_index_changes_ciphertext)
{
    size_t i;
    aead_backend forced = aead_backend_forced();

    for (i = 0u; i < sizeof(g_key); i++) {
        g_key[i] = (uint8_t)(0x91 + 3u * i);
    }
    for (i = 0u; i < 256u; i++) {
        g_plain[i] = (uint8_t)i;
    }
    if (forced != AEAD_BACKEND_AUTO) {
        /* The forced backend is the only one a context can latch, so a
         * data-unit comparison would be vacuous (or refused) here. */
        return;
    }
    AEAD_CHECK(xts_run(AEAD_BACKEND_AUTO, 0, 0u, g_plain, 256u, g_want, g_key)
               == AEAD_OK);
    AEAD_CHECK(xts_run(AEAD_BACKEND_AUTO, 0, 1u, g_plain, 256u, g_got, g_key)
               == AEAD_OK);
    AEAD_CHECK_MSG(memcmp(g_want, g_got, 256u) != 0,
                   "XTS ignored the data unit index");
}
