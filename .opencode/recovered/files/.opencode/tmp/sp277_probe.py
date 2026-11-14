#!/usr/bin/env python3
# SP277: probe check-doc-macro-values.py blind spots.
# 1. A doc that inlines a macro name NOT in the header -> silently skipped.
# 2. A doc block with info string 'C' (uppercase) -> skipped?
# 3. A doc block with a fence '~~~' -> skipped?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-macro-values.py')
txt = io.open(G, encoding='utf-8', newline='').read()

fix = tempfile.mkdtemp(prefix='sp277-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'docs/api'))
os.makedirs(os.path.join(fix, 'include/aead'))

# Header with two macros.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    '#define AEAD_FOO 7\n#define AEAD_BAR 9\n')

# Doc with: (a) ghost macro, (b) wrong value, (c) uppercase C fence,
# (d) tilde fence, (e) correct value.
io.open(os.path.join(fix, 'docs/api/x.md'), 'w', encoding='utf-8').write(
    '```c\n#define AEAD_GHOST 1\n```\n'
    '```c\n#define AEAD_FOO 8\n```\n'
    '```C\n#define AEAD_BAR 10\n```\n'
    '~~~\nc\n#define AEAD_FOO 99\n~~~\n'
    '```c\n#define AEAD_BAR 9\n```\n')

mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
assert mut != txt
tmp = os.path.join(fix, 'gate.py')
io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)

r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== mixed doc blocks ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))

shutil.rmtree(fix)

