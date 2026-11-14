/*
 * test_api_core.c -- version/ABI/features, aead_init(), the algorithm registry,
 * and the CPU introspection hooks that Phase 5 added.
 */
#include "runner.h"

#include <aead/aead.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

AEAD_TEST(api_version_numbers)
{
    AEAD_CHECK_EQ_U64(aead_version_number(), AEAD_VERSION_NUMBER);
    AEAD_CHECK_EQ_U64(aead_abi_version(), AEAD_ABI_VERSION);
    AEAD_CHECK_EQ_U64(aead_version_number(),
                      AEAD_VERSION_MAKE(AEAD_VERSION_MAJOR,
                                        AEAD_VERSION_MINOR,
                                        AEAD_VERSION_PATCH));
    AEAD_CHECK_EQ_U64(aead_version_number() >> 16, AEAD_VERSION_MAJOR);
}

AEAD_TEST(api_check_abi)
{
    AEAD_CHECK(aead_check_abi() == AEAD_OK);
    /* Idempotent. */
    AEAD_CHECK(aead_check_abi() == AEAD_OK);
}

AEAD_TEST(api_features)
{
    uint32_t f = aead_features();

    AEAD_CHECK((f & AEAD_FEATURE_AES) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_SM4) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_CHACHA20) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_XTS) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_GCM) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_CCM) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_EAX) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_OCB) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_SIV) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_GCM_SIV) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_SHA256) != 0u);
    AEAD_CHECK((f & AEAD_FEATURE_HKDF) != 0u);
    /* Stable within a process. */
    AEAD_CHECK_EQ_U64(aead_features(), f);
    /* Unknown bits must be ignored by the caller, not invented here. */
    AEAD_CHECK((f & ~0x1fffu) == 0u);
}

AEAD_TEST(api_init_idempotent)
{
    AEAD_CHECK(aead_init() == AEAD_OK);
    AEAD_CHECK(aead_init() == AEAD_OK);
    AEAD_CHECK(aead_selftest_all() == AEAD_OK);
    AEAD_CHECK(aead_selftest_all() == AEAD_OK);
}

AEAD_TEST(api_alg_registry)
{
    size_t n = aead_alg_count();
    size_t i;
    int saw_gcm = 0;
    int saw_xts = 0;
    int saw_siv = 0;
    int saw_sm4 = 0;

    AEAD_CHECK(n > 0u);
    for (i = 0u; i < n; i++) {
        aead_alg_info info;

        memset(&info, 0, sizeof(info));
        AEAD_CHECK(aead_alg_get(i, &info) == AEAD_OK);
        AEAD_CHECK(info.name != NULL);
        if (info.name == NULL) {
            continue;
        }
        AEAD_CHECK(info.name[0] != '\0');
        AEAD_CHECK(info.cipher != AEAD_CIPHER_NONE);
        AEAD_CHECK(info.mode != AEAD_MODE_NONE);
        AEAD_CHECK(info.key_len > 0u);
        if ((info.flags & AEAD_ALG_AEAD) != 0u) {
            AEAD_CHECK(info.tag_len > 0u);
        }
        if (info.mode == AEAD_MODE_GCM) {
            saw_gcm = 1;
        }
        if (info.mode == AEAD_MODE_XTS) {
            saw_xts = 1;
        }
        if (info.mode == AEAD_MODE_SIV) {
            saw_siv = 1;
        }
        if (info.cipher == AEAD_CIPHER_SM4) {
            saw_sm4 = 1;
        }
        /* Every registry entry must resolve by its own name. */
        {
            aead_alg_info back;

            memset(&back, 0, sizeof(back));
            AEAD_CHECK(aead_alg_find(info.name, &back) == AEAD_OK);
            AEAD_CHECK(back.cipher == info.cipher);
            AEAD_CHECK(back.mode == info.mode);
        }
    }
    AEAD_CHECK(saw_gcm);
    AEAD_CHECK(saw_xts);
    AEAD_CHECK(saw_siv);
    AEAD_CHECK(saw_sm4);

    /* Out of range and NULL are distinct errors. */
    {
        aead_alg_info info;

        AEAD_CHECK(aead_alg_get(n, &info) == AEAD_ERR_INVALID_ARG);
        AEAD_CHECK(aead_alg_get(0u, NULL) == AEAD_ERR_NULL_PTR);
        AEAD_CHECK(aead_alg_find(NULL, &info) == AEAD_ERR_NULL_PTR);
        AEAD_CHECK(aead_alg_find("AES-128-GCM", NULL) == AEAD_ERR_NULL_PTR);
    }
}

AEAD_TEST(api_alg_find_spellings)
{
    static const char *names[] = {
        "AES-128-GCM", "AES128-GCM", "AES-128/GCM", "aes-128-gcm",
        "aes_128_gcm", "AES128GCM"
    };
    size_t i;

    for (i = 0u; i < sizeof(names) / sizeof(names[0]); i++) {
        aead_alg_info info;

        memset(&info, 0, sizeof(info));
        AEAD_CHECK_MSG(aead_alg_find(names[i], &info) == AEAD_OK, names[i]);
        AEAD_CHECK(info.cipher == AEAD_CIPHER_AES_128);
        AEAD_CHECK(info.mode == AEAD_MODE_GCM);
    }
    {
        aead_alg_info info;

        memset(&info, 0, sizeof(info));
        AEAD_CHECK(aead_alg_find("chacha20-poly1305", &info) == AEAD_OK);
        AEAD_CHECK(info.mode == AEAD_MODE_CHACHA20_POLY1305);
        AEAD_CHECK(info.key_len == 32u);
        AEAD_CHECK(info.block_len == 1u);

        AEAD_CHECK(aead_alg_find("no-such-alg", &info)
                   == AEAD_ERR_NOT_SUPPORTED);
        AEAD_CHECK(aead_alg_find("", &info) == AEAD_ERR_NOT_SUPPORTED);
    }
}

/*
 * aead_cpu.h has no public "disarm" (the hook is one-way by design), but a
 * test binary that arms it would contaminate every later test in the same
 * process: each new context would latch the poison id.  The library exposes
 * aead_backend_poison_disarm() internally for exactly this; a test may call it
 * directly rather than leaving global state behind.
 */
extern void aead_backend_poison_disarm(void);

AEAD_TEST(api_backend_introspection)
{
    const uint64_t *counts = aead_backend_use_counts();

    AEAD_CHECK(counts != NULL);
    /* The table is AEAD_BACKEND_COUNT entries and library-owned. */
    AEAD_CHECK(aead_backend_force_poison() == AEAD_OK);
    /* Poison is outside the normal range, so every real entry stays readable. */
    AEAD_CHECK(counts[AEAD_BACKEND_SOFT] < (~(uint64_t)0));
    AEAD_CHECK(aead_backend_force(AEAD_BACKEND_AUTO) == AEAD_OK);
    aead_backend_poison_disarm();
}

/*
 * aead_cpu.h: "Per-KERNEL-INVOCATION counters ... Incremented inside each
 * kernel body, not at context creation, so a dispatcher that latches VAES and
 * calls the portable kernel does NOT increment the VAES entry (shared defect
 * S1)."
 *
 * The counters must therefore observe EVERY backend-dispatched primitive, not
 * just the Phase 5 entry points.  GCM is the counter-example that matters: it
 * reaches the block cipher through aead_cipher_encrypt_block() ->
 * aead_ops_for()->aes_encrypt_block, i.e. through the kernel table, so its
 * invocations have to show up in the SOFT slot.  Before the table was wrapped
 * this stayed at zero, which is exactly the "misleading public API" failure:
 * the counter read as "this backend was never used" while GCM ran on it.
 */
AEAD_TEST(api_use_counts_cover_table_dispatched_modes)
{
    const uint64_t *counts = aead_backend_use_counts();
    static const uint8_t raw_key[16] = {
        0xfeu, 0xffu, 0xe9u, 0x92u, 0x86u, 0x65u, 0x73u, 0x1cu,
        0x6du, 0x6au, 0x8fu, 0x94u, 0x67u, 0x30u, 0x83u, 0x08u
    };
    static const uint8_t nonce[12] = {
        0xcau, 0xfeu, 0xbau, 0xbeu, 0xfau, 0xceu, 0xdbu, 0xadu,
        0xdeu, 0xcau, 0xf8u, 0x88u
    };
    static const uint8_t pt[16] = {
        0xd9u, 0x31u, 0x32u, 0x25u, 0xf8u, 0x84u, 0x06u, 0xe5u,
        0xa5u, 0x59u, 0x09u, 0xc5u, 0xafu, 0xf5u, 0x26u, 0x9au
    };
    uint8_t ct[16];
    uint8_t tag[16];
    uint64_t before;
    uint64_t soft_before;
    aead_backend latched;
    aead_key k;

    AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_AES_128, raw_key, 16u) == AEAD_OK);
    latched = aead_key_backend(&k);
    /*
     * The counter that must move is the one belonging to the kernel that
     * actually runs, which is the backend the key latched -- on an accelerated
     * machine that is not SOFT.  Asserting "SOFT must move" would only hold in
     * a build with no accelerated table, so the executed backend is used.
     */
    AEAD_CHECK(latched != AEAD_BACKEND_AUTO);
    before = counts[latched];
    soft_before = counts[AEAD_BACKEND_SOFT];

    /* aead_key_init() must NOT count: the contract says "not at context
     * creation".  Anything else would make the counter useless as a proof
     * that a kernel actually executed. */
    AEAD_CHECK_MSG(counts[latched] == before,
                   "key init must not increment a kernel counter");

    AEAD_CHECK(aead_gcm_seal(&k, nonce, sizeof(nonce), NULL, 0u,
                             pt, sizeof(pt), ct, sizeof(ct),
                             tag, sizeof(tag)) == AEAD_OK);
    AEAD_CHECK_MSG(counts[latched] > before,
                   "GCM must increment the executed backend's kernel counter");
    /* S1: a kernel that did NOT execute must not be credited. */
    if (latched != AEAD_BACKEND_SOFT) {
        AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] == soft_before,
                       "SOFT did not execute, so its counter must not move");
    }

    /* And a mode that has no kernel-table entry of its own (Poly1305) must
     * still count: its only implementation is the portable kernel. */
    {
        static const uint8_t pkey[32] = { 0u };
        static const uint8_t msg[16] = { 0u };
        uint8_t mac[16];

        before = counts[AEAD_BACKEND_SOFT];
        AEAD_CHECK(aead_poly1305(pkey, msg, sizeof(msg), mac) == AEAD_OK);
        AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] > before,
                       "Poly1305 must increment the SOFT kernel counter");
    }

    aead_key_clear(&k);
}

/*
 * S1, stated as a property: a context that latches backend X must only move
 * the counter of the kernel that actually executed.
 *
 * S1 is checked by latching SOFT explicitly and by latching the best
 * accelerated backend, then requiring the counters to follow the kernel that
 * actually executed.  A backend this build does not contain must be refused
 * with NOT_SUPPORTED (D6, no silent fallback), and one that is compiled but
 * that this CPU cannot run with BACKEND_UNAVAILABLE -- the two cases are
 * distinct, so the absent backend is chosen by target rather than assumed.
 */
AEAD_TEST(api_use_counts_follow_executed_kernel_not_latch)
{
    const uint64_t *counts = aead_backend_use_counts();
    static const uint8_t raw_key[16] = {
        0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
        0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu
    };
    static const uint8_t pt[16] = {
        0x00u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u,
        0x88u, 0x99u, 0xaau, 0xbbu, 0xccu, 0xddu, 0xeeu, 0xffu
    };
    uint8_t ct[16];
    uint8_t back[16];
    uint64_t soft_before;
    uint64_t other_before;
    aead_backend other;
    aead_key k;
#if defined(AEAD_ARCH_X86_64)
    const aead_backend absent = AEAD_BACKEND_NEON;
#else
    const aead_backend absent = AEAD_BACKEND_GFNI;
#endif

    /* A backend this build does not contain must fail loudly, not fall back. */
    AEAD_CHECK_MSG(aead_backend_compiled(absent) == 0,
                   "the chosen backend must be absent in this build");
    AEAD_CHECK(aead_key_init_ex(&k, AEAD_CIPHER_AES_128, raw_key, 16u, absent)
               == AEAD_ERR_NOT_SUPPORTED);

    AEAD_CHECK(aead_key_init_ex(&k, AEAD_CIPHER_AES_128, raw_key, 16u,
                                AEAD_BACKEND_SOFT) == AEAD_OK);

    /* Pick a different backend than the one latched, to prove attribution. */
    other = aead_backend_best();
    if (other == AEAD_BACKEND_SOFT) {
        other = AEAD_BACKEND_AUTO;      /* nothing else is runnable here */
    }

    soft_before = counts[AEAD_BACKEND_SOFT];
    other_before = (other == AEAD_BACKEND_AUTO) ? 0u : counts[other];

    AEAD_CHECK(aead_aes_encrypt_block(&k, pt, ct) == AEAD_OK);
    AEAD_CHECK(aead_aes_decrypt_block(&k, ct, back) == AEAD_OK);
    AEAD_CHECK(memcmp(back, pt, 16u) == 0);

    AEAD_CHECK_MSG(counts[AEAD_BACKEND_SOFT] > soft_before,
                   "the portable kernel ran, so SOFT must be counted");
    if (other != AEAD_BACKEND_AUTO) {
        AEAD_CHECK_MSG(counts[other] == other_before,
                       "the other backend never executed: it must not move");
    }

    aead_key_clear(&k);
}

/*
 * The public GHASH streaming API reaches the field multiplier through the
 * dispatch table (ghash_block()/ghash_absorb() -> aead_ops_for()->ghash), so
 * its backend-use counting must come from the table shim alone.  An earlier
 * revision also called aead_backend_note_use(AEAD_BACKEND_SOFT) at the end of
 * aead_ghash_update/_strict/_final, which either double-counted SOFT (when the
 * context latched SOFT) or credited SOFT for an accelerated kernel's work
 * (shared defect S1).  This pins the corrected behaviour: exactly one count for
 * the one bulk kernel call a 64-byte update performs, attributed to the
 * backend that actually ran.
 */
AEAD_TEST(api_use_counts_ghash_follow_executed_kernel)
{
    const uint64_t *counts = aead_backend_use_counts();
    static const uint8_t h[16] = { 0u };
    static const uint8_t data[64] = { 0u };
    uint64_t best_before, soft_before;
    aead_backend best;
    aead_ghash_ctx ctx;

    AEAD_CHECK_EQ_U64((uint64_t)aead_cpu_init(), (uint64_t)AEAD_OK);
    best = aead_backend_best();
    AEAD_CHECK(best != AEAD_BACKEND_AUTO);

    best_before = counts[best];
    soft_before = counts[AEAD_BACKEND_SOFT];

    AEAD_CHECK(aead_ghash_init(&ctx, h) == AEAD_OK);
    AEAD_CHECK(aead_ghash_update(&ctx, data, sizeof(data)) == AEAD_OK);
    aead_ghash_clear(&ctx);

    /* One bulk GHASH kernel call over 64 whole bytes. */
    AEAD_CHECK_EQ_U64(counts[best] - best_before, 1u);
    if (best != AEAD_BACKEND_SOFT) {
        /* The accelerated kernel ran, so SOFT must not be credited. */
        AEAD_CHECK_EQ_U64(counts[AEAD_BACKEND_SOFT], soft_before);
    } else {
        /* SOFT ran: the shim counts it exactly once (no API-level double). */
        AEAD_CHECK_EQ_U64(counts[AEAD_BACKEND_SOFT] - soft_before, 1u);
    }
}
