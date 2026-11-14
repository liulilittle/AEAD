#!/usr/bin/env python3
# SP260: selftest for the unused-macro report and its whitelist self-check.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-macro-usage.py')

FIX = os.path.join(ROOT, '.opencode/tmp/macro-usage-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(os.path.join(FIX, 'include/aead'))
os.makedirs(os.path.join(FIX, 'src'))


def run_gate():
    src = io.open(GATE, encoding='utf-8').read()
    src = src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % FIX)
    tmp = os.path.join(FIX, 'gate.py')
    io.open(tmp, 'w', encoding='utf-8').write(src)
    r = subprocess.run([sys.executable, tmp], capture_output=True, text=True, timeout=60)
    return r.returncode, r.stdout + r.stderr


print('=== real tree ===')
r = subprocess.run([sys.executable, GATE], capture_output=True, text=True, timeout=120)
print('  rc=%d  %s' % (r.returncode, (r.stdout + r.stderr).strip().splitlines()[-1][:70]))
assert r.returncode == 0

# A macro that is unused and NOT whitelisted must be reported as such.
io.open(os.path.join(FIX, 'include/aead/aead_demo.h'), 'w', encoding='utf-8').write(
    '#define AEAD_DEMO_USED 1u\n#define AEAD_DEMO_UNUSED 2u\n')
io.open(os.path.join(FIX, 'src/use.c'), 'w', encoding='utf-8').write(
    'int x = AEAD_DEMO_USED;\n')
rc, out = run_gate()
print('=== unwhitelisted unused macro ===')
print('  rc=%d' % rc)
for l in out.strip().splitlines()[:6]:
    print('    ' + l[:80])
assert rc == 0, 'a report, not a failure'
assert 'AEAD_DEMO_UNUSED' in out, 'the unused macro must be reported'
assert '(no reason recorded)' in out, 'it must be marked as having no reason'

# A whitelisted entry whose macro NO LONGER EXISTS must fail.
src = io.open(GATE, encoding='utf-8').read()
tmp_gate = os.path.join(FIX, 'gate2.py')
io.open(tmp_gate, 'w', encoding='utf-8').write(
    src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % FIX)
       .replace("'AEAD_AES_BCAST_BYTES':", "'AEAD_DEMO_GHOST':"))
r2 = subprocess.run([sys.executable, tmp_gate], capture_output=True, text=True, timeout=60)
print('=== whitelist entry for a nonexistent macro ===')
print('  rc=%d  %s' % (r2.returncode, (r2.stdout + r2.stderr).strip().splitlines()[-1][:70]))
assert r2.returncode == 1, 'a whitelist entry for a missing macro must fail'
assert 'AEAD_DEMO_GHOST' in (r2.stdout + r2.stderr), 'the ghost must be named'

# A whitelisted entry whose macro GAINED a caller must fail.
io.open(os.path.join(FIX, 'src/use.c'), 'w', encoding='utf-8').write(
    'int x = AEAD_DEMO_UNUSED;\n')
tmp_gate3 = os.path.join(FIX, 'gate3.py')
io.open(tmp_gate3, 'w', encoding='utf-8').write(
    src.replace("ROOT = '/mnt/f/AEAD'", "ROOT = '%s'" % FIX)
       .replace("'AEAD_AES_BCAST_BYTES':", "'AEAD_DEMO_UNUSED':"))
r3 = subprocess.run([sys.executable, tmp_gate3], capture_output=True, text=True, timeout=60)
print('=== whitelist entry for a macro that gained a caller ===')
print('  rc=%d  %s' % (r3.returncode, (r3.stdout + r3.stderr).strip().splitlines()[-1][:70]))
assert r3.returncode == 1, 'a stale whitelist entry must fail'
assert 'now USED' in (r3.stdout + r3.stderr), 'the staleness must be named'

print()
print('SELFTEST: PASS')

