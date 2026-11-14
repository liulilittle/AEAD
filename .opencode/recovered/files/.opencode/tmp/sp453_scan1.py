#!/usr/bin/env python3
# SP453: extract poly1305_soft core functions.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/soft/poly1305_soft.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('file size: %d bytes' % len(s))
for m in re.finditer(r'^(?:static\s+)?(?:void|uint32_t|uint64_t|int|size_t|const\s+\w+\s*\*|unsigned)\s+(\w+)\s*\([^)]*\)\s*\{', s, re.M):
    print(m.group(1))

