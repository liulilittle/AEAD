#!/usr/bin/env python3
# Enumerate every build tree on disk and reconcile against the coverage gate.
# SP247: the gate reported 36 test-bearing trees; count what actually exists.
import io, os, re

ROOT = '/mnt/f/AEAD'
B = os.path.join(ROOT, 'build')

# Every directory that looks like a build tree: has CMakeCache.txt or CTestTestfile.cmake
trees = []
for dirpath, dirnames, filenames in os.walk(B):
    if dirpath == B:
        # top-level dirs only
        dirnames[:] = [d for d in dirnames
                       if not d.startswith(('wsl-', 'include', 'src', 'doc'))]
    if 'CMakeCache.txt' in filenames or 'CTestTestfile.cmake' in filenames:
        trees.append(os.path.relpath(dirpath, ROOT))
        dirnames[:] = []   # don't descend into a build tree
    # skip obvious non-build subdirs
    dirnames[:] = [d for d in dirnames
                   if d not in ('CMakeFiles', 'Testing', 'bin', 'lib', 'third_party', 'deps')]

trees = sorted(set(trees))
print('=== build trees found on disk (%d) ===' % len(trees))
for t in trees:
    print('  ' + t)

print()
print('=== also: build-* top-level dirs (not under build/) ===')
for d in sorted(os.listdir(ROOT)):
    p = os.path.join(ROOT, d)
    if d.startswith('build-') and os.path.isdir(p):
        has_cmake = os.path.isfile(os.path.join(p, 'CMakeCache.txt')) or \
                    os.path.isfile(os.path.join(p, 'CTestTestfile.cmake'))
        print('  %-28s cmake=%s' % (d, has_cmake))

print()
print('=== dirs under build/ that are NOT build trees (excluded from gate) ===')
all_under = []
for d in sorted(os.listdir(B)):
    p = os.path.join(B, d)
    if os.path.isdir(p) and not d.startswith('.'):
        all_under.append(d)
build_trees_under = [t.split('/', 1)[1] for t in trees if t.startswith('build/')]
for d in all_under:
    if d not in build_trees_under:
        print('  build/%s' % d)

