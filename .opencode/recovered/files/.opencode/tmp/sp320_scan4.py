#!/usr/bin/env python3
import io
p = '/mnt/f/AEAD/build/sp320-qemu-matrix-full.log'
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.strip().splitlines()
print('total lines: %d' % len(lines))
print('last 8 lines:')
for l in lines[-8:]:
    print('  ' + l[:110])

