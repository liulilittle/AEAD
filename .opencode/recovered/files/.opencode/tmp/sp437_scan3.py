#!/usr/bin/env python3
# SP437c: full g_backend_tables + TABLE_LEN definition.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# print the raw initializer block
m = re.search(r'(static const aead_backend_ops \*const g_backend_tables\[AEAD_BACKEND_TABLE_LEN\]\s*=\s*\{.*?\};)', s, re.S)
if m:
    print('=== raw g_backend_tables ===')
    print(m.group(1))
    print()

# TABLE_LEN in headers
for hp in ['include/aead/aead_common.h', 'include/aead/aead_cpu.h', 'src/core/aead_internal.h',
           'src/core/aead_api_internal.h']:
    fp = os.path.join(ROOT, hp)
    if not os.path.exists(fp):
        continue
    hs = io.open(fp, encoding='utf-8', errors='replace').read()
    for mm in re.finditer(r'#define\s+AEAD_BACKEND_TABLE_LEN\s+([^\n]+)', hs):
        print('%s: AEAD_BACKEND_TABLE_LEN = %s' % (hp, mm.group(1).strip()))
    for mm in re.finditer(r'AEAD_BACKEND_TABLE_LEN\s*=\s*([^\n,]+)', hs):
        print('%s: AEAD_BACKEND_TABLE_LEN = %s' % (hp, mm.group(1).strip()))

# POISON id definition
for hp in ['include/aead/aead_common.h', 'include/aead/aead_cpu.h', 'src/core/aead_internal.h',
           'src/core/aead_api_internal.h', 'src/core/aead_backend_hooks.c']:
    fp = os.path.join(ROOT, hp)
    if not os.path.exists(fp):
        continue
    hs = io.open(fp, encoding='utf-8', errors='replace').read()
    for mm in re.finditer(r'#define\s+AEAD_POISON_BACKEND_ID\s+([^\n]+)', hs):
        print('%s: AEAD_POISON_BACKEND_ID = %s' % (hp, mm.group(1).strip()))
    for mm in re.finditer(r'\bAEAD_POISON_BACKEND_ID\s*=\s*([^\n,]+)', hs):
        print('%s: AEAD_POISON_BACKEND_ID = %s' % (hp, mm.group(1).strip()))

