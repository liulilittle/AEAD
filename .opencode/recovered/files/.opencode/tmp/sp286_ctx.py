#!/usr/bin/env python3
# SP286: what is the INLINE definition at line 109 and what is at 178?
import io
p = '/mnt/f/AEAD/src/core/aead_internal.h'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
for ln in (108, 109, 110, 111, 176, 177, 178, 179, 180):
    print('%4d: %s' % (ln + 1, lines[ln][:100]))

