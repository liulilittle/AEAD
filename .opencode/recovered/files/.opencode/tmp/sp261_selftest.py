#!/usr/bin/env python3
# SP261: selftest for check-doc-signatures.py.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-signatures.py')
FIX = os.path.join(ROOT, '.opencode/tmp/sig-fixture')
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


print('=== real tree ===')
r = subprocess.run([sys.executable, GATE], capture_output=True, text=True, timeout=120)
print('  rc=%d  %s' % (r.returncode, (r.stdout + r.stderr).strip().splitlines()[0]))
assert r.returncode == 0

# Baseline: a matching signature passes.
write('include/aead/aead_demo.h',
      '#define AEAD_DEMO_SIG_BYTES 64\n'
      'typedef struct aead_demo_ctx aead_demo_ctx;\n'
      'int aead_demo_sign(uint8_t sig[AEAD_DEMO_SIG_BYTES], const uint8_t *msg, size_t len);\n')
write('docs/api/aead_demo.en.md',
      '```c\n'
      'int aead_demo_sign(uint8_t sig[64], const uint8_t *msg, size_t len);\n'
      '```\n')
rc, out = run_gate()
print('=== matching (numeric vs macro, name stripped) ===')
print('  rc=%d' % rc)
assert rc == 0, out

# A wrong parameter count must fail.
write('docs/api/aead_demo.en.md',
      '```c\n'
      'int aead_demo_sign(uint8_t sig[64], const uint8_t *msg);\n'
      '```\n')
rc, out = run_gate()
print('=== wrong parameter count ===')
print('  rc=%d  %s' % (rc, [l for l in out.splitlines() if 'mismatch' in l or ':: ' in l][:2]))
assert rc == 1, out
assert 'aead_demo_sign' in out, 'the drifted name must be named'

# A wrong return type must fail.
write('docs/api/aead_demo.en.md',
      '```c\n'
      'void aead_demo_sign(uint8_t sig[64], const uint8_t *msg, size_t len);\n'
      '```\n')
rc, out = run_gate()
print('=== wrong return type ===')
print('  rc=%d' % rc)
assert rc == 1, out

# Array decay: doc "uint8_t sig[64]" must equal header "uint8_t *sig".
write('docs/api/aead_demo.en.md',
      '```c\n'
      'int aead_demo_sign(uint8_t sig[64], const uint8_t *msg, size_t len);\n'
      '```\n')
rc, out = run_gate()
print('=== array decay accepted ===')
print('  rc=%d' % rc)
assert rc == 0, out

# An abbreviated (...) prototype is skipped, not reported.
write('docs/api/aead_demo.en.md',
      '```c\n'
      'int aead_demo_sign(...);\n'
      '```\n')
rc, out = run_gate()
print('=== abbreviation skipped ===')
print('  rc=%d  skipped=%s' % (rc, [l for l in out.splitlines() if 'skipped' in l][0].strip()))
assert rc == 0, out
assert '1' in [l for l in out.splitlines() if 'skipped' in l][0], 'the abbreviation must be counted'

# zh is checked too.
write('docs/api/aead_demo.en.md',
      '```c\n'
      'int aead_demo_sign(uint8_t sig[64], const uint8_t *msg, size_t len);\n'
      '```\n')
write('docs/api/aead_demo.zh.md',
      '```c\n'
      'int aead_demo_sign(uint8_t sig[64], const uint8_t *msg);\n'
      '```\n')
rc, out = run_gate()
print('=== zh drift ===')
print('  rc=%d  %s' % (rc, [l for l in out.splitlines() if 'zh.md' in l][:1]))
assert rc == 1, out
assert 'aead_demo.zh.md' in out, 'the zh drift must be named'

print()
print('SELFTEST: PASS')

