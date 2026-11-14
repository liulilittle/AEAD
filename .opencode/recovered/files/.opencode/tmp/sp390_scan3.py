#!/usr/bin/env python3
# SP390b: locate aead_state enum definition anywhere in include/src.
import io, os, re
ROOT = '/mnt/f/AEAD'
pat = re.compile(r'AEAD_STATE_\w+')
for base in ['include', 'src']:
    for root, dirs, files in os.walk(os.path.join(ROOT, base)):
        for f in files:
            if not f.endswith(('.h', '.c')):
                continue
            p = os.path.join(root, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            for m in re.finditer(r'typedef\s+enum[^;]*;', s, re.S):
                if 'AEAD_STATE_' in m.group(0):
                    print('=== %s ===' % p.replace(ROOT + '/', ''))
                    print(m.group(0))
                    print()

