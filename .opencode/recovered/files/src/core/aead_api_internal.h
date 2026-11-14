/*
 * aead_api_internal.h -- private helpers shared by the Phase 5 public API
 * translation units (block primitives, ChaCha20, Poly1305, CMAC/GHASH/POLYVAL,
 * XTS).
 *
 * NOT installed and NOT part of the ABI.  It exists so the poison test backend
 * and the per-backend use counters are reachable from every new entry point
 * without each file inventing its own copy of the id.
 *
 * Copyright waived (CC0-1.0).
 */
#ifndef AEAD_API_INTERNAL_H
#define AEAD_API_INTERNAL_H

#include "aead_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The poison backend id.  aead_cpu.h defines AEAD_BACKEND_POISON to this value
 * inside `#ifdef AEAD_ENABLE_TEST_HOOKS`; the numeric value is restated here so
 * code that must exist in every build (the public symbol set) can name it
 * without depending on that switch.
 */
#define AEAD_POISON_BACKEND_ID 0xFFu

/* 1 when a context has latched the poison backend. */
AEAD_INLINE int aead_backend_is_poison(aead_backend backend)
{
    return (unsigned)backend == AEAD_POISON_BACKEND_ID ? 1 : 0;
}

/*
 * Count one kernel invocation for `backend` (poison lands in slot AUTO).
 *
 * Called from the counting shims in aead_dispatch.c, which is the one place
 * that sees every kernel-table dispatch.  See aead_dispatch.c for why the
 * increment lives there and not in the individual entry points.
 */
void aead_backend_note_use(aead_backend backend);

/*
 * Prototypes for the two aead_cpu.h test hooks.  They are restated here
 * because aead_cpu.h only declares them under AEAD_ENABLE_TEST_HOOKS, while
 * the definitions must exist in every build (they are part of the published
 * symbol set).  Identical declarations, so a hooks-enabled build sees both.
 */
const uint64_t *aead_backend_use_counts(void);
aead_status aead_backend_force_poison(void);

/* 1 while aead_backend_force_poison() is in effect. */
int aead_backend_poison_armed(void);

/* Undo aead_backend_force_poison().  Internal: used by the tests and by the
 * dispatcher when a caller asks for AEAD_BACKEND_AUTO explicitly. */
void aead_backend_poison_disarm(void);

/*
 * dbl(): multiply a 128-bit block by x in GF(2^128) with the CMAC / IEEE 1619
 * convention (left shift, xor 0x87 when the top bit falls out).  Defined in
 * src/aead/aead_common.c and declared to that layer in aead_modes_internal.h;
 * restated here because XTS in src/modes needs exactly the same operation and
 * duplicating it would be a chance for the two copies to diverge.
 */
void aead_dbl_128(uint8_t out[16], const uint8_t in[16]);

#endif
 * Common entry guard: returns AEAD_ERR_INTERNAL when the context latched the
 * poison backend (that is the whole point of the hook: the call must fail on
 * the dispatch path, not succeed through a direct kernel call).
 */
AEAD_INLINE aead_status aead_poison_check(aead_backend backend)
{
    return aead_backend_is_poison(backend) ? AEAD_ERR_INTERNAL : AEAD_OK;
}

#ifdef __cplusplus
}
#endif

#endif /* AEAD_API_INTERNAL_H */
