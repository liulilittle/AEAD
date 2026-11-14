#!/usr/bin/env python3
# SP308: mutation test -- break a key judgement in the C code, verify ctest
# goes RED, then restore and verify GREEN.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
# A key judgement in the constant-time comparison (a security-critical path).
CANDIDATES = [
    'src/aead_common.c',
    'src/aead_constant_time.c',
    'src/aead_memcmp.c',
]
# find the constant-time compare implementation
import glob
for p in glob.glob(os.path.join(ROOT, 'src/*.c')):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'constant_time' in s.lower() or 'consttime' in s.lower() or 'ct_' in s.lower():
        print('candidate: %s' % os.path.basename(p))

