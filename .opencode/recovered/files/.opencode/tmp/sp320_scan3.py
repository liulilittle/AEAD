#!/usr/bin/env python3
import io
p = '/mnt/f/AEAD/build/sp320-qemu-matrix-full.log'
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.strip().splitlines()
# find the summary block
for i, l in enumerate(lines):
    if 'summary' in l.lower() or 'RESULT' in l:
        for j in range(i, min(i + 12, len(lines))):
            print(lines[j][:110])
        break

