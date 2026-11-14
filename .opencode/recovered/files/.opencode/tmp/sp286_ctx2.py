#!/usr/bin/env python3
# SP286: inspect the context around the missed inline definitions.
import io
p = '/mnt/f/AEAD/src/aead/aead_modes_internal.h'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
for a, b in ((318, 334), (334, 356)):
    print('--- lines %d..%d ---' % (a, b))
    for i in range(a, min(b, len(lines))):
        print('%4d: %s' % (i + 1, lines[i][:95]))

