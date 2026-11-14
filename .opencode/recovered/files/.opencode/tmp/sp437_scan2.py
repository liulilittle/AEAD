#!/usr/bin/env python3
# SP437b: verify g_backend_tables slots vs enum + poison id bounds.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# extract g_backend_tables initializer (strip comments first)
m = re.search(r'g_backend_tables\[AEAD_BACKEND_TABLE_LEN\]\s*=\s*\{(.*?)\};', s, re.S)
if m:
    block = re.sub(r'/\*.*?\*/', '', m.group(1), flags=re.S)
    block = re.sub(r'//[^\n]*', '', block)
    entries = re.findall(r'(&aead_\w+_ops|NULL)', block)
    print('=== g_backend_tables (%d entries) ===' % len(entries))
    for i, e in enumerate(entries):
        print('%2d. %s' % (i, e))
    print()
    print('NULL count: %d' % entries.count('NULL'))
    print('non-NULL count: %d' % (len(entries) - entries.count('NULL')))

# AEAD_BACKEND_TABLE_LEN and POISON id
p2 = os.path.join(ROOT, 'include/aead/aead_common.h')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
for pat in [r'AEAD_BACKEND_TABLE_LEN', r'AEAD_POISON_BACKEND_ID', r'AEAD_FORCE_BAD']:
    for mm in re.finditer(r'#define\s+%s\s+([^\n]+)' % pat, s2):
        print('%s = %s' % (pat, mm.group(1).strip()))
    for mm in re.finditer(r'\b%s\s*=\s*([^\n,]+)' % pat, s2):
        print('%s = %s' % (pat, mm.group(1).strip()))

# check POISON id range
p3 = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s3 = io.open(p3, encoding='utf-8', errors='replace').read()
for mm in re.finditer(r'AEAD_POISON_BACKEND_ID[^\n]*', s3):
    print('use: %s' % mm.group(0).strip())

