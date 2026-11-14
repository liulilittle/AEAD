#!/usr/bin/env python3
# SP426c: check g_backend_tables row structure via a simpler scan.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# find the table body
m = re.search(r'g_backend_tables\s*\[\s*AEAD_BACKEND_TABLE_LEN\s*\]\s*=\s*\{', s)
if not m:
    print('table not found')
    raise SystemExit
brace = s.index('{', m.start())
depth = 0
for i in range(brace, len(s)):
    if s[i] == '{':
        depth += 1
    elif s[i] == '}':
        depth -= 1
        if depth == 0:
            end = i + 1
            break
body = s[brace:end]

# split by top-level '{' after the outer '{'
# the table is { {row0}, {row1}, ... } -> find rows at depth 1
rows = []
d = 0
rs = None
for i, c in enumerate(body):
    if c == '{':
        d += 1
        if d == 2:
            rs = i
    elif c == '}':
        if d == 2 and rs is not None:
            rows.append(body[rs:i + 1])
            rs = None
        d -= 1

print('rows found: %d' % len(rows))
for idx, row in enumerate(rows):
    # backend name from comment
    nm = re.search(r'/\*\s*(\w+)\s*\*/', row)
    name = nm.group(1) if nm else 'row%d' % idx
    # count NULL and non-NULL slots
    nulls = len(re.findall(r'=\s*NULL', row))
    # count designated initialisers
    slots = len(re.findall(r'\.\w+\s*=', row))
    print('  %-16s slots: %-3d NULL: %d' % (name, slots, nulls))

