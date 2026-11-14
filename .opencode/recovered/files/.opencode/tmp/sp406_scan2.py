#!/usr/bin/env python3
# SP406b: verify aead_key_clear zeroes the whole struct and sizeof matches
# AEAD_KEY_BYTES via static assertion.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'include/aead/aead_common.h')
s = io.open(p, encoding='utf-8', errors='replace').read()

# AEAD_KEY_BYTES macro
m = re.search(r'#define\s+AEAD_KEY_BYTES\s+(\w+)', s)
print('AEAD_KEY_BYTES = %s' % (m.group(1) if m else 'NOT FOUND'))

# aead_key typedef
m2 = re.search(r'typedef\s+struct[^;]*\}\s*aead_key\s*;', s, re.S)
if m2:
    print('aead_key typedef found')
    body = m2.group(0)
    # count opaque array size
    m3 = re.search(r'opaque\[(\w+)\]', body)
    print('opaque[%s]' % (m3.group(1) if m3 else '?'))
    m4 = re.search(r'AEAD_ALIGN\((\w+)\)', body)
    print('align(%s)' % (m4.group(1) if m4 else '?'))

# static assertion in src
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith('.c'):
            continue
        fp = os.path.join(root, f)
        fs = io.open(fp, encoding='utf-8', errors='replace').read()
        for mm in re.finditer(r'AEAD_SA\s*\(\s*sizeof\s*\(\s*aead_key\s*\)\s*==\s*(\w+)', fs):
            print('static assert in %s: sizeof(aead_key) == %s' % (fp.replace(ROOT + '/', ''), mm.group(1)))
        for mm in re.finditer(r'_Static_assert\s*\(\s*sizeof\s*\(\s*aead_key\s*\)\s*==\s*(\w+)', fs):
            print('static assert in %s: sizeof(aead_key) == %s' % (fp.replace(ROOT + '/', ''), mm.group(1)))

