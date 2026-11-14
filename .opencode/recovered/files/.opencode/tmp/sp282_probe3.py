#!/usr/bin/env python3
# SP282: probe gaps report -- can a new undocumented struct be added silently?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'

fix = tempfile.mkdtemp(prefix='sp282d-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)
os.makedirs(os.path.join(fix, 'docs/api'), exist_ok=True)

# A documented struct with un-commented fields.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    'typedef struct { int a; int b; } aead_x;\n')
io.open(os.path.join(fix, 'docs/api/x.md'), 'w').write(
    'The aead_x struct is documented.\n')

txt = io.open(os.path.join(ROOT, 'scripts/check-doc-field-comments.py'), encoding='utf-8').read()
mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
io.open(os.path.join(fix, 'gate.py'), 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== gaps: documented struct with un-commented fields ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().splitlines()[-2:])

# Add a SECOND documented struct with un-commented fields.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    'typedef struct { int a; int b; } aead_x;\n'
    'typedef struct { int c; int d; } aead_y;\n')
io.open(os.path.join(fix, 'docs/api/x.md'), 'w').write(
    'The aead_x and aead_y structs are documented.\n')
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== gaps: TWO documented structs with un-commented fields ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().splitlines()[-2:])

shutil.rmtree(fix)

