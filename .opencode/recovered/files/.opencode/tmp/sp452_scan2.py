#!/usr/bin/env python3
# SP452b: list all function definitions in chacha20_soft.c.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/soft/chacha20_soft.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('file size: %d bytes' % len(s))
for m in re.finditer(r'^(?:static\s+)?(?:void|uint32_t|int|size_t|const\s+\w+\s*\*|unsigned)\s+(\w+)\s*\([^)]*\)\s*\{', s, re.M):
    print(m.group(1))

