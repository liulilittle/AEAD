#!/usr/bin/env python3
# SP286: the gate's total is 20 but OLD findall gives 76.  Reconcile: the
# gate counts INLINE.match(line) per LINE, so a multi-line match that starts
# on line X and ends on line Y is counted once at X.  But findall counts
# matches in the whole text.  The difference must be that the gate's
# per-line .match() fails on lines where the signature spans lines.
# Print the per-line match count.
import io, os, re
ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')
OLD = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)
total = 0
for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
        n = sum(1 for line in lines if OLD.match(line))
        total += n
print('per-line .match() total:', total)

