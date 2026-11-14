#!/usr/bin/env python3
# SP457: locate SHA-3 core functions.
import io, os, re
ROOT = '/mnt/f/AEAD'
for p in ['src/soft/sha3_soft.c']:
    full = os.path.join(ROOT, p)
    if not os.path.exists(full):
        print('=== %s NOT FOUND ===' % p)
        continue
    s = io.open(full, encoding='utf-8', errors='replace').read()
    print('=== %s (%d bytes) ===' % (p, len(s)))
    for m in re.finditer(r'^(?:static\s+)?(?:void|uint32_t|uint64_t|int|size_t|const\s+\w+\s*\*|unsigned)\s+(\w+)\s*\([^)]*\)\s*\{', s, re.M):
        print('  %s' % m.group(1))

