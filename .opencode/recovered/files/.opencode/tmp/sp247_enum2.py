#!/usr/bin/env python3
# SP247: enumerate the build trees the coverage gate SHOULD see, using the
# gate's own glob semantics (build-* at root, and build/<one-level>/), then
# reconcile against what the gate reports and what is actually configured.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'

def glob_dirs():
    out = []
    # build-* at root (dirs only)
    for d in sorted(os.listdir(ROOT)):
        p = os.path.join(ROOT, d)
        if d.startswith('build-') and os.path.isdir(p):
            out.append(d)
    # build/<one-level>/ dirs only
    B = os.path.join(ROOT, 'build')
    for d in sorted(os.listdir(B)):
        p = os.path.join(B, d)
        if os.path.isdir(p) and not d.startswith('.'):
            out.append('build/' + d)
    return sorted(out)

cands = glob_dirs()
print('=== candidate trees by gate glob (%d) ===' % len(cands))

# Which are actually configured build trees?
configured, notconfigured = [], []
for t in cands:
    p = os.path.join(ROOT, t)
    has_cmake = os.path.isfile(os.path.join(p, 'CMakeCache.txt'))
    has_ctest = os.path.isfile(os.path.join(p, 'CTestTestfile.cmake'))
    if has_cmake or has_ctest:
        configured.append((t, has_cmake, has_ctest))
    else:
        notconfigured.append(t)

print()
print('=== configured (%d) ===' % len(configured))
for t, cm, ct in configured:
    print('  %-32s cmake=%-5s ctest=%-5s' % (t, cm, ct))
print()
print('=== NOT configured (%d) ===' % len(notconfigured))
for t in notconfigured:
    print('  ' + t)

# What does the gate report?
r = subprocess.run(['bash', os.path.join(ROOT, 'scripts/check-tree-coverage.sh')],
                   capture_output=True, text=True, timeout=300)
gate = os.path.join(ROOT, 'build/tree-coverage.log')
print()
print('=== gate summary ===')
print(subprocess.run(['tail', '-1', gate], capture_output=True, text=True).stdout.strip())

