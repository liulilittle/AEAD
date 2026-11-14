#!/usr/bin/env python3
# SP286: list inline matches in aead_modes_internal.h.
import io, re
p = '/mnt/f/AEAD/src/aead/aead_modes_internal.h'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)
n = 0
for idx, line in enumerate(lines):
    if INLINE.match(line):
        n += 1
        print('%4d: %s' % (idx + 1, line.strip()[:80]))
print('total:', n)

