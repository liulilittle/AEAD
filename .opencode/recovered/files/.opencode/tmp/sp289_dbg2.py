#!/usr/bin/env python3
# SP289: find the 'bytes' typedef in aead_aead.h.
import io, re
p = '/mnt/f/AEAD/include/aead/aead_aead.h'
t = io.open(p, encoding='utf-8', errors='replace').read()
for m in re.finditer(r'typedef', t):
    seg = t[m.start():m.start() + 250]
    if 'bytes' in seg:
        print(repr(seg))
        print('---')

