#!/usr/bin/env python3
# SP312: for aead_stream.c's diff (word-wise OR, up to 0xFFFFFFFF), >>30 vs
# >>31 DIFFER at v-1 = 2^30 (v = 2^30+1).  Check whether any test drives diff
# to 2^30 in the PKCS#7 unpad path.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== tests exercising pkcs7 unpad ===')
for p in glob.glob(os.path.join(ROOT, 'tests/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'pkcs7' in s.lower() or 'unpad' in s.lower():
        print('  ' + os.path.relpath(p, ROOT))

