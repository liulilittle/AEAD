#!/usr/bin/env python3
# SP248: enumerate the en/zh doc pairs under docs/ and extract fenced code blocks
# to compare their commands.  First: what exists?
import os

ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')

for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if not d.startswith('.')]
    rel = os.path.relpath(dirpath, ROOT)
    md = sorted(f for f in filenames if f.endswith('.md'))
    if md:
        print('=== %s (%d md) ===' % (rel, len(md)))
        for f in md:
            print('   ' + f)

