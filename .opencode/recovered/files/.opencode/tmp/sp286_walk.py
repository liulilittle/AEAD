#!/usr/bin/env python3
# SP286: does the gate's walk-back get confused by inline bodies?  Simulate
# the walk-back for every inline function and print where it stops.
import io, os, re

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')
INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)

for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
        for idx, line in enumerate(lines):
            if not INLINE.match(line):
                continue
            j = idx - 1
            while j >= 0:
                s = lines[j].strip()
                if INLINE.match(lines[j]):
                    j -= 1
                    continue
                m = re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif)\b', s)
                if m:
                    j -= 1
                    continue
                break
            covered = j >= 0 and '*/' in lines[j]
            print('%-42s line %-5d %-28s stop=%-5d %s' % (
                os.path.relpath(p, ROOT), idx + 1,
                INLINE.match(line).group(1),
                j + 1, 'COVERED' if covered else '*** NOT COVERED ***'))

