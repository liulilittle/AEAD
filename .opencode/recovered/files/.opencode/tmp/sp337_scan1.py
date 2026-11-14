#!/usr/bin/env python3
# SP337: does core_ct_memcmp_high_bits cover multi-byte diff accumulation?
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'tests/soft/test_core_utils.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
# find all aead_ct_memcmp calls in the test file
print('=== aead_ct_memcmp calls ===')
for i, l in enumerate(s.splitlines(), 1):
    if 'aead_ct_memcmp' in l:
        print('  %4d: %s' % (i, l.strip()[:110]))
print()
# check if any test sets multiple bytes simultaneously
print('=== multi-byte patterns ===')
for i, l in enumerate(s.splitlines(), 1):
    if re.search(r'(0xff|0xFF|memset.*0x)', l):
        print('  %4d: %s' % (i, l.strip()[:110]))

