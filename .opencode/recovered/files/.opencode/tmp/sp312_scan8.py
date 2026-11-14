#!/usr/bin/env python3
# SP312: check whether a pad value of 0x40 (diff bit 30) is ever tested.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
# The stream_pad_ok diff is nonzero only when a byte inside the pad region
# differs from `pad`. With pad=0x40 and a corrupt byte 0x00 at position 3,
# diff = 0x40 << 24 = 2^30.
print('=== searching for 0x40 pad values in pkcs7 tests ===')
for p in glob.glob(os.path.join(ROOT, 'tests/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'pkcs7' not in s.lower():
        continue
    for i, line in enumerate(s.splitlines()):
        if '0x40' in line and ('pad' in line.lower() or 'memset' in line.lower()):
            print('  %s:%d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:90]))

