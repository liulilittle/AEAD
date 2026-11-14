#!/usr/bin/env python3
# SP278: probe check-doc-signatures.py blind spots.
# 1. Doc inlines a function name NOT in the header -> silently skipped.
# 2. Doc inlines a function with '...' params -> counted but skipped.
# 3. Doc inlines a WRONG signature for a real function -> FAIL (correct).
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-signatures.py')
txt = io.open(G, encoding='utf-8', newline='').read()

fix = tempfile.mkdtemp(prefix='sp278-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'docs/api'))
os.makedirs(os.path.join(fix, 'include/aead'))

# Header with one function.
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write(
    'AEAD_API int aead_foo(int a, int b);\n')

# Doc pair (en + zh).
io.open(os.path.join(fix, 'docs/api/x.en.md'), 'w', encoding='utf-8').write(
    '```c\nAEAD_API int aead_ghost(int a);\n```\n'
    '```c\nAEAD_API int aead_foo(int a, ...);\n```\n'
    '```c\nAEAD_API int aead_foo(long a, int b);\n```\n')
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w', encoding='utf-8').write(
    '```c\nAEAD_API int aead_foo(int a, int b);\n```\n')

mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
assert mut != txt
tmp = os.path.join(fix, 'gate.py')
io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)

r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== ghost + abbreviated + wrong signature ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))

shutil.rmtree(fix)

