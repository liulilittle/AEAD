/*
 * aead_backend_hooks.c -- the test-hook surface of aead_cpu.h:
 * aead_backend_use_counts() and aead_backend_force_poison().
 *
 * CONTRACT NOTE (see src/api/CONTRACT_NOTES.md item 1).  aead_cpu.h declares
 * both functions only inside `#ifdef AEAD_ENABLE_TEST_HOOKS`, but they are
 * part of the published symbol set a build must define: a caller compiled with
 * the hooks enabled has to link.  They are therefore defined unconditionally,
 * and the *behaviour* stays opt-in:
 *
 *   - with AEAD_ENABLE_TEST_HOOKS defined, aead_backend_force_poison() arms
 *     the poison backend and returns AEAD_OK.  AEAD_BUILD_TESTS=ON implies
 *     AEAD_ENABLE_TEST_HOOKS in CMake, so a default *test* build does export
 *     the hook behaviour; a non-test build does not;
 *   - without it, the function returns AEAD_ERR_NOT_SUPPORTED, so a shipped
 *     build cannot be switched into a failing backend by accident.
 *
 * The counter table is library-owned and exactly AEAD_BACKEND_COUNT entries
 * (aead_cpu.h).  Slot AEAD_BACKEND_AUTO (index 0) absorbs poison invocations,
 * because no real context ever latches AUTO (dispatch rule D2) and the poison
 * id 0xFF is deliberately outside the table.
 *
 * SCOPE.  Counters are incremented at the dispatch point of every public
 * primitive added in Phase 5 (block, ChaCha20, Poly1305, CMAC/GHASH/POLYVAL,
 * XTS).  The pre-existing AEAD constructions in src/aead and the portable
 * kernels in src/soft are owned by other agents and are not instrumented; a
 * "kernel ran" proof for those still needs the per-kernel counters the header
 * describes.
 *
 * Copyright waived (CC0-1.0).
 */
#include "aead_api_internal.h"

#include <stddef.h>
#include <stdint.h>

static uint64_t g_use_counts[(size_t)AEAD_BACKEND_COUNT];
static uint32_t g_poison_armed = 0u;

void aead_backend_note_use(aead_backend backend)
{
#if defined(AEAD_ENABLE_TEST_HOOKS)
    unsigned id = (unsigned)backend;

    if (id >= (unsigned)AEAD_BACKEND_COUNT) {
        id = (unsigned)AEAD_BACKEND_AUTO;
    }
#if defined(AEAD_SINGLE_THREADED) || defined(AEAD_SINGLE_THREADED_INIT)
    g_use_counts[id]++;
#elif defined(__GNUC__) || defined(__clang__)
    (void)__atomic_add_fetch(&g_use_counts[id], 1u, __ATOMIC_RELAXED);
#elif defined(_MSC_VER)
    (void)_InterlockedIncrement64((volatile __int64 *)&g_use_counts[id]);
#else
    g_use_counts[id]++;
#endif
#else
    /* aead_cpu.h: "the default build contains none of this code".  The symbol
     * must still exist (it is part of the published set), but a shipped build
     * pays nothing: no atomic, no table update. */
    (void)backend;
#endif
}

int aead_backend_poison_armed(void)
{
    return g_poison_armed != 0u ? 1 : 0;
}

const uint64_t *aead_backend_use_counts(void)
{
    return g_use_counts;
}

aead_status aead_backend_force_poison(void)
{
#if defined(AEAD_ENABLE_TEST_HOOKS)
    g_poison_armed = 1u;
    return AEAD_OK;
#else
    return AEAD_ERR_NOT_SUPPORTED;
#endif
}

void aead_backend_poison_disarm(void)
{
    g_poison_armed = 0u;
}
