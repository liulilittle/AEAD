#!/usr/bin/env python3
# SP270: selftest for check-internal-comments.py.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-internal-comments.py')
FIX = os.path.join(ROOT, '.opencode/tmp/internalcomment-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'src/core'))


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

# 1. a commented inline function -> PASS
write('src/core/aead_demo.h',
      '/* Validates the header. */\n'
      'static inline int aead_demo_fn(const void *p) { return p != 0; }\n')
rc, out = run_gate()
print('=== 1 commented ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out
assert 'functions: 1' in out, out

# 2. an uncommented inline function -> FAIL
write('src/core/aead_demo.h',
      'static inline int aead_demo_bare(const void *p) { return p != 0; }\n')
rc, out = run_gate()
print('=== 2 uncommented ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 1, out
assert 'aead_demo_bare' in out, 'the bare function must be named'

# 3. a family run under one comment -> PASS
write('src/core/aead_demo.h',
      '/* One-shot wrappers. */\n'
      'static inline int aead_demo_a(int x) { return x; }\n'
      'static inline int aead_demo_b(int x) { return x; }\n')
rc, out = run_gate()
print('=== 3 family run ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out

# 4. a family split by #if/#endif -> PASS (preprocessor does not break a run)
write('src/core/aead_demo.h',
      '/* Arch-specific XOR. */\n'
      '#if A512\n'
      'static inline int aead_demo_x(int x) { return x; }\n'
      '#else\n'
      'static inline int aead_demo_x(int x) { return x; }\n'
      '#endif\n')
rc, out = run_gate()
print('=== 4 family split by #if ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out

# 5. a family split by a non-preprocessor line -> the second is uncovered
write('src/core/aead_demo.h',
      '/* First group. */\n'
      'static inline int aead_demo_a(int x) { return x; }\n'
      '#define AEAD_DEMO_CONST 1u\n'
      'static inline int aead_demo_b(int x) { return x; }\n')
rc, out = run_gate()
print('=== 5 split by #define ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 1, out
assert 'aead_demo_b' in out, 'the uncovered function must be named'

print()
print('SELFTEST: PASS')

