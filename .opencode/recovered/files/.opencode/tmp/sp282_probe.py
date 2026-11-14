#!/usr/bin/env python3
# SP282: probe structs/typedefs asymmetry checks.
# 1. struct: en has a struct, zh does not -> FAIL (asym)?
# 2. struct: en/zh both have the struct, fields differ -> FAIL (field_diffs)?
# 3. typedef: en has a typedef, zh does not -> FAIL (asym)?
# 4. typedef: en/zh both have it, type differs -> FAIL (type_diffs)?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'

def run(gate_path, fix):
    txt = io.open(gate_path, encoding='utf-8', newline='').read()
    mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
    assert mut != txt, gate_path
    tmp = os.path.join(fix, os.path.basename(gate_path))
    io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)
    r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
    return r.returncode, r.stdout + r.stderr

# --- structs ---
fix = tempfile.mkdtemp(prefix='sp282a-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)
os.makedirs(os.path.join(fix, 'docs/api'), exist_ok=True)
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    'typedef struct { int a; int b; } aead_x;\n')

# 1. en has struct, zh does not.
io.open(os.path.join(fix, 'docs/api/x.en.md'), 'w').write(
    '```c\ntypedef struct { int a; int b; } aead_x;\n```\n')
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w').write('```c\nint y;\n```\n')
rc, out = run(os.path.join(ROOT, 'scripts/check-doc-structs.py'), fix)
print('=== structs: en has, zh does not ===')
print('  rc=%d' % rc)
print('  stdout:', out.strip().splitlines()[-2:])

# 2. both have, fields differ.
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w').write(
    '```c\ntypedef struct { int a; int c; } aead_x;\n```\n')
rc, out = run(os.path.join(ROOT, 'scripts/check-doc-structs.py'), fix)
print('=== structs: fields differ ===')
print('  rc=%d' % rc)
print('  stdout:', out.strip().splitlines()[-2:])
shutil.rmtree(fix)

# --- typedefs ---
fix = tempfile.mkdtemp(prefix='sp282b-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)
os.makedirs(os.path.join(fix, 'docs/api'), exist_ok=True)
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    'typedef unsigned int aead_x;\n')

# 3. en has typedef, zh does not.
io.open(os.path.join(fix, 'docs/api/x.en.md'), 'w').write(
    '```c\ntypedef unsigned int aead_x;\n```\n')
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w').write('```c\nint y;\n```\n')
rc, out = run(os.path.join(ROOT, 'scripts/check-doc-typedefs.py'), fix)
print('=== typedefs: en has, zh does not ===')
print('  rc=%d' % rc)
print('  stdout:', out.strip().splitlines()[-2:])

# 4. both have, type differs.
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w').write(
    '```c\ntypedef unsigned long aead_x;\n```\n')
rc, out = run(os.path.join(ROOT, 'scripts/check-doc-typedefs.py'), fix)
print('=== typedefs: type differs ===')
print('  rc=%d' % rc)
print('  stdout:', out.strip().splitlines()[-2:])
shutil.rmtree(fix)

