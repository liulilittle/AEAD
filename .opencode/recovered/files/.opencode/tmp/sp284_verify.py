#!/usr/bin/env python3
# SP284: does the gate still catch a genuinely uncovered declaration?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'

fix = tempfile.mkdtemp(prefix='sp284-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)
os.makedirs(os.path.join(fix, 'docs/api'), exist_ok=True)

# A declaration with NO comment above it.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    '#define AEAD_X 1\n'
    'AEAD_API int aead_foo(int a);\n')

txt = io.open(os.path.join(ROOT, 'scripts/check-doc-api-comments.py'), encoding='utf-8').read()
mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
io.open(os.path.join(fix, 'gate.py'), 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== genuinely uncovered declaration ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().splitlines()[-2:])

# A declaration with a detached comment (blank line between comment and decl).
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    '/* Documents aead_bar. */\n'
    '\n'
    'AEAD_API int aead_bar(int a);\n')
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== detached comment ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().splitlines()[-2:])

shutil.rmtree(fix)

