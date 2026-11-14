#!/usr/bin/env python3
# SP289: the 'bytes' typedef is in aead_aead.h?  Search all headers.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'typedef[^;]*bytes[^;]*;', t, re.S):
        print(fn, '::', repr(m.group(0)[:120]))

