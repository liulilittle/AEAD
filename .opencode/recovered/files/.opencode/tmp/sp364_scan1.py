#!/usr/bin/env python3
# SP364: audit g_backend_tables index alignment with aead_backend enum,
# and each table's ghash slot (from the ops structs).
import io, os, re
ROOT = '/mnt/f/AEAD'
disp = io.open(os.path.join(ROOT, 'src/core/aead_dispatch.c'), encoding='utf-8', errors='replace').read()
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

# enum backends in order
eb = re.search(r'typedef enum aead_backend\s*\{(.*?)\}\s*aead_backend;', hdr, re.S)
enum = re.findall(r'(AEAD_BACKEND_\w+)\s*=\s*(-?\d+)', eb.group(1))
print('enum order:')
for n, v in enum:
    print('  %2s  %s' % (v, n))

# table entries
tb = re.search(r'g_backend_tables\[AEAD_BACKEND_TABLE_LEN\]\s*=\s*\{(.*?)\};', disp, re.S)
entries = re.findall(r'(&\w+|NULL)\s*,?\s*(?:/\*([^*]*)\*/)?', tb.group(1))
print()
print('table entries (%d):' % len(entries))
for i, (sym, comment) in enumerate(entries):
    print('  [%2d] %-24s %s' % (i, sym, (comment or '').strip()))

# ops struct definitions: find ghash field
print()
print('=== ops structs ghash slot ===')
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'const aead_backend_ops\s+(\w+)\s*=\s*\{(.*?)\n\};', s, re.S):
            name, body = m.group(1), m.group(2)
            ghash = re.search(r'\.ghash\s*=\s*(\w+|NULL)', body)
            aes = re.search(r'\.aes\s*=\s*(\w+|NULL)', body)
            print('  %-24s aes=%-24s ghash=%s' % (name, aes.group(1) if aes else '?', ghash.group(1) if ghash else '?'))

