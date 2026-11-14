#!/usr/bin/env python3
# SP428: locate AEAD_SOFT_OPS_INIT and verify it covers all 24 ops slots.
import io, os, re
ROOT = '/mnt/f/AEAD'
src_dir = os.path.join(ROOT, 'src')

def extract(s, start):
    brace = s.index('{', start)
    depth = 0
    for i in range(brace, len(s)):
        if s[i] == '{':
            depth += 1
        elif s[i] == '}':
            depth -= 1
            if depth == 0:
                return s[start:i + 1]
    return s[start:start + 2000]

for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        m = re.search(r'#\s*define\s+AEAD_SOFT_OPS_INIT\b', s)
        if m:
            print('=== AEAD_SOFT_OPS_INIT %s ===' % p.replace(ROOT + '/', ''))
            # capture until the aead_soft_ops definition
            idx = s.find('aead_soft_ops', m.end())
            print(s[m.start():idx + 30])
            print()
            break

