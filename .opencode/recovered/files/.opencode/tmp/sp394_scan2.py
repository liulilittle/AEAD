#!/usr/bin/env python3
# SP394b: scan g_backend_tables for sm4_encrypt_block / aes_encrypt_block
# NULL-ness per backend row.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# find g_backend_tables
m = re.search(r'g_backend_tables\s*\[', s)
if not m:
    print('g_backend_tables not found')
    raise SystemExit

start = s.index('{', m.start())
depth = 0
for i in range(start, len(s)):
    if s[i] == '{':
        depth += 1
    elif s[i] == '}':
        depth -= 1
        if depth == 0:
            end = i + 1
            break
body = s[start:end]

# split into rows by top-level '{...}'
rows = []
depth = 0
row_start = None
for i, c in enumerate(body):
    if c == '{':
        if depth == 1:
            row_start = i
        depth += 1
    elif c == '}':
        depth -= 1
        if depth == 1 and row_start is not None:
            rows.append(body[row_start:i + 1])
            row_start = None

print('rows: %d' % len(rows))
for idx, row in enumerate(rows):
    # backend name: first identifier before ':'
    nm = re.search(r'^\s*\{\s*/\*\s*(\w+)\s*\*/', row)
    name = nm.group(1) if nm else 'row%d' % idx
    sm4 = 'sm4_encrypt_block' in row
    aes = 'aes_encrypt_block' in row
    # NULL vs non-NULL: find the field and check if followed by NULL
    sm4_null = bool(re.search(r'\.sm4_encrypt_block\s*=\s*NULL', row))
    aes_null = bool(re.search(r'\.aes_encrypt_block\s*=\s*NULL', row))
    print('  %-16s sm4=%-5s aes=%-5s (sm4_null=%s aes_null=%s)' % (
        name, sm4, aes, sm4_null, aes_null))

