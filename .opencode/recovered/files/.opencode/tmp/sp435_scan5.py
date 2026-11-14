#!/usr/bin/env python3
# SP435e: search backend enum across src/ (limited), avoid .opencode/tmp.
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
        if 'AEAD_BACKEND_AUTO' in s and 'typedef' in s:
            m = re.search(r'typedef\s+enum\s*\{(.*?)\}\s*(\w+)\s*;', s, re.S)
            if m and 'AEAD_BACKEND' in m.group(1):
                block = m.group(1)
                names = re.findall(r'AEAD_BACKEND_(\w+)', block)
                print('=== %s ===' % p.replace(ROOT + '/', ''))
                print('typedef enum { ... } %s;' % m.group(2))
                print('(%d names)' % len(names))
                for i, n in enumerate(names):
                    print('%2d. %s' % (i, n))
                print()

