#!/usr/bin/env python3
# SP413: model aead_backend_resolve priority chain and verify branch coverage.
#
# Order:
#   1. out == NULL -> ERR_NULL_PTR
#   2. cpu_init != OK -> ERR_INTERNAL
#   3. poison_armed -> POISON (0xFF)
#   4. env_status != OK -> ERR_BACKEND_UNAVAILABLE
#   5. requested != AUTO:
#      a. !compiled(requested) -> ERR_NOT_SUPPORTED
#      b. !available(requested) -> ERR_BACKEND_UNAVAILABLE
#      c. forced != AUTO && forced != requested -> ERR_BACKEND_UNAVAILABLE
#      d. -> requested
#   6. forced != AUTO:
#      a. !compiled(forced) -> ERR_NOT_SUPPORTED
#      b. !available(forced) -> ERR_BACKEND_UNAVAILABLE
#      c. -> forced
#   7. chosen = best(); if AUTO -> SOFT; if !compiled -> SOFT; -> chosen

def resolve(requested, out_null=False, cpu_init_ok=True, poison=False,
           env_status_ok=True, compiled=None, available=None, forced='AUTO',
           best='AESNI'):
    if compiled is None:
        compiled = lambda b: b != 'SOFT' or True
    if available is None:
        available = lambda b: True
    if out_null:
        return 'ERR_NULL_PTR'
    if not cpu_init_ok:
        return 'ERR_INTERNAL'
    if poison:
        return 'POISON'
    if not env_status_ok:
        return 'ERR_BACKEND_UNAVAILABLE'
    if requested != 'AUTO':
        if not compiled(requested):
            return 'ERR_NOT_SUPPORTED'
        if not available(requested):
            return 'ERR_BACKEND_UNAVAILABLE'
        if forced != 'AUTO' and forced != requested:
            return 'ERR_BACKEND_UNAVAILABLE'
        return requested
    if forced != 'AUTO':
        if not compiled(forced):
            return 'ERR_NOT_SUPPORTED'
        if not available(forced):
            return 'ERR_BACKEND_UNAVAILABLE'
        return forced
    chosen = best
    if chosen == 'AUTO':
        chosen = 'SOFT'
    if not compiled(chosen):
        chosen = 'SOFT'
    return chosen

cases = [
    # (desc, kwargs, expected)
    ('out NULL', dict(out_null=True), 'ERR_NULL_PTR'),
    ('cpu_init fail', dict(cpu_init_ok=False), 'ERR_INTERNAL'),
    ('poison armed', dict(poison=True), 'POISON'),
    ('env bad', dict(env_status_ok=False), 'ERR_BACKEND_UNAVAILABLE'),
    ('requested=VAES not compiled', dict(requested='VAES', compiled=lambda b: b == 'AESNI'), 'ERR_NOT_SUPPORTED'),
    ('requested=VAES not available', dict(requested='VAES', available=lambda b: b == 'AESNI'), 'ERR_BACKEND_UNAVAILABLE'),
    ('requested=VAES forced=GFNI', dict(requested='VAES', forced='GFNI'), 'ERR_BACKEND_UNAVAILABLE'),
    ('requested=VAES forced=VAES', dict(requested='VAES', forced='VAES'), 'VAES'),
    ('requested=AUTO forced=GFNI', dict(forced='GFNI'), 'GFNI'),
    ('requested=AUTO forced=GFNI not compiled', dict(forced='GFNI', compiled=lambda b: b == 'AESNI'), 'ERR_NOT_SUPPORTED'),
    ('requested=AUTO forced=GFNI not available', dict(forced='GFNI', available=lambda b: b == 'AESNI'), 'ERR_BACKEND_UNAVAILABLE'),
    ('AUTO best=AESNI', dict(best='AESNI'), 'AESNI'),
    ('AUTO best=AUTO -> SOFT', dict(best='AUTO'), 'SOFT'),
    ('AUTO best=GFNI not compiled -> SOFT', dict(best='GFNI', compiled=lambda b: b == 'AESNI'), 'SOFT'),
]
allok = True
for desc, kw, want in cases:
    got = resolve(**kw)
    match = got == want
    allok = allok and match
    print('  %-42s -> %-26s want %-26s %s' % (desc, got, want, 'OK' if match else 'FAIL'))
print()
print('all OK: %s' % allok)

