#!/usr/bin/env python3
# SP437d: confirm TABLE_LEN and POISON id range.
import io, os, re
ROOT = '/mnt/f/AEAD'

# search all headers for TABLE_LEN
for root, dirs, files in os.walk(os.path.join(ROOT, 'include')):
    for f in files:
        if not f.endswith('.h'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'AEAD_BACKEND_TABLE_LEN' in s:
            for mm in re.finditer(r'AEAD_BACKEND_TABLE_LEN[^\n]*', s):
                print('%s: %s' % (p.replace(ROOT + '/', ''), mm.group(0).strip()))

print()
# POISON id
p = os.path.join(ROOT, 'src/core/aead_api_internal.h')
s = io.open(p, encoding='utf-8', errors='replace').read()
for mm in re.finditer(r'AEAD_POISON_BACKEND_ID[^\n]*', s):
    print('aead_api_internal.h: %s' % mm.group(0).strip())

# AEAD_FORCE_BAD
for root, dirs, files in os.walk(os.path.join(ROOT, 'src/core')):
    for f in files:
        if not f.endswith(('.h', '.c')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for mm in re.finditer(r'AEAD_FORCE_BAD[^\n]*', s):
            print('%s: %s' % (f, mm.group(0).strip()))

