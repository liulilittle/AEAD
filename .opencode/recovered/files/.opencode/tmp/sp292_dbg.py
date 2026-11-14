#!/usr/bin/env python3
# SP292: inspect the exact Usage block format in build-wsl.sh.
import io
p = '/mnt/f/AEAD/scripts/build-wsl.sh'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
for i, line in enumerate(lines):
    if 'Usage:' in line:
        for k in range(i, min(i + 6, len(lines))):
            print('%4d: %r' % (k + 1, lines[k]))
        break

