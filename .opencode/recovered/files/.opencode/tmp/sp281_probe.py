#!/usr/bin/env python3
# SP281: probe check-doc-enums.py DEFERRED whitelist.
# 1. DEFERRED entry for an enum that does NOT differ -> silently accepted?
# 2. DEFERRED entry for an enum NOT defined -> silently accepted?
# 3. resolve() returns None (unparseable value) -> value_diffs (correct).
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'

fix = tempfile.mkdtemp(prefix='sp281-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)
os.makedirs(os.path.join(fix, 'docs/api'), exist_ok=True)

# Header with one enum.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    'typedef enum { A = 0, B = 1 } aead_x;\n')

# en has the enum, zh does not (deferred).
io.open(os.path.join(fix, 'docs/api/x.en.md'), 'w').write(
    '```c\ntypedef enum { A = 0, B = 1 } aead_x;\n```\n')
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w').write(
    '```c\nint y;\n```\n')

def run(deferred):
    txt = io.open(os.path.join(ROOT, 'scripts/check-doc-enums.py'), encoding='utf-8').read()
    mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
    mut = mut.replace(
        "DEFERRED = {",
        "DEFERRED = {'docs/api/x': (%r,)," % deferred)
    tmp = os.path.join(fix, 'gate.py')
    io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)
    r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
    return r.returncode, r.stdout + r.stderr

print('=== 1. DEFERRED for a real deferred enum ===')
rc, out = run('aead_x')
print('  rc=%d' % rc)
print('  stdout tail:', out.strip().splitlines()[-2:])

print('=== 2. DEFERRED for an enum that does NOT differ ===')
# Both en and zh have the same enum.
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w').write(
    '```c\ntypedef enum { A = 0, B = 1 } aead_x;\n```\n')
rc, out = run('aead_x')
print('  rc=%d' % rc)
print('  stdout tail:', out.strip().splitlines()[-2:])

print('=== 3. DEFERRED for an enum NOT defined ===')
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w').write(
    '```c\nint y;\n```\n')
rc, out = run('aead_ghost')
print('  rc=%d' % rc)
print('  stdout tail:', out.strip().splitlines()[-2:])

shutil.rmtree(fix)

