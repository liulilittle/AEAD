#!/usr/bin/env python3
# SP270: static inline function comment coverage in src/ internal headers.
import io, os, re

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')

INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)

rows = []
for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
        for idx, line in enumerate(lines):
            m = INLINE.match(line)
            if not m:
                continue
            j = idx - 1
            while j >= 0 and lines[j].strip() == '':
                j -= 1
            covered = j >= 0 and '*/' in lines[j]
            rows.append((os.path.relpath(p, ROOT), idx + 1, m.group(1), covered))

print('=== static inline functions in src/: %d ===' % len(rows))
uncovered = [r for r in rows if not r[3]]
print('=== with no preceding comment: %d ===' % len(uncovered))
for fn, ln, name, _ in uncovered:
    print('  %-40s line %-5d %s' % (fn, ln, name))

