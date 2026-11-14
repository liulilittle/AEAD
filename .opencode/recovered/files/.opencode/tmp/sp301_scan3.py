#!/usr/bin/env python3
# SP301: check-doc-pair-consistency.py scans docs/api, docs, docs/guide.
# Are there en/zh pairs in docs/build/ or other subdirs?
import io, os
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
en_files = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    for f in filenames:
        if f.endswith('.en.md'):
            en_files.append(os.path.relpath(os.path.join(dirpath, f), ROOT))
print('=== .en.md files: %d ===' % len(en_files))
for f in sorted(en_files):
    print('  ' + f)
print()
# which are covered by the gate's dirs?
covered = []
uncovered = []
for f in en_files:
    d = os.path.dirname(f)
    if d in ('docs/api', 'docs', 'docs/guide'):
        covered.append(f)
    else:
        uncovered.append(f)
print('covered: %d' % len(covered))
print('UNCOVERED: %d' % len(uncovered))
for f in uncovered:
    print('  ' + f)

