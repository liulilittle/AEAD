#!/usr/bin/env python3
# SP426b: verify aead_soft_ops definition and table NULL distribution.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# aead_soft_ops definition
m = re.search(r'aead_soft_ops\s*=', s)
if m:
    start = max(0, m.start() - 100)
    print('=== aead_soft_ops context ===')
    print(s[start:m.start() + 200])
    print()

# table rows: count NULL vs non-NULL entries per architecture
# find g_backend_tables
m2 = re.search(r'g_backend_tables\s*\[\s*AEAD_BACKEND_TABLE_LEN\s*\]\s*=', s)
if m2:
    brace = s.index('{', m2.start())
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
    # count top-level rows
    rows = []
    d = 0
    rs = None
    for i, c in enumerate(body):
        if c == '{':
            if d == 1:
                rs = i
            d += 1
        elif c == '}':
            d -= 1
            if d == 1 and rs is not None:
                rows.append(body[rs:i + 1])
                rs = None
    print('table rows: %d' % len(rows))
    for idx, row in enumerate(rows):
        nm = re.search(r'/\*\s*(\w+)\s*\*/', row)
        name = nm.group(1) if nm else 'row%d' % idx
        nulls = len(re.findall(r'=\s*NULL', row))
        total = len(re.findall(r'=\s*', row))
        print('  %-16s NULL slots: %d' % (name, nulls))

