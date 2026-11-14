#!/usr/bin/env python3
# SP309: mutation test -- break aead_ct_is_zero_u32, run only the tests that
# exercise it (faster than the full 124-test suite).
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
H = os.path.join(ROOT, 'src/core/aead_internal.h')
orig = io.open(H, encoding='utf-8', newline='').read()

# Which tests exercise the constant-time primitive?  Search for ct_ usage.
import glob
candidates = []
for p in glob.glob(os.path.join(ROOT, 'tests/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'ct_' in s or 'constant' in s.lower():
        candidates.append(os.path.relpath(p, ROOT))
print('=== tests referencing ct_/constant: %d ===' % len(candidates))
for c in candidates[:10]:
    print('  ' + c)

