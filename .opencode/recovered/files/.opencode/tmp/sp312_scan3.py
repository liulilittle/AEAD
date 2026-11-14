#!/usr/bin/env python3
# SP312: does any test drive the PKCS#7 unpad diff to 2^30 (byte 3 = 0x40)?
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in [os.path.join(ROOT, 'tests/modes/test_modes.c'),
          os.path.join(ROOT, 'tests/modes/test_constant_time.c')]:
    s = io.open(p, encoding='utf-8', errors='replace').read()
    print('=== %s ===' % os.path.basename(p))
    for i, line in enumerate(s.splitlines()):
        if '0x40' in line or 'unpad' in line.lower() or 'pkcs7' in line.lower():
            print('  %4d: %s' % (i + 1, line.strip()[:100]))

