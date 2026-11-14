#!/usr/bin/env python3
# SP280: probe check-doc-field-comments.py -- can a detached comment be hidden
# by putting it on a field line that FIELD does not recognise?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'

fix = tempfile.mkdtemp(prefix='sp280e-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)
os.makedirs(os.path.join(fix, 'docs/api'), exist_ok=True)

# A struct with a detached comment AND an unrecognised field line.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    'typedef struct aead_x {\n'
    '    int a; /* comment a */\n'
    '    /* detached comment */\n'
    '    uint8_t b[16];\n'
    '} aead_x;\n')
# Document the struct so the gap report runs.
io.open(os.path.join(fix, 'docs/api/x.md'), 'w').write(
    'The aead_x struct is documented.\n')

txt = io.open(os.path.join(ROOT, 'scripts/check-doc-field-comments.py'), encoding='utf-8').read()
mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
io.open(os.path.join(fix, 'gate.py'), 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== field-comments: detached comment + array field ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))
shutil.rmtree(fix)

