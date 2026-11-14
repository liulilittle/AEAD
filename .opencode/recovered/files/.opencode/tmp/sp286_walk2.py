#!/usr/bin/env python3
# SP286: does the walk-back overreach across function bodies?  Simulate the
# gate on the region around aead_xor16 and print where it stops.
import io, re
p = '/mnt/f/AEAD/src/aead/aead_modes_internal.h'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
INLINE = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)

# For every inline match, print the stop line and whether it is '*/'.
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
    print('%-28s line %-5d stop=%-5d %r' % (
        INLINE.match(line).group(1), idx + 1, j + 1, lines[j].strip()[:60]))

