#!/usr/bin/env python3
# SP451: extract sm4 core functions from sm4_soft.c.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/soft/sm4_soft.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('file size: %d bytes' % len(s))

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

for fn in ['sm4_expand_key', 'sm4_encrypt_block_soft', 'sm4_decrypt_block_soft']:
    body = extract(fn)
    if body:
        print('=== %s (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body[:1800])
        print()
    else:
        print('=== %s NOT FOUND ===' % fn)

