#!/usr/bin/env python3
# SP286: print OLD matches per file to reconcile the totals.
import io, os, re
ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')
OLD = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)
for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        text = io.open(p, encoding='utf-8', errors='replace').read()
        n = len(OLD.findall(text))
        if n:
            print('%-42s %d' % (os.path.relpath(p, ROOT), n))

