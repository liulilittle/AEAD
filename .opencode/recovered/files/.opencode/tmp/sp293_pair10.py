#!/usr/bin/env python3
# SP293: the gate PASSes but block 4 differs.  The gate's `dirs` only scans
# docs/api and docs -- but quickstart is in docs/guide/, which is NOT scanned!
# So the gate misses docs/guide/ entirely.
import os
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
print('=== docs/ subdirectories ===')
for d in sorted(os.listdir(DOCS)):
    p = os.path.join(DOCS, d)
    if os.path.isdir(p):
        print('  ' + d)
print()
print('=== en/zh pairs in docs/guide/ ===')
gd = os.path.join(DOCS, 'guide')
for f in sorted(os.listdir(gd)):
    if f.endswith('.en.md'):
        print('  ' + f)

