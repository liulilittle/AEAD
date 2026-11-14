#!/usr/bin/env python3
# SP429: extract aead_neon_ops and aead_neon_counted_ops slot lists and compare.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

def extract_init(s, name):
    # find "const aead_backend_ops NAME = {" and capture balanced braces
    m = re.search(r'aead_backend_ops\s+%s\s*=\s*\{' % name, s)
    if not m:
        return None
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
    # split top-level commas
    slots = []
    d = 0
    cur = ''
    for c in body:
        if c == '{':
            d += 1
            cur += c
        elif c == '}':
            d -= 1
            cur += c
        elif c == ',' and d == 1:
            slots.append(cur.strip())
            cur = ''
        else:
            cur += c
    if cur.strip():
        slots.append(cur.strip())
    return slots

neon = extract_init(s, 'aead_neon_ops')
counted = extract_init(s, 'aead_neon_counted_ops')

print('aead_neon_ops slots: %d' % (len(neon) if neon else -1))
print('aead_neon_counted_ops slots: %d' % (len(counted) if counted else -1))
print()

if neon and counted:
    print('=== slot-by-slot comparison ===')
    for i in range(max(len(neon), len(counted))):
        n = neon[i] if i < len(neon) else '<missing>'
        c = counted[i] if i < len(counted) else '<missing>'
        # classify: NULL vs non-NULL
        n_null = n == 'NULL'
        c_null = c == 'NULL'
        match = (n_null == c_null)
        flag = 'OK' if match else 'MISMATCH'
        print('  [%2d] neon=%-40s counted=%-40s %s' % (i, n[:40], c[:40], flag))
    mismatches = sum(1 for i in range(min(len(neon), len(counted)))
                     if (neon[i] == 'NULL') != (counted[i] == 'NULL'))
    print()
    print('NULL-pattern mismatches: %d' % mismatches)
    print('counts equal: %s' % (len(neon) == len(counted)))

