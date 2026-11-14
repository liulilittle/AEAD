#!/usr/bin/env python3
# SP414b: verify AEAD_BACKEND_TABLE_LEN == AEAD_BACKEND_COUNT and
# g_backend_tables is declared with that length.
import io, os, re
ROOT = '/mnt/f/AEAD'

# find TABLE_LEN definition
for base in ['include', 'src']:
    for root, dirs, files in os.walk(os.path.join(ROOT, base)):
        for f in files:
            if not f.endswith('.h'):
                continue
            p = os.path.join(root, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            for m in re.finditer(r'#define\s+AEAD_BACKEND_TABLE_LEN\s+(\w+)', s):
                print('AEAD_BACKEND_TABLE_LEN = %s (%s)' % (m.group(1), p.replace(ROOT + '/', '')))
            for m in re.finditer(r'#define\s+AEAD_BACKEND_COUNT\s+(\w+)', s):
                print('AEAD_BACKEND_COUNT = %s (%s)' % (m.group(1), p.replace(ROOT + '/', '')))

# find g_backend_tables declaration
p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
for m in re.finditer(r'g_backend_tables\s*\[([^\]]*)\]', s):
    print('g_backend_tables[%s]' % m.group(1))

