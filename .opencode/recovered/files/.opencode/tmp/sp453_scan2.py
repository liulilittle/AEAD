#!/usr/bin/env python3
# SP453b: extract poly1305 core functions + verify RFC 8439 §2.5.2 tag.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/soft/poly1305_soft.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

def extract(fn):
    m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, s)
    if not m:
        return None
    start = m.start()
    brace = s.index('{', start)
    depth = 0
    for i in range(brace, len(s)):
        if s[i] == '{':
            depth += 1
        elif s[i] == '}':
            depth -= 1
            if depth == 0:
                end = i + 1
                break
    return s[start:end]

for fn in ['aead_p1305_init', 'aead_p1305_block', 'aead_poly1305_soft']:
    body = extract(fn)
    if body:
        print('=== %s (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body[:1600])
        print()
    else:
        print('=== %s NOT FOUND ===' % fn)

