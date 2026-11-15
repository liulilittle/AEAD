/*
 * aead_atomic.h -- the one portable 32-bit atomic primitive set.
 *
 * C99 has no atomics, so this file provides the three operations the library
 * actually needs (load-acquire, store-release, compare-and-swap) over a
 * uint32_t, with one implementation per compiler family.
 *
 * Why this header exists: three translation units had grown their own private
 * copy (src/core/aead_cpu.c as aead_atomic_*, src/core/aead_init.c as
 * aead_init_*, and src/soft/digest_api.c which used __atomic_* directly with no
 * MSVC fallback at all).  The first two had correct _Interlocked* branches; the
 * third did not, so an MSVC build failed at digest_api.c:244 with
 * "C4013: __atomic_load_n undefined".  Keeping three copies is what allowed one
 * of them to miss the portability work -- so there is now one copy.
 *
 * Memory ordering maps as follows:
 *   load-acquire  -> __atomic_load_n(ACQUIRE)      / _InterlockedCompareExchange(p,0,0)
 *   store-release -> __atomic_store_n(RELEASE)     / _InterlockedExchange
 *   CAS           -> __atomic_compare_exchange_n   / _InterlockedCompareExchange
 *
 * Only these three exist because only these three are needed.  The backend use
 * counters are uint64_t and keep their own _InterlockedIncrement64 branch in
 * aead_backend_hooks.c; a 32-bit helper would silently truncate them.
 *
 * _Interlocked* operate on a long, which is 32 bits on Win32 and Win64 (LLP64),
 * so the cast is exact.  These are full barriers, which is stronger than the
 * acquire/release the callers need -- correct, and these are cold paths.
 *
 * AEAD_SINGLE_THREADED / AEAD_SINGLE_THREADED_INIT collapse everything to plain
 * accesses for builds that guarantee single-threaded initialisation.
 *
 * NOT installed and NOT part of the ABI.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_ATOMIC_H
#define AEAD_ATOMIC_H

#include <stdint.h>

/* AEAD_INLINE (static inline) rather than plain static: a translation unit that
 * needs only one or two of the three primitives would otherwise trip
 * -Werror=unused-function for the rest. */
#include "../../include/aead/aead_common.h"

#if defined(AEAD_SINGLE_THREADED) || defined(AEAD_SINGLE_THREADED_INIT)
#  define AEAD_ATOMIC_PLAIN 1
#elif defined(_MSC_VER)
#  include <intrin.h>
#elif defined(__GNUC__) || defined(__clang__)
#  define AEAD_ATOMIC_GNU 1
#else
#  define AEAD_ATOMIC_PLAIN 1
#endif

/* Acquire-load *p, or a plain read in the single-threaded build. */
AEAD_INLINE uint32_t aead_atomic_load_u32(const uint32_t *p)
{
#if defined(AEAD_ATOMIC_GNU)
    return __atomic_load_n(p, __ATOMIC_ACQUIRE);
#elif defined(_MSC_VER) && !defined(AEAD_ATOMIC_PLAIN)
    return (uint32_t)_InterlockedCompareExchange((volatile long *)(void *)p,
                                                 0, 0);
#else
    return *p;
#endif
}

/* Release-store v to *p, or a plain write in the single-threaded build. */
AEAD_INLINE void aead_atomic_store_u32(uint32_t *p, uint32_t v)
{
#if defined(AEAD_ATOMIC_GNU)
    __atomic_store_n(p, v, __ATOMIC_RELEASE);
#elif defined(_MSC_VER) && !defined(AEAD_ATOMIC_PLAIN)
    (void)_InterlockedExchange((volatile long *)(void *)p, (long)v);
#else
    *p = v;
#endif
}

/* Returns 1 when the store happened, 0 when *p already held `want`. */
AEAD_INLINE int aead_atomic_cas_u32(uint32_t *p, uint32_t want, uint32_t v)
{
#if defined(AEAD_ATOMIC_GNU)
    return __atomic_compare_exchange_n(p, &want, v, 0,
                                       __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)
           ? 1 : 0;
#elif defined(_MSC_VER) && !defined(AEAD_ATOMIC_PLAIN)
    return _InterlockedCompareExchange((volatile long *)(void *)p, (long)v,
                                       (long)want) == (long)want ? 1 : 0;
#else
    if (*p == want) {
        *p = v;
        return 1;
    }
    return 0;
#endif
}

#endif /* AEAD_ATOMIC_H */
