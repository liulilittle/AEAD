#!/usr/bin/env python3
# SP263: selftest for check-doc-enums.py.
#
# Each case asserts exactly which failure it produces (counts, not just rc).
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-enums.py')
FIX = os.path.join(ROOT, '.opencode/tmp/enum-fixture')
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


HDR = ('typedef enum aead_demo_mode {\n'
       '    AEAD_DEMO_A = 0,\n'
       '    AEAD_DEMO_B = 1,\n'
       '    AEAD_DEMO_C = 5\n'
       '} aead_demo_mode;\n')

GOOD_EN = ('```c\ntypedef enum aead_demo_mode {\n'
           '    AEAD_DEMO_A = 0,   /* first */\n'
           '    AEAD_DEMO_B = 1,\n'
           '    AEAD_DEMO_C = 5\n'
           '} aead_demo_mode;\n```\n')
GOOD_ZH = ('```c\ntypedef enum aead_demo_mode {\n'
           '    AEAD_DEMO_A = 0,   /* 第一个 */\n'
           '    AEAD_DEMO_B = 1,\n'
           '    AEAD_DEMO_C = 5\n'
           '} aead_demo_mode;\n```\n')

# Same members, same values, DIFFERENT ORDER -> must PASS (order is not contract).
REORDERED = ('```c\ntypedef enum aead_demo_mode {\n'
             '    AEAD_DEMO_C = 5,\n'
             '    AEAD_DEMO_A = 0,\n'
             '    AEAD_DEMO_B = 1\n'
             '} aead_demo_mode;\n```\n')

# Implicit values that match the header's explicit ones -> must PASS.
IMPLICIT = ('```c\ntypedef enum aead_demo_mode {\n'
            '    AEAD_DEMO_A,\n'
            '    AEAD_DEMO_B,\n'
            '    AEAD_DEMO_C = 5\n'
            '} aead_demo_mode;\n```\n')

MISSING_MEMBER = ('```c\ntypedef enum aead_demo_mode {\n'
                  '    AEAD_DEMO_A = 0,\n'
                  '    AEAD_DEMO_B = 1\n'
                  '} aead_demo_mode;\n```\n')
EXTRA_MEMBER = ('```c\ntypedef enum aead_demo_mode {\n'
                '    AEAD_DEMO_A = 0,\n'
                '    AEAD_DEMO_B = 1,\n'
                '    AEAD_DEMO_C = 5,\n'
                '    AEAD_DEMO_D = 6\n'
                '} aead_demo_mode;\n```\n')
WRONG_VALUE = ('```c\ntypedef enum aead_demo_mode {\n'
               '    AEAD_DEMO_A = 0,\n'
               '    AEAD_DEMO_B = 2,\n'
               '    AEAD_DEMO_C = 5\n'
               '} aead_demo_mode;\n```\n')
GHOST = ('```c\ntypedef enum aead_demo_ghost {\n'
         '    AEAD_GHOST_X = 0\n'
         '} aead_demo_ghost;\n```\n')

print('=== real tree ===')
r = subprocess.run([sys.executable, GATE], capture_output=True, text=True, timeout=120)
print('  rc=%d  %s' % (r.returncode, (r.stdout + r.stderr).strip().splitlines()[-1][:70]))
assert r.returncode == 0

write('include/aead/aead_demo.h', HDR)

# 1. matching
write('docs/api/aead_demo.en.md', GOOD_EN)
write('docs/api/aead_demo.zh.md', GOOD_ZH)
rc, out = run_gate()
print('=== 1 matching ===')
print('  rc=%d' % rc)
assert rc == 0, out
assert 'member-name mismatches: 0' in out
assert 'member-value mismatches: 0' in out
assert 'en/zh asymmetric files: 0' in out

# 2. reordered members -> PASS (order is not the contract)
write('docs/api/aead_demo.en.md', REORDERED)
write('docs/api/aead_demo.zh.md', REORDERED)
rc, out = run_gate()
print('=== 2 reordered members ===')
print('  rc=%d' % rc)
assert rc == 0, out

# 3. implicit values matching the header -> PASS
write('docs/api/aead_demo.en.md', IMPLICIT)
write('docs/api/aead_demo.zh.md', IMPLICIT)
rc, out = run_gate()
print('=== 3 implicit values ===')
print('  rc=%d' % rc)
assert rc == 0, out

# 4. missing member -> name mismatch
write('docs/api/aead_demo.en.md', MISSING_MEMBER)
write('docs/api/aead_demo.zh.md', MISSING_MEMBER)
rc, out = run_gate()
print('=== 4 missing member ===')
print('  rc=%d  name=%s value=%s' % (
    rc, first(out, 'member-name'), first(out, 'member-value')))
assert rc == 1, out
assert 'member-name mismatches: 2' in out, out
assert 'member-value mismatches: 0' in out, out
assert 'aead_demo_mode' in out

# 5. extra member -> name mismatch
write('docs/api/aead_demo.en.md', EXTRA_MEMBER)
write('docs/api/aead_demo.zh.md', EXTRA_MEMBER)
rc, out = run_gate()
print('=== 5 extra member ===')
print('  rc=%d  %s' % (rc, first(out, 'member-name')))
assert rc == 1, out
assert 'member-name mismatches: 2' in out, out

# 6. wrong value -> value mismatch ONLY
write('docs/api/aead_demo.en.md', WRONG_VALUE)
write('docs/api/aead_demo.zh.md', WRONG_VALUE)
rc, out = run_gate()
print('=== 6 wrong value ===')
print('  rc=%d  name=%s value=%s' % (
    rc, first(out, 'member-name'), first(out, 'member-value')))
assert rc == 1, out
assert 'member-name mismatches: 0' in out, out
assert 'member-value mismatches: 2' in out, out
assert 'AEAD_DEMO_B' in out, 'the drifted member must be named'

# 7. name not in headers -> missing ONLY
write('docs/api/aead_demo.en.md', GHOST)
write('docs/api/aead_demo.zh.md', GHOST)
rc, out = run_gate()
print('=== 7 name not in headers ===')
print('  rc=%d  missing=%s' % (rc, first(out, 'names missing')))
assert rc == 1, out
assert 'names missing from headers: 2' in out, out
assert 'aead_demo_ghost' in out
for marker in ('names missing from headers:', 'member-name mismatches:',
               'member-value mismatches:', 'en/zh asymmetric files:'):
    assert marker in out, 'gate crashed instead of reporting: %s' % out[-300:]

# 8. en/zh asymmetry
write('docs/api/aead_demo.en.md', GOOD_EN)
write('docs/api/aead_demo.zh.md', MISSING_MEMBER)
rc, out = run_gate()
print('=== 8 en/zh asymmetric ===')
print('  rc=%d  asym=%s' % (rc, first(out, 'asymmetric')))
assert rc == 1, out
assert 'en/zh asymmetric files: 1' in out, out

print()
print('SELFTEST: PASS')

