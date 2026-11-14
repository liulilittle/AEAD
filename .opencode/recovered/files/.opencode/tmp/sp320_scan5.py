#!/usr/bin/env python3
import io, os
p = '/mnt/f/AEAD/build/sp320-qemu-matrix-full.log'
print('exists:', os.path.isfile(p))
if os.path.isfile(p):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.strip().splitlines()
    print('lines:', len(lines))
    for l in lines[-10:]:
        print('  ' + l[:110])

