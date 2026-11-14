#!/usr/bin/env python3
# SP262: selftest for check-doc-structs.py.
#
# Each case asserts exactly which failure it produces. The earlier version let
# zh lag behind en, so the field/name/asymmetry checks never fired
# independently and three mutants survived.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-structs.py')
FIX = os.path.join(ROOT, '.opencode/tmp/struct-fixture')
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


HDR = ('typedef struct aead_demo_ctx {\n'
       '    uint32_t a;\n'
       '    uint8_t b[16];\n'
       '    const char *name;\n'
       '} aead_demo_ctx;\n')

GOOD_EN = ('```c\ntypedef struct aead_demo_ctx {\n'
           '    uint32_t a;          /* counter */\n'
           '    uint8_t b[16];\n'
           '    const char *name;\n'
           '} aead_demo_ctx;\n```\n')
GOOD_ZH = ('```c\ntypedef struct aead_demo_ctx {\n'
           '    uint32_t a;          /* 计数器 */\n'
           '    uint8_t b[16];\n'
           '    const char *name;\n'
           '} aead_demo_ctx;\n```\n')

MISSING_FIELD = ('```c\ntypedef struct aead_demo_ctx {\n'
                 '    uint32_t a;\n'
                 '    const char *name;\n'
                 '} aead_demo_ctx;\n```\n')
EXTRA_FIELD = ('```c\ntypedef struct aead_demo_ctx {\n'
               '    uint32_t a;\n'
               '    uint8_t b[16];\n'
               '    const char *name;\n'
               '    int extra;\n'
               '} aead_demo_ctx;\n```\n')
GHOST = ('```c\ntypedef struct aead_demo_ghost {\n'
         '    uint32_t a;\n'
         '} aead_demo_ghost;\n```\n')

print('=== real tree ===')
r = subprocess.run([sys.executable, GATE], capture_output=True, text=True, timeout=120)
print('  rc=%d  %s' % (r.returncode, (r.stdout + r.stderr).strip().splitlines()[-1][:70]))
assert r.returncode == 0

write('include/aead/aead_demo.h', HDR)

# 1. matching (comments stripped, en/zh identical)
write('docs/api/aead_demo.en.md', GOOD_EN)
write('docs/api/aead_demo.zh.md', GOOD_ZH)
rc, out = run_gate()
print('=== 1 matching ===')
print('  rc=%d' % rc)
assert rc == 0, out
assert 'field-list mismatches: 0' in out
write('docs/api/aead_demo.en.md', GOOD_EN)
write('docs/api/aead_demo.zh.md', GOOD_ZH)
rc, out = run_gate()
print('=== 1 matching ===')
print('  rc=%d' % rc)
assert rc == 0, out
assert 'field-list mismatches: 0' in out
assert 'en/zh asymmetric files: 0' in out

# 2. missing field -> field-list mismatch ONLY
write('docs/api/aead_demo.en.md', MISSING_FIELD)
write('docs/api/aead_demo.zh.md', MISSING_FIELD)
rc, out = run_gate()
print('=== 2 missing field ===')
print('  rc=%d  field=%s asym=%s' % (
    rc,
    [l for l in out.splitlines() if 'field-list' in l][0].strip(),
    [l for l in out.splitlines() if 'asymmetric' in l][0].strip()))
assert rc == 1, out
assert 'field-list mismatches: 2' in out, out
assert 'names missing from headers: 0' in out, out
assert 'en/zh asymmetric files: 0' in out, out
assert 'aead_demo_ctx' in out, 'the drifted struct must be named'

# 3. extra field -> field-list mismatch
write('docs/api/aead_demo.en.md', EXTRA_FIELD)
write('docs/api/aead_demo.zh.md', EXTRA_FIELD)
rc, out = run_gate()
print('=== 3 extra field ===')
print('  rc=%d  %s' % (rc, [l for l in out.splitlines() if 'field-list' in l][0].strip()))
assert rc == 1, out
assert 'field-list mismatches: 2' in out, out

# 4. name not in any header -> missing ONLY
write('docs/api/aead_demo.en.md', GHOST)
write('docs/api/aead_demo.zh.md', GHOST)
rc, out = run_gate()
print('=== 4 name not in headers ===')
print('  rc=%d  missing=%s field=%s' % (
    rc,
    [l for l in out.splitlines() if 'names missing' in l][0].strip(),
    [l for l in out.splitlines() if 'field-list' in l][0].strip()))
assert rc == 1, out
assert 'names missing from headers: 2' in out, out
assert 'field-list mismatches: 0' in out, out
assert 'aead_demo_ghost' in out, 'the ghost must be named'
# Guard against a crash masquerading as a kill: the counts must be present.
for marker in ('names missing from headers:', 'field-list mismatches:',
               'en/zh asymmetric files:'):
    assert marker in out, 'gate crashed instead of reporting: %s' % out[-300:]
assert 'en/zh asymmetric files: 1' in out, out
assert 'field-list mismatches: 0' in out, out
assert 'aead_demo_ghost' in out, 'the ghost must be named'
# Guard against a crash masquerading as a kill: the counts must be present.
for marker in ('names missing from headers:', 'field-list mismatches:',
               'en/zh asymmetric files:'):
    assert marker in out, 'gate crashed instead of reporting: %s' % out[-300:]

# 5. en/zh asymmetry -> asymmetric ONLY
write('docs/api/aead_demo.en.md', GOOD_EN)
write('docs/api/aead_demo.zh.md', MISSING_FIELD)
rc, out = run_gate()
print('=== 5 en/zh asymmetric ===')
print('  rc=%d  asym=%s field=%s' % (
    rc,
    [l for l in out.splitlines() if 'asymmetric' in l][0].strip(),
    [l for l in out.splitlines() if 'field-list' in l][0].strip()))
assert rc == 1, out
assert 'en/zh asymmetric files: 1' in out, out
assert 'field-list mismatches: 1' in out, out
