#!/usr/bin/env python3
# SP334: what docs does gen-kats.py need?  Are they present?
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'scripts/gen-kats.py')
s = io.open(p, encoding='utf-8', errors='replace').read()
# find AEAD_DOCS and doc() calls
for i, l in enumerate(s.splitlines(), 1):
    if re.search(r'(AEAD_DOCS|aead-docs|doc\(|DOCS)', l):
        print('  %4d: %s' % (i, l.strip()[:110]))
print()
# check vectors_index.md
p2 = os.path.join(ROOT, 'tests/vectors/vectors_index.md')
if os.path.isfile(p2):
    print('=== vectors_index.md (%d lines) ===' % (io.open(p2, encoding='utf-8', errors='replace').read().count('\n') + 1))
    s2 = io.open(p2, encoding='utf-8', errors='replace').read()
    for i, l in enumerate(s2.splitlines(), 1):
        if re.search(r'(kat_|source|doc|vector)', l, re.I):
            print('  %4d: %s' % (i, l.strip()[:110]))

