#!/usr/bin/env python3
# SP283: probe check-macro-shifts.py.
# 1. A macro with a variable shift and NO guard -> FAIL (correct)?
# 2. A macro with a variable shift hidden behind a nested macro -> missed?
# 3. A macro with a shift by a parenthesised expression -> guard detection?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'

fix = tempfile.mkdtemp(prefix='sp283-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)

# 1. Unguarded variable shift.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    '#define AEAD_BAD(x) ((x) >> n)\n')

txt = io.open(os.path.join(ROOT, 'scripts/check-macro-shifts.py'), encoding='utf-8').read()
mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
io.open(os.path.join(fix, 'gate.py'), 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== 1. unguarded variable shift ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().splitlines()[-2:])

# 2. Shift hidden behind a nested macro (AEAD_FOO(x >> n)).
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    '#define AEAD_INNER(x) ((x) >> n)\n'
    '#define AEAD_OUTER(y) AEAD_INNER(y)\n')
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== 2. shift hidden behind nested macro ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().splitlines()[-2:])

# 3. Shift by a parenthesised expression with a guard.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    '#define AEAD_OK(x) ((n) < 8 ? (x) >> (n) : 0)\n')
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== 3. guarded parenthesised shift ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().splitlines()[-2:])

shutil.rmtree(fix)

