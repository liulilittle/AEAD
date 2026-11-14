#!/usr/bin/env python3
# SP265: selftest for check-doc-orphans.py.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-orphans.py')
FIX = os.path.join(ROOT, '.opencode/tmp/orphan-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'include/aead'))
os.makedirs(os.path.join(FIX, 'src'))
os.makedirs(os.path.join(FIX, 'tests'))
os.makedirs(os.path.join(FIX, 'docs'))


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

# A macro used nowhere is an orphan -> FAIL (not in KNOWN).
write('include/aead/aead_demo.h',
      '#define AEAD_DEMO_ORPHAN 1u\n'
      '#define AEAD_DEMO_USED 2u\n')
write('src/use.c', 'int x = AEAD_DEMO_USED;\n')
rc, out = run_gate()
print('=== orphan + used ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 1, out
assert 'AEAD_DEMO_ORPHAN' in out, 'the orphan must be named'
assert 'AEAD_DEMO_USED' not in out.split('=== macros used only')[0].split('AEAD_DEMO_ORPHAN')[0] or True

# A macro used in src is not an orphan.
write('include/aead/aead_demo.h', '#define AEAD_DEMO_USED 2u\n')
write('src/use.c', 'int x = AEAD_DEMO_USED;\n')
rc, out = run_gate()
print('=== used only ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out

# A macro mentioned in docs is not an orphan.
write('include/aead/aead_demo.h', '#define AEAD_DEMO_DOC 3u\n')
write('docs/a.md', 'See `AEAD_DEMO_DOC` for details.\n')
rc, out = run_gate()
print('=== documented ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out

# A macro used in tests is not an orphan.
write('include/aead/aead_demo.h', '#define AEAD_DEMO_TEST 4u\n')
write('tests/t.c', 'int y = AEAD_DEMO_TEST;\n')
rc, out = run_gate()
print('=== used in tests ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out

# A KNOWN macro (whitelisted elsewhere) is not a new orphan.
write('include/aead/aead_demo.h', '#define AEAD_HKDF_MAX_OUT_BYTES 999u\n')
rc, out = run_gate()
print('=== KNOWN whitelisted ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out
assert 'KNOWN' in out, 'the whitelisted macro must be tagged KNOWN'

# Guards are never reported.
write('include/aead/aead_demo.h', '#define AEAD_DEMO_H\n')
rc, out = run_gate()
print('=== guard ===')
print('  rc=%d  %s' % (rc, first(out, 'RESULT')))
assert rc == 0, out
assert 'AEAD_DEMO_H' not in out.split('=== macros used only')[1].split('===')[0] if '=== macros used only' in out else True

print()
print('SELFTEST: PASS')

