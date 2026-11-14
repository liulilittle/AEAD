#!/usr/bin/env python3
# SP437e: confirm TABLE_LEN=13 vs 14 initializers; check C semantics.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# count initializers (strip comments)
m = re.search(r'g_backend_tables\[AEAD_BACKEND_TABLE_LEN\]\s*=\s*\{(.*?)\};', s, re.S)
block = re.sub(r'/\*.*?\*/', '', m.group(1), flags=re.S)
block = re.sub(r'//[^\n]*', '', block)
# split by commas at top level
entries = [e.strip() for e in block.split(',') if e.strip()]
print('=== initializer entries (%d) ===' % len(entries))
for i, e in enumerate(entries):
    print('%2d. %s' % (i, e))

print()
print('AEAD_BACKEND_TABLE_LEN = AEAD_BACKEND_COUNT = 13')
print('initializer count = %d' % len(entries))
print('excess entries = %d' % (len(entries) - 13))
print()
print('C99 6.7.8p20: "If an array of unknown size is initialized, its size is')
print('determined by the largest array element index..." — for a sized array,')
print('excess initializers are a constraint violation (C99 6.7.8p2).')
print()
print('BUT: the array is declared with TABLE_LEN=13, so the 14th entry')
print('(AEAD_LOONGARCH_TABLE) would be an excess initializer -> compile error')
print('if TABLE_LEN is really 13. Verify by checking if TABLE_LEN is redefined.')
for mm in re.finditer(r'#define\s+AEAD_BACKEND_TABLE_LEN[^\n]*', s):
    print('  %s' % mm.group(0))
for mm in re.finditer(r'#undef\s+AEAD_BACKEND_TABLE_LEN[^\n]*', s):
    print('  %s' % mm.group(0))

# check if COUNT is really 13
p2 = os.path.join(ROOT, 'include/aead/aead_common.h')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
for mm in re.finditer(r'AEAD_BACKEND_COUNT\s*=\s*(\d+)', s2):
    print('AEAD_BACKEND_COUNT = %s' % mm.group(1))

