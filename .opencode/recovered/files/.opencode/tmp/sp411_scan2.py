#!/usr/bin/env python3
# SP411b: assess whether aead_key_dbl duplicates aead_dbl_128 against the
# documented "no duplicate dbl" rule.
import io, os, re
ROOT = '/mnt/f/AEAD'

# read the api_internal comment
p = os.path.join(ROOT, 'src/core/aead_api_internal.h')
s = io.open(p, encoding='utf-8', errors='replace').read()
m = re.search(r'dbl\(\)[^.]*\.[^.]*\.[^.]*\.', s, re.S)
print('=== aead_api_internal.h comment ===')
if m:
    print(m.group(0)[:600])
print()

# read aead_common.c comment
p2 = os.path.join(ROOT, 'src/aead/aead_common.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
m2 = re.search(r'void aead_dbl_128', s2)
start = max(0, m2.start() - 800)
print('=== aead_common.c comment before aead_dbl_128 ===')
print(s2[start:m2.start()][:800])

