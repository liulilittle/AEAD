#!/usr/bin/env python3
# SP409: count aead_secure_zero call sites per file; identify files with
# key-material handling but no secure_zero (candidate hygiene gaps).
import io, os, re
ROOT = '/mnt/f/AEAD'
src_dir = os.path.join(ROOT, 'src')

per_file = {}
for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        n = len(re.findall(r'\baead_secure_zero\s*\(', s))
        if n:
            per_file[p.replace(ROOT + '/', '')] = n

total = sum(per_file.values())
print('aead_secure_zero call sites: %d across %d files' % (total, len(per_file)))
for f in sorted(per_file, key=lambda x: -per_file[x]):
    print('  %-40s %d' % (f, per_file[f]))

