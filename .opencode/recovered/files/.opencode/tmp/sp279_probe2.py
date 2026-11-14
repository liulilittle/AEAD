#!/usr/bin/env python3
# SP279: probe check-doc-enum-comments.py group-header abuse.
# A standalone comment that does NOT name a member-like identifier is allowed
# as a "group header". Can a detached member comment be smuggled past the gate
# by using a non-AEAD_ identifier?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-enum-comments.py')
txt = io.open(G, encoding='utf-8', newline='').read()

fix = tempfile.mkdtemp(prefix='sp279d-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'))

# Enum with a detached comment using a non-AEAD_ identifier.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    'typedef enum aead_x {\n'
    '    AEAD_A,\n'
    '    /* Documents the AEAD_B member. */\n'
    '    AEAD_B\n'
    '} aead_x;\n')

mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
assert mut != txt
tmp = os.path.join(fix, 'gate.py')
io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)

r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== detached comment naming a member (non-AEAD_ identifier) ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))

shutil.rmtree(fix)

