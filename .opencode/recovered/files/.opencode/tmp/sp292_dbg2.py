#!/usr/bin/env python3
# SP292: the Usage block starts with '# Usage:' alone, then continuation
# lines start with '#   ' (hash + spaces).  My detection required the line
# to START with '#', but the continuation lines start with '#'.  The bug:
# I checked `line[:1] in (' ', '\t')` -- but the continuation lines start
# with '#', not a space.  Fix: a continuation line starts with '#' and has
# leading whitespace AFTER the '#'.
import io, re
p = '/mnt/f/AEAD/scripts/build-wsl.sh'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
for i, line in enumerate(lines):
    if 'Usage:' in line:
        for k in range(i, min(i + 6, len(lines))):
            s = lines[k].strip()
            print('%4d: %r  strip=%r  startswith#=%s' % (
                k + 1, lines[k], s, s.startswith('#')))
        break

