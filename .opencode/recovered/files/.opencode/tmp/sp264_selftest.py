#!/usr/bin/env python3
# SP264: selftest for check-doc-typedefs.py.
import io, os, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
GATE = os.path.join(ROOT, 'scripts/check-doc-typedefs.py')
FIX = os.path.join(ROOT, '.opencode/tmp/typedef-fixture')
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


def assert_reported(out):
    for marker in ('names missing from headers:', 'underlying-type mismatches:',
                   'en/zh asymmetric files:'):
        assert marker in out, 'gate crashed instead of reporting: %s' % out[-300:]


def run_gate_strict(root=None):
    rc, out = run_gate(root)
    assert_reported(out)
    return rc, out


def write(path, text):
    p = os.path.join(FIX, path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    io.open(p, 'w', encoding='utf-8').write(text)


def first(out, marker):
    for l in out.splitlines():
        if marker in l:
            return l.strip()
    return ''


HDR = ('typedef struct aead_demo_ctx {\n'
       '    uint32_t a;\n'
       '} aead_demo_ctx;\n'
       'typedef void (*aead_demo_clear)(aead_demo_ctx *);\n'
       '#define AEAD_DEMO_CTX_BYTES 64\n'
       'typedef ctx_owner<aead_demo_ctx, aead_demo_clear, AEAD_DEMO_CTX_BYTES> demo;\n')

GOOD_EN = ('```c\n'
           'typedef ctx_owner<aead_demo_ctx, aead_demo_clear, AEAD_DEMO_CTX_BYTES> demo;\n'
           '```\n')
GOOD_ZH = GOOD_EN

WRONG_TYPE = ('```c\n'
              'typedef ctx_owner<aead_demo_ctx, aead_demo_clear, 64> demo;\n'
              '```\n')
GHOST = ('```c\n'
         'typedef ctx_owner<aead_ghost_ctx, aead_ghost_clear, 64> ghost;\n'
         '```\n')
MULTI = ('```c\n'
         'typedef ctx_owner<aead_demo_ctx,\n'
         '                    aead_demo_clear,\n'
         '                    AEAD_DEMO_CTX_BYTES>\n'
         'demo;\n'
         '```\n')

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
assert 'underlying-type mismatches: 0' in out
assert 'en/zh asymmetric files: 0' in out

# 2. wrong underlying type -> type mismatch
write('docs/api/aead_demo.en.md', WRONG_TYPE)
write('docs/api/aead_demo.zh.md', WRONG_TYPE)
rc, out = run_gate()
print('=== 2 wrong type ===')
print('  rc=%d  type=%s' % (rc, first(out, 'underlying-type')))
assert rc == 1, out
assert 'underlying-type mismatches: 2' in out, out
assert 'names missing from headers: 0' in out, out
assert 'demo' in out

# 3. multi-line typedef -> must still be parsed (and match)
write('docs/api/aead_demo.en.md', MULTI)
write('docs/api/aead_demo.zh.md', MULTI)
rc, out = run_gate()
print('=== 3 multi-line ===')
print('  rc=%d  type=%s' % (rc, first(out, 'underlying-type')))
assert rc == 0, out
assert 'typedef declarations checked: 2' in out, out

# 4. name not in headers -> missing
write('docs/api/aead_demo.en.md', GHOST)
write('docs/api/aead_demo.zh.md', GHOST)
rc, out = run_gate_strict()
print('=== 4 name not in headers ===')
print('  rc=%d  missing=%s' % (rc, first(out, 'names missing')))
assert rc == 1, out
assert 'names missing from headers: 2' in out, out
assert 'ghost' in out
assert_reported(out)

# 5. en/zh asymmetry
write('docs/api/aead_demo.en.md', GOOD_EN)
write('docs/api/aead_demo.zh.md', WRONG_TYPE)
rc, out = run_gate()
print('=== 5 en/zh asymmetric ===')
print('  rc=%d  asym=%s' % (rc, first(out, 'asymmetric')))
assert rc == 1, out
assert 'en/zh asymmetric files: 1' in out, out

print()
print('SELFTEST: PASS')

