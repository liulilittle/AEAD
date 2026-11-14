#!/usr/bin/env python3
# SP435g: search for the backend enum definition more broadly.
import io, os, re
ROOT = '/mnt/f/AEAD'
SKIP = {'.opencode', 'build', '.git', 'node_modules'}

# find files containing both AEAD_BACKEND_AUTO and AEAD_BACKEND_SOFT
hits = []
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    dirs[:] = [d for d in dirs if d not in SKIP]
    for f in files:
        if not (f.endswith('.h') or f.endswith('.c')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'AEAD_BACKEND_AUTO' in s and 'AEAD_BACKEND_SOFT' in s:
            hits.append(p)

print('=== files with AUTO and SOFT (%d) ===' % len(hits))
for h in hits:
    print(h.replace(ROOT + '/', ''))

# find the enum in any of them
for p in hits:
    s = io.open(p, encoding='utf-8', errors='replace').read()
    # enum may be multi-line with comments
    m = re.search(r'typedef\s+enum[^{]*\{(.*?)\}\s*(\w+)\s*;', s, re.S)
    if m and 'AEAD_BACKEND' in m.group(1):
        block = re.sub(r'/\*.*?\*/', '', m.group(1), flags=re.S)
        names = re.findall(r'AEAD_BACKEND_(\w+)', block)
        if names:
            print()
            print('=== enum in %s ===' % p.replace(ROOT + '/', ''))
            print('(%d names)' % len(names))
            for i, n in enumerate(names):
                print('%2d. %s' % (i, n))

