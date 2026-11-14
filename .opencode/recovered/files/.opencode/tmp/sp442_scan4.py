#!/usr/bin/env python3
# SP442d: extract status enum from aead_common.h lines 140-180.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'include/aead/aead_common.h')
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.splitlines()
# find the enum block containing AEAD_OK
start = None
for i, l in enumerate(lines):
    if 'AEAD_OK' in l and '=' in l:
        start = i
        break
if start:
    # walk back to find 'typedef enum'
    for j in range(start, max(0, start - 20), -1):
        if 'enum' in lines[j]:
            start = j
            break
    # walk forward to find closing '}'
    end = start
    for j in range(start, min(len(lines), start + 60)):
        if '}' in lines[j]:
            end = j
            break
    print('=== status enum (lines %d-%d) ===' % (start + 1, end + 1))
    for j in range(start, end + 1):
        print('%4d: %s' % (j + 1, lines[j]))
    # extract names
    block = '\n'.join(lines[start:end + 1])
    sts = re.findall(r'(AEAD_(?:OK|ERR_\w+))\s*=\s*(-?\d+)', block)
    print()
    print('=== extracted (%d) ===' % len(sts))
    for i, (n, v) in enumerate(sts):
        print('%2d. %-32s = %s' % (i, n, v))

