#!/usr/bin/env python3
# SP266: function-like macro shift-safety gate.
#
# For every function-like public macro in include/aead/*.h whose body contains
# a shift `>>` or `<<` by a non-constant amount, require a guard that keeps the
# shift amount inside the type's width.  An unguarded shift by a variable is
# undefined behaviour and silently yields a wrong value at the boundary
# (AEAD_CCM_MAX_BYTES_FOR_L(9) returned 255 before the guard was added).
#
# This is a REPORT with a FAIL only for macros that both shift by a variable
# and lack any range guard.
import io, os, re, sys

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

# Function-like macro definition, possibly spanning lines with backslashes.
FN_MACRO = re.compile(
    r'#define\s+([A-Z][A-Z0-9_]*)\s*\(([^)]*)\)\s*((?:.*\\\n)*.*)', re.M)

# A shift by a numeric literal or by a variable-ish expression. Both are
# matched so the filter below has real work to do: a constant shift cannot be
# undefined behaviour, a variable one can.
SHIFT = re.compile(r'(<<|>>)\s*(\d+[uUlL]*|[A-Za-z_(][A-Za-z0-9_()*\s+/%-]*)')

# A guard: a comparison or ternary condition. The shift operators must be
# removed first, or their `>`/`>>` would count as a guard.
GUARD = re.compile(r'(\?|>=|<=|==|!=|>|<)')


def has_guard(body):
    """True when the body contains a comparison/ternary outside any shift."""
    stripped = re.sub(r'<<|>>', ' ', body)
    return bool(GUARD.search(stripped))

rows = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
        name, params, body = m.group(1), m.group(2), m.group(3)
        body = body.replace('\\\n', ' ')
        name, params, body = m.group(1), m.group(2), m.group(3)
        body = body.replace('\\\n', ' ')
        body = re.sub(r'\s+', ' ', body).strip()
        shifts = SHIFT.findall(body)
        var_shifts = [(op, amt) for op, amt in shifts
                      if not re.fullmatch(r'\d+', amt.strip())]
        var_shifts = [(op, amt) for op, amt in shifts
                      if not re.fullmatch(r'\d+[uUlL]*', amt.strip())]
        guarded = has_guard(body)
        rows.append((fn, name, params, body, var_shifts, guarded))
        guarded = has_guard(body)
print('=== function-like macros with a variable shift: %d ===' % len(rows))
for fn, name, params, body, shifts, guarded in rows:
    print('  %-22s %-30s shifts=%s guard=%s' % (fn, name, shifts, guarded))
for fn, name, params, body, shifts, guarded in rows:
    print('  %-22s %-30s shifts=%s guard=%s' % (fn, name, shifts, guarded))
print()
print('=== unguarded (undefined behaviour at the boundary): %d ===' % len(unsafe))
for fn, name, params, body, shifts, _ in unsafe:
print('=== unguarded (undefined behaviour at the boundary): %d ===' % len(unsafe))
for fn, name, params, body, shifts, _ in unsafe:
    print('  %s :: %s(%s) = %s' % (fn, name, params, body[:70]))

if unsafe:
    print()
    print('RESULT: FAIL -- %d unguarded variable shift(s)' % len(unsafe))
    sys.exit(1)
print('RESULT: PASS -- every variable shift is range-guarded')
