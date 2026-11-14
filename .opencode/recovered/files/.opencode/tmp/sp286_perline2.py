#!/usr/bin/env python3
# SP286: per-line .match() gives 20 but findall gives 76.  The difference:
# the gate iterates `for idx, line in enumerate(lines)` and calls
# INLINE.match(line) -- match() anchors at the string start, so a line that
# starts with the signature but whose '{' is on the NEXT line fails.
# findall on the whole text succeeds because re.M lets ^ match at any line
# start and the regex can span lines.
#
# Now: with the NEW pattern (non-greedy params, re.M), does per-line
# .match() still give 20?  It must -- per-line strings cannot span lines.
# The gate must switch to finditer over the whole text.
import io, os, re
ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')
NEW = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*?\)\s*\{',
    re.M)
total = 0
for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
        total += sum(1 for line in lines if NEW.match(line))
print('NEW per-line .match() total:', total)

