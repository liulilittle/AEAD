#!/usr/bin/env python3
# SP279: probe check-doc-pair-consistency.py blind spots.
# 1. Zero pairs -> vacuous PASS?
# 2. Whitelist entry for a block that does NOT differ -> silently ignored?
# 3. Whitelist index staleness: block count changes -> index applies to wrong block?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-pair-consistency.py')
txt = io.open(G, encoding='utf-8', newline='').read()

def run(fix):
    mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
    assert mut != txt
    tmp = os.path.join(fix, 'gate.py')
    io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)
    r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
    return r.returncode, r.stdout + r.stderr

# 1. Zero pairs (empty docs/api and docs).
fix = tempfile.mkdtemp(prefix='sp279a-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'docs/api'))
os.makedirs(os.path.join(fix, 'docs'))
rc, out = run(fix)
print('=== 1. zero pairs ===')
print('  rc=%d' % rc)
print('  stdout:', out.strip().replace('\n', '\n          '))
shutil.rmtree(fix)

# 2. Whitelist entry for a block that does NOT differ.
fix = tempfile.mkdtemp(prefix='sp279b-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'docs/api'))
os.makedirs(os.path.join(fix, 'docs'))
io.open(os.path.join(fix, 'docs/api/x.en.md'), 'w').write('```c\nint a;\n```\n')
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w').write('```c\nint a;\n```\n')
# Patch the whitelist to include this pair's block 0.
mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
mut = mut.replace("WHITELIST = {", "WHITELIST = {'docs/api/x': {0}, ")
tmp = os.path.join(fix, 'gate.py')
io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== 2. whitelist for a block that does NOT differ ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))
shutil.rmtree(fix)

# 3. Whitelist index staleness: en has 3 blocks, zh has 3 blocks, block 1 differs.
fix = tempfile.mkdtemp(prefix='sp279c-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'docs/api'))
os.makedirs(os.path.join(fix, 'docs'))
io.open(os.path.join(fix, 'docs/api/x.en.md'), 'w').write(
    '```c\nint a;\n```\n```c\nint b;\n```\n```c\nint c;\n```\n')
io.open(os.path.join(fix, 'docs/api/x.zh.md'), 'w').write(
    '```c\nint a;\n```\n```c\nint B;\n```\n```c\nint c;\n```\n')
# Whitelist block 2 (wrong index) -> block 1 should still FAIL.
mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
mut = mut.replace("WHITELIST = {", "WHITELIST = {'docs/api/x': {2}, ")
tmp = os.path.join(fix, 'gate.py')
io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== 3. whitelist index staleness (block 1 differs, whitelist says 2) ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))
shutil.rmtree(fix)

