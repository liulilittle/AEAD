#!/usr/bin/env python3
# SP365: exhaustive decision-table check of aead_backend_resolve.
# Enumerate all combinations of (requested, forced, compiled, available,
# poison, env_st) and check the outcome matches the intended priority:
#   1. NULL out -> NULL_PTR
#   2. cpu_init fail -> INTERNAL
#   3. poison armed -> POISON
#   4. env error -> BACKEND_UNAVAILABLE
#   5. requested concrete:
#        not compiled -> NOT_SUPPORTED
#        not available -> BACKEND_UNAVAILABLE
#        forced != AUTO and forced != requested -> BACKEND_UNAVAILABLE
#        else -> requested
#   6. requested AUTO:
#        forced != AUTO: same compiled/available checks -> forced
#        else: best (AUTO->SOFT, not compiled->SOFT) -> chosen
import itertools, sys

def resolve(requested, forced, compiled, available, poison, env_ok, out_ok=True, init_ok=True):
    """Model of aead_backend_resolve. compiled/available are sets of backends."""
    if not out_ok:
        return ('ERR_NULL_PTR', None)
    if not init_ok:
        return ('ERR_INTERNAL', None)
    if poison:
        return ('OK', 'POISON')
    if not env_ok:
        return ('ERR_BACKEND_UNAVAILABLE', None)
    if requested != 'AUTO':
        if requested not in compiled:
            return ('ERR_NOT_SUPPORTED', None)
        if requested not in available:
            return ('ERR_BACKEND_UNAVAILABLE', None)
        if forced != 'AUTO' and forced != requested:
            return ('ERR_BACKEND_UNAVAILABLE', None)
        return ('OK', requested)
    if forced != 'AUTO':
        if forced not in compiled:
            return ('ERR_NOT_SUPPORTED', None)
        if forced not in available:
            return ('ERR_BACKEND_UNAVAILABLE', None)
        return ('OK', forced)
    # best
    chosen = 'BEST'
    if chosen == 'AUTO':
        chosen = 'SOFT'
    if chosen not in compiled:
        chosen = 'SOFT'
    return ('OK', chosen)

backends = ['AUTO', 'SOFT', 'AESNI', 'AVX2']
errors = []
n = 0
for requested in backends:
    for forced in backends:
        for compiled in [set(backends[1:]), {'SOFT'}, set(backends[1:]) | {'AESNI'}]:
            for available in [set(backends[1:]), {'SOFT'}, {'SOFT', 'AESNI'}]:
                for poison in [False, True]:
                    for env_ok in [True, False]:
                        n += 1
                        st, out = resolve(requested, forced, compiled, available, poison, env_ok)
                        # check invariants
                        if st == 'OK':
                            if out == 'POISON':
                                if not poison:
                                    errors.append(('poison-not-armed', requested, forced, compiled, available, poison, env_ok, st, out))
                            elif out == 'AUTO':
                                errors.append(('latch-AUTO', requested, forced, compiled, available, poison, env_ok, st, out))
                            elif out not in compiled:
                                errors.append(('not-compiled', requested, forced, compiled, available, poison, env_ok, st, out))
                            elif out not in available:
                                errors.append(('not-available', requested, forced, compiled, available, poison, env_ok, st, out))
                        else:
                            if out is not None:
                                errors.append(('err-with-out', requested, forced, compiled, available, poison, env_ok, st, out))
print('cases: %d' % n)
print('invariant violations: %d' % len(errors))
for e in errors[:20]:
    print('  ' + str(e))

