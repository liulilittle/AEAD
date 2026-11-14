#!/usr/bin/env python3
# SP259: check the three REAL candidates -- is the doc's subset a deliberate
# "see the header" omission, or a stale subset like SP248's drift 2?
import os, re, io

ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')

# For each candidate, show what the doc says around the group.
cases = [
    ('aead_ed448.en.md', 'AEAD_ED448_'),
    ('aead_kdf.en.md', 'AEAD_HKDF_'),
    ('aead_modes.en.md', 'AEAD_STREAM_'),
]

for doc, prefix in cases:
    p = os.path.join(D, doc)
    txt = io.open(p, encoding='utf-8', errors='replace').read()
    print('=== %s (%s) ===' % (doc, prefix))
    for m in re.finditer(r'#\s*define\s+(%s[A-Za-z0-9_]*)\s+([^\n]*)' % re.escape(prefix), txt):
        line_no = txt[:m.start()].count('\n') + 1
        print('  %d: %s = %s' % (line_no, m.group(1), m.group(2).strip()[:60]))
    # does the doc mention the missing ones in prose?
    for miss in ['AEAD_ED448_MAGIC', 'AEAD_HKDF_MAX_OUT_BYTES', 'AEAD_STREAM_ALIGN']:
        if miss in txt:
            line_no = txt[:txt.find(miss)].count('\n') + 1
            line = txt.split('\n')[line_no - 1].strip()
            print('  mentions %s at line %d: %s' % (miss, line_no, line[:70]))
    print()

