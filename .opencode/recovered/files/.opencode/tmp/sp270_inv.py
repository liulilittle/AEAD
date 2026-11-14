#!/usr/bin/env python3
# SP270: static inline function comment coverage.
# An internal function with no preceding comment is an undocumented building
# block -- unlike a public API it has no docs page, so the header comment is
# its only documentation.
import io, os, re

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)

rows = []
for fn in sorted(os.listdir(INC)):
    if not fn.endswith(('.h', '.hpp')):
        continue
    lines = io.open(os.path.join(INC, fn), encoding='utf-8',
                    errors='replace').read().splitlines()
    for idx, line in enumerate(lines):
        m = INLINE.match(line)
        if not m:
            continue
        # Walk back over blank lines; the nearest non-blank must be a comment end.
        j = idx - 1
        while j >= 0 and lines[j].strip() == '':
            j -= 1
        covered = j >= 0 and '*/' in lines[j]
        rows.append((fn, idx + 1, m.group(1), covered))

print('=== static inline functions: %d ===' % len(rows))
uncovered = [r for r in rows if not r[3]]
print('=== with no preceding comment: %d ===' % len(uncovered))
for fn, ln, name, _ in uncovered:
    print('  %-24s line %-5d %s' % (fn, ln, name))

