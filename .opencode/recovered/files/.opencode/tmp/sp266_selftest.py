#!/usr/bin/env python3
# SP266: selftest for check-macro-shifts.py.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-macro-shifts.py')
FIX = os.path.join(ROOT, '.opencode/tmp/shift-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'include/aead'))


def run_gate(root=None):
    src = io.open(GATE, encoding='utf-8').read()
    src = src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % (root or FIX))
    tmp = os.path.join(FIX, 'gate.py')
    io.open(tmp, 'w', encoding='utf-8').write(src)
    r = subprocess.run([sys.executable, tmp], capture_output=True, text=True, timeout=60)
    return r.returncode, r.stdout + r.stderr


def write(path, text):
    p = os.path.join(FIX, path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    io.open(p, 'w', encoding='utf-8').write(text)


def first(out, marker):
    for l in out.splitlines():
        if marker in l:
            return l.strip()
    return ''


print('=== real tree ===')
r = subprocess.run([sys.executable, GATE], capture_output=True, text=True, timeout=120)
print('  rc=%d  %s' % (r.returncode, (r.stdout + r.stderr).strip().splitlines()[-1][:70]))
assert r.returncode == 0

# 1. guarded variable shift -> PASS
write('include/aead/aead_demo.h',
      '#define AEAD_DEMO_GUARDED(L) \\\n'
      '    (((unsigned)(L) >= 2u && (unsigned)(L) <= 8u) \\\n'
      '         ? ((~(uint64_t)0) >> (64u - 8u * (unsigned)(L))) \\\n'
      '         : (~(uint64_t)0))\n')
rc, out = run_gate()
print('=== 1 guarded ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out
assert 'unguarded' in out and '0' in first(out, 'unguarded'), out

# 2. unguarded variable shift -> FAIL
write('include/aead/aead_demo.h',
      '#define AEAD_DEMO_UNGUARDED(L) \\\n'
      '    ((~(uint64_t)0) >> (64u - 8u * (unsigned)(L)))\n')
rc, out = run_gate()
print('=== 2 unguarded ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 1, out
assert 'AEAD_DEMO_UNGUARDED' in out, 'the unsafe macro must be named'
assert '1' in first(out, 'unguarded'), out

# 3. constant shift -> not reported (no variable involved)
write('include/aead/aead_demo.h',
      '#define AEAD_DEMO_CONST ((~(uint64_t)0) >> 56u)\n')
rc, out = run_gate()
print('=== 3 constant shift ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out
assert 'AEAD_DEMO_CONST' not in out, 'a constant shift must not be reported'

# 4. object-like macro with a shift -> not reported (not function-like)
write('include/aead/aead_demo.h',
      '#define AEAD_DEMO_OBJ (~(uint64_t)0 >> 8u)\n')
rc, out = run_gate()
print('=== 4 object-like ===')
print('  rc=%d' % rc)
assert rc == 0, out

# 5. guard present but shift still variable -> PASS (guard is what matters)
write('include/aead/aead_demo.h',
      '#define AEAD_DEMO_G(L) ((L) > 0 ? ((~(uint64_t)0) >> (8u * (unsigned)(L))) : 0u)\n')
rc, out = run_gate()
print('=== 5 guarded by ternary ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out

print()
print('SELFTEST: PASS')

