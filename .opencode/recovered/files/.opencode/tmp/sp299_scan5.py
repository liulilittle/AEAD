#!/usr/bin/env python3
# SP299: --jobs maps to enum {''} -- suspicious.  Is that a real validator?
# Inspect build-wsl.sh --jobs handling.
import io
p = '/mnt/f/AEAD/scripts/build-wsl.sh'
for i, line in enumerate(io.open(p, encoding='utf-8', errors='replace').read().splitlines()):
    if '--jobs' in line or 'JOBS' in line or 'jobs' in line:
        print('%4d: %s' % (i + 1, line[:90]))

