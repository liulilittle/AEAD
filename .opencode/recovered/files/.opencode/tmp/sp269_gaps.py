#!/usr/bin/env python3
# SP269: public API declarations with no preceding comment (documentation gap).
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;')

gaps = []
total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    lines = io.open(os.path.join(HDR, fn), encoding='utf-8',
                    errors='replace').read().splitlines()
    for i, line in enumerate(lines):
        if DECL.match(line):
            total += 1
            # Walk back over blank lines; the nearest non-blank line must be
            # a comment end (attached) -- otherwise the declaration is bare.
            j = i - 1
            while j >= 0 and lines[j].strip() == '':
                j -= 1
            if j < 0 or '*/' not in lines[j]:
                gaps.append((fn, i + 1, line.strip()[:60]))

print('=== AEAD_API declarations: %d ===' % total)
print('=== declarations with no attached comment: %d ===' % len(gaps))
for fn, ln, s in gaps[:30]:
    print('  %-22s line %-5d %s' % (fn, ln, s))

