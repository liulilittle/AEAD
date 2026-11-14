#!/usr/bin/env python3
# SP274: does check-doc-commands.py's --target check work when the tree is
# absent?  Probe by pointing the gate at a temp ROOT with no build.ninja.
import io, os, re, subprocess, sys, tempfile, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-commands.py')
txt = io.open(G, encoding='utf-8', newline='').read()

# Build a fake tree: docs/ with a --target line, no build.ninja.
fix = tempfile.mkdtemp(prefix='sp274-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'docs'))
io.open(os.path.join(fix, 'README.md'), 'w', encoding='utf-8').write(
    'cmake --build build/wsl-release-native --target bench_digest\n')
io.open(os.path.join(fix, 'docs', 'performance.md'), 'w', encoding='utf-8').write(
    'cmake --build build/wsl-release-native --target bench_nonexistent\n')

mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
assert mut != txt
tmp = os.path.join(fix, 'gate.py')
io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)

r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== fake tree, no build.ninja ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))
print('  stderr:', r.stderr.strip()[:200])

# Control: same fake tree WITH a build.ninja listing bench_digest only.
os.makedirs(os.path.join(fix, 'build/wsl-release-native'))
io.open(os.path.join(fix, 'build/wsl-release-native/build.ninja'), 'w').write(
    'build bench_digest: phony\nbuild bench_x86: phony\n')
r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== fake tree, with build.ninja ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))

shutil.rmtree(fix)

