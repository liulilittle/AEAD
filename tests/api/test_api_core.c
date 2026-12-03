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

        /*
         * The fields must be consistent with EACH OTHER, not merely non-zero.
         *
         * aead_alg_info is what an integrator sizes buffers from, so a row that
         * claims AES-128 while listing a 24-byte key, or GCM with a 7-byte tag,
         * silently hands out a struct that cannot be used.  Before these checks
         * the loop only asserted "key_len > 0" and "tag_len > 0 when AEAD", so
         * substituting 24u for AES-128's 16u, 0u for GCM's nonce, 7u for its tag
         * or 1u for its block length each left all 10 tests green
         * (process W724 M3/M4/M5/M6).
         *
         * block_len is documented as "16, 64, or 1 for stream constructions".
         */
        AEAD_CHECK_MSG(info.block_len == 1u || info.block_len == 16u
                       || info.block_len == 64u, info.name);

        /*
         * key_len must be a legal key size for the cipher.  SIV and GCM-SIV
         * take two keys (2 x size) and XTS takes two half-keys, so the doubled
         * sizes are legal for those ciphers as well.
         */
        if (info.cipher == AEAD_CIPHER_AES_128) {
            AEAD_CHECK_MSG(info.key_len == 16u || info.key_len == 32u,
                           info.name);
        } else if (info.cipher == AEAD_CIPHER_AES_192) {
            AEAD_CHECK_MSG(info.key_len == 24u || info.key_len == 48u,
                           info.name);
        } else if (info.cipher == AEAD_CIPHER_AES_256) {
            AEAD_CHECK_MSG(info.key_len == 32u || info.key_len == 64u,
                           info.name);
        } else if (info.cipher == AEAD_CIPHER_SM4) {
            AEAD_CHECK_MSG(info.key_len == 16u || info.key_len == 32u,
                           info.name);
        } else if (info.cipher == AEAD_CIPHER_CHACHA20) {
            AEAD_CHECK_MSG(info.key_len == 32u, info.name);
        }

        /*
         * For an AEAD row the advertised nonce and tag must be values the mode
         * actually accepts; otherwise the very numbers a caller would pass
         * back into aead_*_init are rejected there.  iv_len == 0 is only legal
         * for a mode that admits an empty nonce (SIV).
         */
        if ((info.flags & AEAD_ALG_AEAD) != 0u) {
            AEAD_CHECK_MSG(aead_nonce_len_valid(info.mode, info.iv_len),
                           info.name);
            AEAD_CHECK_MSG(aead_tag_len_valid(info.mode, info.tag_len),
                           info.name);
            if (info.iv_len == 0u) {
                AEAD_CHECK_MSG(info.mode == AEAD_MODE_SIV, info.name);
            }
        }

        /*
         * The capability bits are what a caller branches on before choosing an
         * API ("does this build give me one-shot?", "is a raw key needed?").
         * Until this check NOTHING in the suite ever read them: dropping
         * VAR_TAG from CCM, TWO_KEY from SIV, RAW_KEY from ChaCha20-Poly1305,
         * or adding DETERMINISTIC to GCM each left all 10 tests green
         * (process W726 M1/M2/M3/M5).
         *
         * The rules below are the definitions in aead.h:78-90, applied per
         * mode family, so they track the declared intent rather than the current
         * table.
         */
        {
            const int is_aead_mode = aead_mode_is_aead(info.mode);
            const int is_siv_family = (info.mode == AEAD_MODE_SIV
                                       || info.mode == AEAD_MODE_GCM_SIV);
            const int is_xts = (info.mode == AEAD_MODE_XTS);
            const int is_ccp = (info.mode == AEAD_MODE_CHACHA20_POLY1305
                                || info.mode == AEAD_MODE_XCHACHA20_POLY1305);

            /* AEAD bit iff the mode is an AEAD construction -- both ways. */
            AEAD_CHECK_MSG(((info.flags & AEAD_ALG_AEAD) != 0u) ==
                           (is_aead_mode != 0), info.name);

            /* Every registered pair here has a one-shot entry point. */
            AEAD_CHECK_MSG((info.flags & AEAD_ALG_ONE_SHOT) != 0u, info.name);

            /* DETERMINISTIC means "no nonce needed", which is SIV only. */
            AEAD_CHECK_MSG(((info.flags & AEAD_ALG_DETERMINISTIC) != 0u) ==
                           (info.mode == AEAD_MODE_SIV), info.name);

            /* TWO_KEY: an aead_siv_key is required -- SIV family and XTS. */
            AEAD_CHECK_MSG(((info.flags & AEAD_ALG_TWO_KEY) != 0u) ==
                           (is_siv_family != 0 || is_xts != 0), info.name);

            /* RAW_KEY: a bare 32-byte key, no schedule -- ChaCha20 family. */
            AEAD_CHECK_MSG(((info.flags & AEAD_ALG_RAW_KEY) != 0u) ==
                           (is_ccp != 0), info.name);

            /*
             * STREAMING means "this build exposes an incremental API for this
             * (cipher, mode)".  Two families have one: the six AEAD modes with
             * a dedicated aead_<mode>_stream_* entry point (GCM/CCM/EAX/OCB/
             * ChaCha20-Poly1305/XChaCha20-Poly1305 -- the last two share one),
             * and the block/CMAC/XTS modes driven by aead_stream_init or
             * aead_xts_update / aead_cmac_update.  SIV and GCM-SIV have no
             * incremental interface at all, and declaring one would send a
             * caller looking for an entry point that does not exist.
             *
             * Nothing checked this bit, so both directions were free: giving
             * SIV a STREAMING bit, taking it away from GCM, and taking it away
             * from CBC each left all 10 tests green (process W727 M1/M2/M4).
             */
            {
                const int has_stream_api =
                    (info.mode == AEAD_MODE_GCM || info.mode == AEAD_MODE_CCM
                     || info.mode == AEAD_MODE_EAX || info.mode == AEAD_MODE_OCB
                     || info.mode == AEAD_MODE_CHACHA20_POLY1305
                     || info.mode == AEAD_MODE_XCHACHA20_POLY1305
                     || info.mode == AEAD_MODE_ECB || info.mode == AEAD_MODE_CBC
                     || info.mode == AEAD_MODE_CFB128
                     || info.mode == AEAD_MODE_OFB || info.mode == AEAD_MODE_CTR
                     || info.mode == AEAD_MODE_XTS || info.mode == AEAD_MODE_CMAC);

                AEAD_CHECK_MSG(((info.flags & AEAD_ALG_STREAMING) != 0u) ==
                               (has_stream_api != 0), info.name);
            }

            /*
             * SIMD is a property of the BACKEND, not of the (cipher, mode)
             * pair, so the registry cannot honestly answer it: the same row is
             * backed by NEON on arm64, VAES on x86 and soft code elsewhere.
             * The table therefore leaves the bit clear everywhere, and that is
             * the fact this assertion pins -- not "no SIMD exists" but "the
             * registry does not claim per-pair SIMD".  Capability queries
             * belong to aead_cpu.h (aead_cpu_has / the backend table), and
             * adding the bit here without wiring it there would make the two
             * surfaces disagree (process W727 M3).
             */
            AEAD_CHECK_MSG((info.flags & AEAD_ALG_SIMD) == 0u, info.name);

            /*
             * VAR_TAG / VAR_NONCE mean "the caller may pick more than one
             * length".  The check counts how many lengths the mode actually
             * admits rather than testing two fixed samples -- OCB accepts
             * 8..16, so a 4/16 probe would wrongly read as "fixed".
             *
             * The AEAD length validators only speak for AEAD modes, so the
             * derived comparison is restricted to those; the non-AEAD rows
             * (CMAC/CTR/CBC/XTS) advertise the same bits under their own
             * length domains, which these two validators do not describe.
             */
            if (is_aead_mode) {
                int tag_choices = 0;
                int nonce_choices = 0;
                size_t tl;
                size_t nl;

                for (tl = 1u; tl <= 16u; tl++) {
                    if (aead_tag_len_valid(info.mode, tl)) {
                        tag_choices++;
                    }
                }
                for (nl = 0u; nl <= 25u; nl++) {
                    if (aead_nonce_len_valid(info.mode, nl)) {
                        nonce_choices++;
                    }
                }
                AEAD_CHECK_MSG(((info.flags & AEAD_ALG_VAR_TAG) != 0u) ==
                               (tag_choices > 1), info.name);
                AEAD_CHECK_MSG(((info.flags & AEAD_ALG_VAR_NONCE) != 0u) ==
                               (nonce_choices > 1), info.name);
            }
        }
    }

    /*
     * No two rows may describe the same (cipher, mode) pair.
     *
     * The registry is append-only, which is what makes index-based enumeration
     * stable -- but append-only also means a careless merge can add a row whose
     * pair already exists, and aead_alg_find would then be ambiguous about
     * which one it returns.  Duplicating AES-128-GCM's pair onto the AES-192
     * row left all 10 tests green (process W724 M2).
     */
    for (i = 0u; i < n; i++) {
        aead_alg_info a;
        size_t j;

        memset(&a, 0, sizeof(a));
        AEAD_CHECK(aead_alg_get(i, &a) == AEAD_OK);
        for (j = i + 1u; j < n; j++) {
            aead_alg_info b;

            memset(&b, 0, sizeof(b));
            AEAD_CHECK(aead_alg_get(j, &b) == AEAD_OK);
            AEAD_CHECK_MSG(a.cipher != b.cipher || a.mode != b.mode, a.name);
            AEAD_CHECK_MSG(strcmp(a.name, b.name) != 0, a.name);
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

    /*
     * A FAILED lookup must leave *info untouched.
     *
     * Both entry points write *info only on success, and callers rely on that:
     * the usual idiom is `if (aead_alg_find(name, &info) != AEAD_OK) { handle }`
     * and a partial write would hand the error handler a struct for a completely
     * different algorithm.  Nothing checked the output on any error path, so
     * zeroising on the bad-index branch, zeroising on a miss, and filling *info
     * with the last row scanned before giving up were all invisible to the
     * suite (process W725 M7/M8/M9).
     */
    {
        aead_alg_info info;
        static const uint8_t poison[sizeof(aead_alg_info)] = { 0 };
        aead_alg_info canary;
        size_t i2;

        /* A sentinel whose first field cannot be produced by any registry row. */
        memset(&canary, 0, sizeof(canary));
        canary.cipher = (aead_cipher)0x7F;
        canary.mode = (aead_mode)0x7F;

        memcpy(&info, &canary, sizeof(info));
        AEAD_CHECK_EQ_U64(aead_alg_get(n, &info), AEAD_ERR_INVALID_ARG);
        AEAD_CHECK_EQ_MEM(&info, &canary, sizeof(info));
        AEAD_CHECK_EQ_MEM(&info, poison, 0u);

        /* One past the end is still an error even for a huge index. */
        memcpy(&info, &canary, sizeof(info));
        AEAD_CHECK_EQ_U64(aead_alg_get((size_t)-1, &info), AEAD_ERR_INVALID_ARG);
        AEAD_CHECK_EQ_MEM(&info, &canary, sizeof(info));

        /* A name that is a strict PREFIX of a real one must not resolve, and a
         * genuine miss must not write anything. */
        memcpy(&info, &canary, sizeof(info));
        AEAD_CHECK_EQ_U64(aead_alg_find("AES-128-GCM-extra", &info),
                          AEAD_ERR_NOT_SUPPORTED);
        AEAD_CHECK_EQ_MEM(&info, &canary, sizeof(info));

        memcpy(&info, &canary, sizeof(info));
        AEAD_CHECK_EQ_U64(aead_alg_find("no-such-alg", &info),
                          AEAD_ERR_NOT_SUPPORTED);
        AEAD_CHECK_EQ_MEM(&info, &canary, sizeof(info));

        memcpy(&info, &canary, sizeof(info));
        AEAD_CHECK_EQ_U64(aead_alg_find("", &info), AEAD_ERR_NOT_SUPPORTED);
        AEAD_CHECK_EQ_MEM(&info, &canary, sizeof(info));

        /*
         * Separators are ignored on BOTH sides (aead_alg_name_eq skips them
         * before the terminating comparison), so a trailing one still matches.
         * That is the documented intent, and it is asserted positively here so
         * a future tightening of the comparison is a deliberate change.
         */
        memcpy(&info, &canary, sizeof(info));
        AEAD_CHECK_EQ_U64(aead_alg_find("AES-128-GCM-", &info), AEAD_OK);
        AEAD_CHECK(info.cipher == AEAD_CIPHER_AES_128);
        AEAD_CHECK(info.mode == AEAD_MODE_GCM);

        (void)i2;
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

/*
 * The poison backend contract (aead_cpu.h): "A test that forces it must observe
 * AEAD_ERR_INTERNAL on the first call, which proves the dispatch path is live
 * and not bypassed."
 *
 * Before this test the suite armed the poison backend and then only checked the
 * use-count table stayed readable -- it never called a single entry point while
 * armed.  Measured consequence: making aead_backend_is_poison() always return 0
 * (i.e. disabling every guard) left the whole suite GREEN.
 *
 * Worse, the guards were never on the AEAD seal/open path at all.  The five
 * AEAD modes reach the cipher through aead_cipher_ref_init_raw(), which called
 * aead_ops_for(backend) directly; a poison id is outside [0, BACKEND_COUNT) so
 * it silently resolved to the SOFT table and gcm/ccm/eax/ocb seal returned
 * AEAD_OK (measured rc=0) with the poison backend latched.  That is the exact
 * failure the hook exists to catch: a call that succeeds through a direct
 * kernel path while the dispatch layer claims the backend is unusable.
 */
AEAD_TEST(api_poison_backend_is_rejected)
{
    static const uint8_t key16[16] = {
        0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
        0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu, 0x0fu
    };
    static const uint8_t nonce[16] = {
        0x20u, 0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u,
        0x28u, 0x29u, 0x2au, 0x2bu, 0x2cu, 0x2du, 0x2eu, 0x2fu
    };
    static const uint8_t pt[32] = {
        0x40u, 0x41u, 0x42u, 0x43u, 0x44u, 0x45u, 0x46u, 0x47u,
        0x48u, 0x49u, 0x4au, 0x4bu, 0x4cu, 0x4du, 0x4eu, 0x4fu,
        0x50u, 0x51u, 0x52u, 0x53u, 0x54u, 0x55u, 0x56u, 0x57u,
        0x58u, 0x59u, 0x5au, 0x5bu, 0x5cu, 0x5du, 0x5eu, 0x5fu
    };
    uint8_t ct[32];
    uint8_t tag[16];
    aead_key k;
    aead_status st;

    AEAD_CHECK(aead_backend_force_poison() == AEAD_OK);

    /* A context created while armed must latch the poison id. */
    memset(&k, 0, sizeof(k));
    st = aead_key_init(&k, AEAD_CIPHER_AES_128, key16, sizeof(key16));
    AEAD_CHECK(st == AEAD_OK);
    AEAD_CHECK_EQ_U64((unsigned)aead_key_backend(&k), AEAD_BACKEND_POISON);

    /*
     * Every AEAD mode must refuse.  These four returned AEAD_OK before the
     * guard was added to aead_cipher_ref_init_raw().
     */
    memset(ct, 0, sizeof(ct));
    memset(tag, 0, sizeof(tag));
    AEAD_CHECK(aead_gcm_seal(&k, nonce, 12, NULL, 0, pt, sizeof(pt),
                             ct, sizeof(ct), tag, 16) == AEAD_ERR_INTERNAL);
    AEAD_CHECK(aead_ccm_seal(&k, nonce, 12, NULL, 0, pt, sizeof(pt),
                             ct, sizeof(ct), tag, 16) == AEAD_ERR_INTERNAL);
    AEAD_CHECK(aead_eax_seal(&k, nonce, 16, NULL, 0, pt, sizeof(pt),
                             ct, sizeof(ct), tag, 16) == AEAD_ERR_INTERNAL);
    AEAD_CHECK(aead_ocb_seal(&k, nonce, 12, NULL, 0, pt, sizeof(pt),
                             ct, sizeof(ct), tag, 16) == AEAD_ERR_INTERNAL);

    /*
     * ChaCha20-Poly1305 takes a RAW key rather than a key context, so it has
     * its own guard (src/aead/aead_ccp.c:350).  Its init must refuse while the
     * poison backend is armed, which proves that guard is not dead.
     */
    {
        static const uint8_t raw32[32] = {
            0x60u, 0x61u, 0x62u, 0x63u, 0x64u, 0x65u, 0x66u, 0x67u,
            0x68u, 0x69u, 0x6au, 0x6bu, 0x6cu, 0x6du, 0x6eu, 0x6fu,
            0x70u, 0x71u, 0x72u, 0x73u, 0x74u, 0x75u, 0x76u, 0x77u,
            0x78u, 0x79u, 0x7au, 0x7bu, 0x7cu, 0x7du, 0x7eu, 0x7fu
        };
        aead_ccp_stream ccp;

        memset(&ccp, 0, sizeof(ccp));
        AEAD_CHECK(aead_chacha20_poly1305_stream_init(&ccp, raw32, nonce, 12,
                                                      0, 1, sizeof(pt), 1)
                   == AEAD_ERR_INTERNAL);
    }

    /*
     * The block-layer entry points must refuse too, but their argument
     * validation runs BEFORE the poison check, so the status they return
     * depends on the call (ECB rejects a NULL/0 IV with AEAD_ERR_BUFFER_TOO_SMALL,
     * CBC can reach AEAD_ERR_BACKEND_UNAVAILABLE).  Asserting one exact code
     * would encode argument-check order rather than the poison contract; the
     * contract is "no success", so that is what is asserted.
     */
    {
        size_t out_len = 0u;

        AEAD_CHECK(aead_ecb_encrypt(&k, NULL, 0, pt, sizeof(pt), ct,
                                    sizeof(ct), &out_len) != AEAD_OK);
        AEAD_CHECK(aead_cbc_encrypt(&k, nonce, 16, pt, sizeof(pt), ct,
                                    sizeof(ct), &out_len) != AEAD_OK);
        AEAD_CHECK(aead_ctr_crypt(&k, nonce, 16, pt, sizeof(pt), ct,
                                  sizeof(ct), &out_len) != AEAD_OK);
    }

    /*
     * The stream layer holds its 5 dispatch sites unguarded, and is safe for a
     * different reason: aead_stream_init() asks aead_backend_has_table() before
     * it ever calls aead_ops_for(), and the poison id is outside
     * [0, AEAD_BACKEND_TABLE_LEN).  That is an IMPLICIT defence -- it works
     * because of a range check written for another purpose -- so it is pinned
     * here.  Widening the table length, or deleting the has_table() test as
     * "redundant with aead_ops_for()'s SOFT fallback", would silently make a
     * poisoned key usable through every block mode.
     *
     * The status is BACKEND_UNAVAILABLE rather than INTERNAL: the honest
     * description is "no such backend exists in this build", and no table is
     * ever reached.  Any non-OK answer satisfies the hook contract ("the call
     * must fail"), so only that is asserted.
     */
    {
        aead_stream_ctx sc;

        memset(&sc, 0, sizeof(sc));
        AEAD_CHECK(aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CTR,
                                            nonce, 16u, 0u) != AEAD_OK);
        memset(&sc, 0, sizeof(sc));
        AEAD_CHECK(aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CBC,
                                            nonce, 16u, 0u) != AEAD_OK);
        /* The context must be left zeroised, not half-built. */
        AEAD_CHECK_EQ_U64(aead_ctx_kind_of(&sc), AEAD_CTX_KIND_FREE);
    }

    /*
     * A refusal must be OBSERVABLE through the use-count table, not just
     * through the returned status.
     *
     * aead_cpu.h says the poison backend's "every kernel increments its
     * counter", and src/api/CONTRACT_NOTES.md item 9 says the out-of-range id
     * is redirected to slot AEAD_BACKEND_AUTO so a test can observe the hit.
     * Neither held: every guard added in W730/W731 refused the call without
     * calling aead_backend_note_use(), so all seven paths left slot 0 at zero
     * (measured).  The counter is what distinguishes "refused on the dispatch
     * path" from "refused by an earlier argument check", which is exactly the
     * property the hook exists to prove.
     */
    {
        const uint64_t *counts = aead_backend_use_counts();
        uint64_t before;
        aead_stream_ctx sc;
        aead_ghash_ctx gh;
        static const uint8_t h[16] = {
            0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u, 0x18u,
            0x19u, 0x1au, 0x1bu, 0x1cu, 0x1du, 0x1eu, 0x1fu, 0x20u
        };

        AEAD_CHECK(counts != NULL);

        /* One AEAD seal, one MAC init, one GHASH update: three different
         * dispatch families, each must move the counter. */
        before = counts[AEAD_BACKEND_AUTO];
        (void)aead_gcm_seal(&k, nonce, 12, NULL, 0, pt, sizeof(pt), ct,
                            sizeof(ct), tag, 16);
        AEAD_CHECK(counts[AEAD_BACKEND_AUTO] > before);

        before = counts[AEAD_BACKEND_AUTO];
        memset(&sc, 0, sizeof(sc));
        (void)aead_stream_init_encrypt(&sc, &k, AEAD_MODE_CTR, nonce, 16u, 0u);
        (void)before;   /* the stream layer refuses before any kernel is
                         * reached (aead_backend_has_table), so it does NOT
                         * count -- see the note below. */

        before = counts[AEAD_BACKEND_AUTO];
        {
            aead_cmac_ctx cm;

            memset(&cm, 0, sizeof(cm));
            (void)aead_cmac_init(&cm, &k);
        }
        AEAD_CHECK(counts[AEAD_BACKEND_AUTO] > before);

        before = counts[AEAD_BACKEND_AUTO];
        memset(&gh, 0, sizeof(gh));
        (void)aead_ghash_init(&gh, h);
        (void)aead_ghash_update(&gh, pt, sizeof(pt));
        AEAD_CHECK(counts[AEAD_BACKEND_AUTO] > before);

        /* final() has its own guard and therefore its own count.  Asserting
         * only update() left "delete final's note_use" GREEN (measured), so
         * each entry that can refuse is counted separately. */
        {
            uint8_t acc[16];

            before = counts[AEAD_BACKEND_AUTO];
            (void)aead_ghash_final(&gh, acc);
            AEAD_CHECK(counts[AEAD_BACKEND_AUTO] > before);
        }

        /* update_strict is a third, separate guard. */
        {
            before = counts[AEAD_BACKEND_AUTO];
            memset(&gh, 0, sizeof(gh));
            (void)aead_ghash_init(&gh, h);
            (void)aead_ghash_update_strict(&gh, pt, sizeof(pt));
            AEAD_CHECK(counts[AEAD_BACKEND_AUTO] > before);
        }

        /*
         * The one-shot GHASH builds a stack layout instead of a context, so it
         * has its own guard and its own count.
         */
        before = counts[AEAD_BACKEND_AUTO];
        {
            uint8_t acc[16];

            (void)aead_ghash(h, NULL, 0u, pt, sizeof(pt), acc);
        }
        AEAD_CHECK(counts[AEAD_BACKEND_AUTO] > before);
    }

    /* MAC layer. */
    {
        aead_cmac_ctx cm;

        memset(&cm, 0, sizeof(cm));
        AEAD_CHECK(aead_cmac_init(&cm, &k) == AEAD_ERR_INTERNAL);
    }

    /*
     * GHASH takes a raw H value rather than a key context, so it has its own
     * backend choice: aead_backend_best().  That function answers "what is the
     * fastest backend on this CPU" and deliberately ignores the poison arm, so
     * a GHASH context built while armed used to latch a usable backend and
     * ghash_update() returned AEAD_OK (measured: init=0, update=0).  aead_cpu.h
     * promises every context created while armed latches the poison id, so the
     * init must read the arm state explicitly.
     */
    {
        static const uint8_t h[16] = {
            0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u, 0x18u,
            0x19u, 0x1au, 0x1bu, 0x1cu, 0x1du, 0x1eu, 0x1fu, 0x20u
        };
        aead_ghash_ctx gh;
        uint8_t acc[16];

        memset(&gh, 0, sizeof(gh));
        AEAD_CHECK(aead_ghash_init(&gh, h) == AEAD_OK);

        /*
         * Both update forms and final must refuse.  Removing the guard from
         * aead_ghash_update_strict() alone used to leave this test GREEN,
         * because only the non-strict form was exercised -- a guard that no
         * assertion pins is a guard that will be deleted by someone fixing an
         * unrelated bug.
         */
        AEAD_CHECK(aead_ghash_update(&gh, pt, sizeof(pt))
                   == AEAD_ERR_INTERNAL);
        AEAD_CHECK(aead_ghash_update_strict(&gh, pt, sizeof(pt))
                   == AEAD_ERR_INTERNAL);
        AEAD_CHECK(aead_ghash_final(&gh, acc) == AEAD_ERR_INTERNAL);

        /* A length that would be rejected by the strict length check must
         * still report INTERNAL, i.e. the poison gate runs first: a poisoned
         * context is unusable regardless of the arguments. */
        AEAD_CHECK(aead_ghash_update_strict(&gh, pt, 17u)
                   == AEAD_ERR_INTERNAL);

        /* The one-shot must refuse as well; it builds a stack layout instead
         * of a context, so it takes a different path to the same table. */
        memset(acc, 0, sizeof(acc));
        AEAD_CHECK(aead_ghash(h, NULL, 0u, pt, sizeof(pt), acc)
                   == AEAD_ERR_INTERNAL);
    }

    /*
     * Disarming must restore service: the same context, created while armed and
     * still carrying the poison id, must be refused; a freshly created one must
     * work.  That distinguishes "the backend is unavailable" from "the context
     * is poisoned", which is the whole point of latching the id in the header.
     */
    aead_backend_poison_disarm();
    AEAD_CHECK(aead_gcm_seal(&k, nonce, 12, NULL, 0, pt, sizeof(pt),
                             ct, sizeof(ct), tag, 16) == AEAD_ERR_INTERNAL);

    memset(&k, 0, sizeof(k));
    AEAD_CHECK(aead_key_init(&k, AEAD_CIPHER_AES_128, key16, sizeof(key16))
               == AEAD_OK);
    AEAD_CHECK((unsigned)aead_key_backend(&k) != AEAD_BACKEND_POISON);
    AEAD_CHECK(aead_gcm_seal(&k, nonce, 12, NULL, 0, pt, sizeof(pt),
                             ct, sizeof(ct), tag, 16) == AEAD_OK);
}
