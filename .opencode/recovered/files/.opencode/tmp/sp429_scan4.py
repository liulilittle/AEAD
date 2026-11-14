#!/usr/bin/env python3
# SP429d: strip comments then extract both tables.
import io, os, re
ROOT = '/mnt/f/AEAD'

def strip_comments(s):
    return re.sub(r'/\*.*?\*/', '', s, flags=re.S)

def extract_init(s, name):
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

p1 = os.path.join(ROOT, 'src/arm/aes_ce.c')
s1 = strip_comments(io.open(p1, encoding='utf-8', errors='replace').read())
neon = extract_init(s1, 'aead_neon_ops')
print('aead_neon_ops: %d slots' % (len(neon) if neon else -1))

p2 = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s2 = strip_comments(io.open(p2, encoding='utf-8', errors='replace').read())
counted = extract_init(s2, 'aead_neon_counted_ops')
print('aead_neon_counted_ops: %d slots' % (len(counted) if counted else -1))
print()

if neon and counted:
    mismatches = 0
    for i in range(max(len(neon), len(counted))):
        n = neon[i] if i < len(neon) else '<missing>'
        c = counted[i] if i < len(counted) else '<missing>'
        n_null = n == 'NULL'
        c_null = c == 'NULL'
        match = (n_null == c_null)
        if not match:
            mismatches += 1
            print('  [%2d] neon=%-42s counted=%-42s MISMATCH' % (i, n[:42], c[:42]))
    print('NULL-pattern mismatches: %d' % mismatches)
    print('slot counts equal: %s' % (len(neon) == len(counted)))

