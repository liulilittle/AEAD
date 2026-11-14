#!/usr/bin/env python3
# SP268: selftest for check-doc-enum-comments.py.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-enum-comments.py')
FIX = os.path.join(ROOT, '.opencode/tmp/enumcomment-fixture')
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

# 1. trailing comment on the member line -> PASS
write('include/aead/aead_demo.h',
      'typedef enum aead_demo {\n'
      '    AEAD_DEMO_A = 0,   /* first */\n'
      '    AEAD_DEMO_B = 1    /* second */\n'
      '} aead_demo;\n')
rc, out = run_gate()
print('=== 1 trailing comments ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out
assert 'members: 2' in out, out

# 2. a group header -> allowed
write('include/aead/aead_demo.h',
      'typedef enum aead_demo {\n'
      '    /* First group */\n'
      '    AEAD_DEMO_A = 0,\n'
      '    AEAD_DEMO_B = 1\n'
      '} aead_demo;\n')
rc, out = run_gate()
print('=== 2 group header ===')
print('  rc=%d  headers=%s' % (rc, first(out, 'group headers')))
assert rc == 0, out
assert '1' in first(out, 'group headers'), out

# 3. a detached comment naming a member -> FAIL
write('include/aead/aead_demo.h',
      'typedef enum aead_demo {\n'
      '    /* AEAD_DEMO_A is the first */\n'
      '    AEAD_DEMO_A = 0,\n'
      '    AEAD_DEMO_B = 1\n'
      '} aead_demo;\n')
rc, out = run_gate()
print('=== 3 detached member comment ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 1, out
assert 'AEAD_DEMO_A' in out, 'the drifted member must be named'
assert '1' in first(out, 'detached'), out

# 4. a multi-line comment opener -> not flagged
write('include/aead/aead_demo.h',
      'typedef enum aead_demo {\n'
      '    /* AEAD_DEMO_A is the first.\n'
      '     * It has a long description. */\n'
      '    AEAD_DEMO_A = 0\n'
      '} aead_demo;\n')
rc, out = run_gate()
print('=== 4 multi-line opener ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out

print()
print('SELFTEST: PASS')

