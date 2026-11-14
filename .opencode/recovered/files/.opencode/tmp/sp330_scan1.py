#!/usr/bin/env python3
# SP330: AEAD test coverage -- which modes have tests, which boundary cases.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== AEAD test files ===')
for p in sorted(glob.glob(os.path.join(ROOT, 'tests/**/*aead*'), recursive=True)):
    if p.endswith(('.c', '.h', '.cpp')):
        print('  ' + os.path.relpath(p, ROOT))
print()
print('=== KAT / vector headers ===')
for p in sorted(glob.glob(os.path.join(ROOT, 'tests/**/*kat*'), recursive=True)):
    print('  ' + os.path.relpath(p, ROOT))
for p in sorted(glob.glob(os.path.join(ROOT, 'tests/**/*vector*'), recursive=True)):
    print('  ' + os.path.relpath(p, ROOT))

