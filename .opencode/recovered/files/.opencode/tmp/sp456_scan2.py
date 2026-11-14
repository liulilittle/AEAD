#!/usr/bin/env python3
# SP456a: extract sha1_block/compress.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/soft/sha1_soft.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
print(s)

