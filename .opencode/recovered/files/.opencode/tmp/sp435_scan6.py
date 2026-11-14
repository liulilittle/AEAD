#!/usr/bin/env python3
# SP435f: find any enum containing AEAD_BACKEND_SOFT in src/.
import io, os, re
ROOT = '/mnt/f/AEAD'
SKIP = {'.opencode', 'build', '.git', 'node_modules'}

for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    dirs[:] = [d for d in dirs if d not in SKIP]
    for f in files:
        if not f.endswith('.h'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'AEAD_BACKEND_SOFT' in s:
            # print surrounding context of first occurrence
            idx = s.find('AEAD_BACKEND_SOFT')
            ctx = s[max(0, idx - 200):idx + 400]
            print('=== %s ===' % p.replace(ROOT + '/', ''))
            print(ctx)
            print('---')

