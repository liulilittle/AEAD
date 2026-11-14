#!/usr/bin/env python3
# SP457c: find SHA-3 algorithm constants and API entry points.
import io, os, re
ROOT = '/mnt/f/AEAD'
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    dirs[:] = [d for d in dirs if d not in {'.opencode', 'build', '.git'}]
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'SHA3' in s or 'sha3' in s or 'KECCAK' in s or 'keccak' in s:
            for m in re.finditer(r'(SHA3|sha3|KECCAK|keccak)[A-Za-z0-9_]*', s):
                print('%s:%s' % (p.replace(ROOT + '/', ''), m.group(0)))

