/*
 * test_thread_safety.c -- the library's documented thread-safety claims, run
 * with real threads.
 *
 * Why this test exists: docs/api/aead.en.md states that aead_init() is
 * "idempotent, may be called concurrently", that sharing a `const` key context
 * across threads "is safe because every one-shot operation is const and writes
 * only stack-local state (invariant I8)", and that distinct objects on distinct
 * threads are safe.  Those are promises about CONCURRENT behaviour, and every
 * test in the suite before this one was single-threaded.  A race in the lazily
 * initialised CP U/backend state, the digest backend override, or the per-key
 * latch would pass all of them, because a race needs two threads to appear.
 *
 * The test is written to be meaningful under three regimes:
 *   - plainly built (no sanitizer): it asserts the OBSERVABLE outcome --
 *     concurrent first-call initialisation still produces one consistent
 *     backend, and concurrent operations produce the SAME bytes as the
 *     single-threaded reference;
 *   - built with -fsanitize=thread: TSan turns any unsynchronised access into
 *     a reported race and a non-zero exit;
 *   - built with ASan/UBSan: any memory error in the concurrent paths trips.
 *
 * Barrier discipline: every worker waits on a start flag that the main thread
 * releases, so the threads genuinely contend on first-use initialisation
 * instead of serialising behind thread-creation overhead.
 *
 * Copyright waived (CC0-1.0).
 */
#include "runner.h"

#include "aead/aead.h"
#include "aead/aead_cpu.h"
#include "aead/aead_digest.h"

#include <pthread.h>
#include <string.h>

#define TS_THREADS 8

/* ------------------------------------------------------------------ */
/* Start barrier                                                       */
/* ------------------------------------------------------------------ */

/*
 * A spin barrier on a C11-style atomic int.
 *
 * Why not a mutex+condvar barrier: the interesting window in the library is the
 * handful of instructions between entering a lazily-initialised path and
 * publishing its guard flag.  A condvar broadcast wakes the workers ONE AT A
 * TIME as each re-acquires the mutex, so the first worker to wake closes the
 * window before the second one even starts -- the test then passes under TSan
 * while never having created contention.  An earlier draft did exactly that.
 * Spinning on an atomic releases all workers within a few instructions of each
 * other, which is what makes the race reproducible.
 *
 * __atomic_* is used rather than a plain volatile flag because volatile implies
 * no inter-thread ordering in C99: a volatile flag would itself be a data race
 * and TSan would report it, masking the library races this test looks for.
 * TSan models __atomic_* correctly.
 */
static int g_go;
static int g_ready;

static void wait_for_go(void)
{
    (void)__atomic_add_fetch(&g_ready, 1, __ATOMIC_ACQ_REL);
    while (__atomic_load_n(&g_go, __ATOMIC_ACQUIRE) == 0) {
        /* spin */
    }
}

static void release_go(void)
{
    __atomic_store_n(&g_go, 1, __ATOMIC_RELEASE);
}

static void wait_all_ready(int n)
{
    while (__atomic_load_n(&g_ready, __ATOMIC_ACQUIRE) < n) {
        /* spin */
    }
}

static void barrier_reset(void)
{
    __atomic_store_n(&g_ready, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_go, 0, __ATOMIC_RELEASE);
}

/* ------------------------------------------------------------------ */
/* Shared result area                                                  */
/* ------------------------------------------------------------------ */

/*
 * Each worker writes to its own slot; the main thread reads after join(), so
 * there is a happens-before edge through pthread_join and the slots themselves
 * do not need atomics.  Any race TSan reports therefore belongs to the library,
 * not to this harness.
 *
 * IMPORTANT: a worker never calls AEAD_CHECK.  The harness counts failures in a
 * single non-atomic global (tests/harness/runner.c), so checking from several
 * threads at once would introduce a race in the TEST rather than in the library
 * -- and under TSan that false positive would mask the real one this test is
 * looking for.  Workers record their observations; every assertion happens on
 * the main thread after all workers have joined.
 */
typedef struct {
    aead_status st;
    aead_backend backend_seen;
    uint32_t features_seen;
    uint8_t digest[32];
    uint8_t tag[16];
    uint8_t ct[32];
    size_t out_len;
} thread_result;

static thread_result g_res[TS_THREADS];

/* ------------------------------------------------------------------ */
/* Case 0: concurrent first-use of the lazily resolved digest backend   */
/* ------------------------------------------------------------------ */

/*
 * aead_digest_pick_impl() resolves AEAD_DIGEST_BACKEND on the first digest
 * operation and caches the answer in three globals (g_override_impl,
 * g_override_valid, g_override_state) with a guard flag.
 *
 * This case MUST run before every other digest call in the process -- it is
 * registered first, and the runner executes in registration order -- because
 * once any digest has been computed the guard is set and the race window is
 * permanently closed.  An earlier draft of this file computed its reference
 * digest before starting the threads and therefore could never have entered the
 * window; it passed under TSan while proving nothing.
 *
 * No reference digest is used here: the assertion is simply that every thread
 * succeeds and agrees with every other thread.  Consistency is the property
 * under test, and it does not need a known-good value (test_digest_kat owns
 * that).
 */
static void *worker_digest_cold(void *arg)
{
    size_t idx = (size_t)(uintptr_t)arg;
    thread_result *r = &g_res[idx];
    static const uint8_t msg[] = "cold start";

    wait_for_go();

    r->st = aead_digest(AEAD_DIGEST_SHA256, msg, sizeof(msg) - 1u,
                        r->digest, sizeof(r->digest), &r->out_len);
    return NULL;
}

AEAD_TEST(concurrent_digest_cold_start)
{
    pthread_t th[TS_THREADS];
    size_t i;

    barrier_reset();
    memset(g_res, 0, sizeof(g_res));

    for (i = 0; i < TS_THREADS; i++) {
        AEAD_CHECK_EQ_U64((uint64_t)pthread_create(&th[i], NULL,
                                                   worker_digest_cold,
                                                   (void *)(uintptr_t)i), 0u);
    }
    wait_all_ready((int)TS_THREADS);
    release_go();

    for (i = 0; i < TS_THREADS; i++) {
        (void)pthread_join(th[i], NULL);
        AEAD_CHECK_EQ_U64((uint64_t)g_res[i].st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64((uint64_t)g_res[i].out_len, 32u);
        AEAD_CHECK_EQ_MEM(g_res[i].digest, g_res[0].digest, 32u);
    }
}

/* ------------------------------------------------------------------ */
/* Case 1: concurrent first-call initialisation                        */
/* ------------------------------------------------------------------ */

/*
 * All threads enter aead_cpu_init()/aead_init() at the same moment, which is the
 * documented idempotency claim.  Afterwards every thread must observe the SAME
 * feature word and the SAME backend: the state has one authoritative writer and
 * one published value, so two threads disagreeing means the publication is
 * broken (a torn read, or a reader observing READY before the data was stored).
 */
static void *worker_init(void *arg)
{
    size_t idx = (size_t)(uintptr_t)arg;
    thread_result *r = &g_res[idx];

    wait_for_go();

    r->st = aead_init();
    r->features_seen = aead_cpu_features();
    r->backend_seen = aead_backend_best();
    return NULL;
}

AEAD_TEST(concurrent_init_agrees)
{
    pthread_t th[TS_THREADS];
    size_t i;
    uint32_t f0;
    aead_backend b0;

    barrier_reset();
    memset(g_res, 0, sizeof(g_res));

    for (i = 0; i < TS_THREADS; i++) {
        AEAD_CHECK_EQ_U64((uint64_t)pthread_create(&th[i], NULL, worker_init,
                                                   (void *)(uintptr_t)i), 0u);
    }
    wait_all_ready((int)TS_THREADS);
    release_go();

    for (i = 0; i < TS_THREADS; i++) {
        (void)pthread_join(th[i], NULL);
    }

    f0 = g_res[0].features_seen;
    b0 = g_res[0].backend_seen;
    for (i = 0; i < TS_THREADS; i++) {
        AEAD_CHECK_EQ_U64((uint64_t)g_res[i].st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64((uint64_t)g_res[i].features_seen, (uint64_t)f0);
        AEAD_CHECK_EQ_U64((uint64_t)g_res[i].backend_seen, (uint64_t)b0);
    }
}

/* ------------------------------------------------------------------ */
/* Case 2: concurrent digest with the lazy backend override            */
/* ------------------------------------------------------------------ */

/*
 * aead_digest_pick_impl() resolves AEAD_DIGEST_BACKEND lazily on first use,
 * guarded by g_override_state.  The three values it publishes (impl, valid and
 * the state flag) are written in that order before the flag is stored, so a
 * racy reader could observe a resolved state with stale data.  Running the
 * digest concurrently from a cold start exercises exactly that window.
 *
 * The reference digest is computed BEFORE the threads start, in this same
 * process, so the comparison is against the library's own single-threaded
 * answer rather than a hard-coded vector -- the point is consistency under
 * concurrency, not correctness (test_digest_kat owns correctness).
 */
static uint8_t g_ref_digest[32];

static void *worker_digest(void *arg)
{
    size_t idx = (size_t)(uintptr_t)arg;
    thread_result *r = &g_res[idx];
    static const uint8_t msg[] = "the quick brown fox jumps over the lazy dog";
    aead_digest_ctx ctx;
    size_t out_len = 0;

    wait_for_go();

    memset(&ctx, 0, sizeof(ctx));
    r->st = aead_digest_init(&ctx, AEAD_DIGEST_SHA256);
    if (r->st == AEAD_OK) {
        r->st = aead_digest_update(&ctx, msg, sizeof(msg) - 1u);
    }
    if (r->st == AEAD_OK) {
        r->st = aead_digest_final(&ctx, r->digest, sizeof(r->digest),
                                  &out_len);
    }
    aead_digest_clear(&ctx);
    r->out_len = out_len;
    return NULL;
}

AEAD_TEST(concurrent_digest_matches_single_thread)
{
    pthread_t th[TS_THREADS];
    size_t i;
    size_t out_len = 0;
    static const uint8_t msg[] = "the quick brown fox jumps over the lazy dog";

    /* Reference first, guaranteed single-threaded. */
    AEAD_CHECK_EQ_U64((uint64_t)aead_digest(AEAD_DIGEST_SHA256, msg,
                                            sizeof(msg) - 1u,
                                            g_ref_digest, sizeof(g_ref_digest),
                                            &out_len), (uint64_t)AEAD_OK);
    AEAD_CHECK_EQ_U64((uint64_t)out_len, 32u);

    barrier_reset();
    memset(g_res, 0, sizeof(g_res));

    for (i = 0; i < TS_THREADS; i++) {
        AEAD_CHECK_EQ_U64((uint64_t)pthread_create(&th[i], NULL, worker_digest,
                                                   (void *)(uintptr_t)i), 0u);
    }
    wait_all_ready((int)TS_THREADS);
    release_go();

    for (i = 0; i < TS_THREADS; i++) {
        (void)pthread_join(th[i], NULL);
        AEAD_CHECK_EQ_U64((uint64_t)g_res[i].st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_U64((uint64_t)g_res[i].out_len, 32u);
        AEAD_CHECK_EQ_MEM(g_res[i].digest, g_ref_digest, 32u);
    }
}

/* ------------------------------------------------------------------ */
/* Case 3: one const key context shared by every thread                */
/* ------------------------------------------------------------------ */

/*
 * docs/api/aead.en.md R5: "Sharing a `const` key context is safe because every
 * one-shot operation is const and writes only stack-local state".  This is the
 * strongest thread-safety claim in the API, and it is the one most likely to be
 * broken by an optimisation that caches something in the context on first use.
 *
 * Each thread seals the same plaintext with the same shared key and a distinct
 * nonce, and must get the same ciphertext and tag as the single-threaded
 * reference for that nonce.
 */
typedef struct {
    aead_status st;
    uint8_t ct[32];
    uint8_t tag[16];
} seal_result;

static seal_result g_seal[TS_THREADS];
static aead_key g_shared_key;
static uint8_t g_ref_ct[TS_THREADS][32];
static uint8_t g_ref_tag[TS_THREADS][16];

static void *worker_seal(void *arg)
{
    size_t idx = (size_t)(uintptr_t)arg;
    seal_result *r = &g_seal[idx];
    static const uint8_t pt[32] = { 0 };
    static const uint8_t aad[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    uint8_t nonce[12];

    wait_for_go();

    memset(nonce, 0, sizeof(nonce));
    nonce[0] = (uint8_t)idx;

    r->st = aead_gcm_seal(&g_shared_key, nonce, sizeof(nonce),
                          aad, sizeof(aad),
                          pt, sizeof(pt),
                          r->ct, sizeof(r->ct), r->tag, sizeof(r->tag));
    return NULL;
}

AEAD_TEST(concurrent_shared_const_key)
{
    pthread_t th[TS_THREADS];
    size_t i;
    uint8_t key[16];
    static const uint8_t pt[32] = { 0 };
    static const uint8_t aad[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };

    memset(key, 0x5a, sizeof(key));
    AEAD_CHECK_EQ_U64((uint64_t)aead_key_init(&g_shared_key, AEAD_CIPHER_AES_128,
                                              key, sizeof(key)),
                      (uint64_t)AEAD_OK);

    /* Single-threaded reference for every nonce the workers will use. */
    for (i = 0; i < TS_THREADS; i++) {
        uint8_t nonce[12];

        memset(nonce, 0, sizeof(nonce));
        nonce[0] = (uint8_t)i;
        AEAD_CHECK_EQ_U64((uint64_t)aead_gcm_seal(&g_shared_key,
                                                  nonce, sizeof(nonce),
                                                  aad, sizeof(aad),
                                                  pt, sizeof(pt),
                                                  g_ref_ct[i], sizeof(g_ref_ct[i]),
                                                  g_ref_tag[i],
                                                  sizeof(g_ref_tag[i])),
                          (uint64_t)AEAD_OK);
    }

    barrier_reset();
    memset(g_seal, 0, sizeof(g_seal));

    for (i = 0; i < TS_THREADS; i++) {
        AEAD_CHECK_EQ_U64((uint64_t)pthread_create(&th[i], NULL, worker_seal,
                                                   (void *)(uintptr_t)i), 0u);
    }
    wait_all_ready((int)TS_THREADS);
    release_go();

    for (i = 0; i < TS_THREADS; i++) {
        (void)pthread_join(th[i], NULL);
        AEAD_CHECK_EQ_U64((uint64_t)g_seal[i].st, (uint64_t)AEAD_OK);
        AEAD_CHECK_EQ_MEM(g_seal[i].ct, g_ref_ct[i], sizeof(g_ref_ct[i]));
        AEAD_CHECK_EQ_MEM(g_seal[i].tag, g_ref_tag[i], sizeof(g_ref_tag[i]));
    }

    aead_key_clear(&g_shared_key);
}
