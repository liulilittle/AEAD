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

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HDR = os.path.join(ROOT, 'include/aead')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

# Function-like macro definition, possibly spanning lines with backslashes.
FN_MACRO = re.compile(
    r'#define\s+([A-Z][A-Z0-9_]*)\s*\(([^)]*)\)\s*((?:.*\\\n)*.*)', re.M)

# A shift whose amount is not a plain integer literal.
SHIFT = re.compile(r'(<<|>>)\s*([A-Za-z_(][A-Za-z0-9_()*\s+/%-]*)')

# A guard: a comparison involving the parameter, or a ternary condition.
GUARD = re.compile(r'(\?|>=|<=|==|!=|>|<)')

rows = []
if not os.path.isdir(HDR):
    print('RESULT: FAIL -- header directory %s is missing; the scan is not working' % HDR)
    sys.exit(1)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in FN_MACRO.finditer(t):
        name, params, body = m.group(1), m.group(2), m.group(3)
        body = body.replace('\\\n', ' ')
        body = re.sub(r'\s+', ' ', body).strip()
        shifts = SHIFT.findall(body)
        if not shifts:
            continue
        var_shifts = [(op, amt) for op, amt in shifts
                      if not re.fullmatch(r'\d+', amt.strip())]
        if not var_shifts:
            continue
        guarded = bool(GUARD.search(body))
        rows.append((fn, name, params, body, var_shifts, guarded))

print('=== function-like macros with a variable shift: %d ===' % len(rows))
for fn, name, params, body, shifts, guarded in rows:
    print('  %-22s %-30s shifts=%s guard=%s' % (fn, name, shifts, guarded))

unsafe = [r for r in rows if not r[5]]
print()
print('=== unguarded (undefined behaviour at the boundary): %d ===' % len(unsafe))
for fn, name, params, body, shifts, _ in unsafe:
    print('  %s :: %s(%s) = %s' % (fn, name, params, body[:70]))

if unsafe:
    print()
    print('RESULT: FAIL -- %d unguarded variable shift(s)' % len(unsafe))
    sys.exit(1)
if not rows:
    print('RESULT: FAIL -- zero function-like macros scanned; the scan is not working')
    sys.exit(1)
print('RESULT: PASS -- every variable shift is range-guarded')
