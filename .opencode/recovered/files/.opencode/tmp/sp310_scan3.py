#!/usr/bin/env python3
# SP310: aead_ct_is_zero_u32 is used in aead_core.c and aead_stream.c.
# Are there tests that exercise these paths with v = 2^30+1?
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in [os.path.join(ROOT, 'src/core/aead_core.c'), os.path.join(ROOT, 'src/modes/aead_stream.c')]:
    s = io.open(p, encoding='utf-8', errors='replace').read()
    i = s.find('aead_ct_is_zero_u32')
    print('=== %s ===' % os.path.basename(p))
    print(s[max(0, i - 300):i + 200])
    print()

