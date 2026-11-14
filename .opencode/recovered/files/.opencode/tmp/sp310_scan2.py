#!/usr/bin/env python3
# SP310: which tests exercise aead_ct_is_zero_u32?  Find direct callers.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for base in ['src', 'tests']:
    for p in glob.glob(os.path.join(ROOT, base, '**/*.c'), recursive=True) + \
             glob.glob(os.path.join(ROOT, base, '**/*.h'), recursive=True):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'aead_ct_is_zero_u32' in s:
            n = s.count('aead_ct_is_zero_u32')
            print('%-50s %d' % (os.path.relpath(p, ROOT), n))

