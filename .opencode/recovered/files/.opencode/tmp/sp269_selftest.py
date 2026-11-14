#!/usr/bin/env python3
# SP269: selftest for check-doc-api-comments.py.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-api-comments.py')
FIX = os.path.join(ROOT, '.opencode/tmp/apicomment-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'include/aead'))
os.makedirs(os.path.join(FIX, 'docs/api'))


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

# 1. a commented declaration -> PASS
write('include/aead/aead_demo.h',
      '/* Initialises the context. */\n'
      'AEAD_API aead_status aead_demo_init(aead_demo_ctx *ctx);\n')
rc, out = run_gate()
print('=== 1 commented ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out
assert 'declarations: 1' in out, out

# 2. a detached comment (blank line before the decl) -> FAIL
write('include/aead/aead_demo.h',
      '/* Describes the function below. */\n'
      '\n'
      'AEAD_API aead_status aead_demo_init(aead_demo_ctx *ctx);\n')
rc, out = run_gate()
print('=== 2 detached ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 1, out
assert 'aead_demo_init' in out or 'detached' in out

# 3. a family run under one comment -> PASS
write('include/aead/aead_demo.h',
      '/* One-shot wrappers. */\n'
      'AEAD_API aead_status aead_demo_a(int x);\n'
      'AEAD_API aead_status aead_demo_b(int x);\n')
rc, out = run_gate()
print('=== 3 family run ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out

# 4. an undocumented declaration (no comment, not in docs) -> FAIL
write('include/aead/aead_demo.h',
      'AEAD_API aead_status aead_demo_bare(int x);\n')
rc, out = run_gate()
print('=== 4 undocumented ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 1, out
assert 'aead_demo_bare' in out, 'the undocumented name must be listed'

# 5. undocumented in the header but present in docs -> PASS
write('include/aead/aead_demo.h',
      'AEAD_API aead_status aead_demo_documented(int x);\n')
write('docs/api/aead_demo.en.md',
      '### `aead_demo_documented`\n\nDoes a thing.\n')
rc, out = run_gate()
print('=== 5 documented in docs ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out

print()
print('SELFTEST: PASS')

