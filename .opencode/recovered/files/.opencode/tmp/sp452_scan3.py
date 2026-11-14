#!/usr/bin/env python3
# SP452c: extract chacha20_soft core functions + verify RFC 8439.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/soft/chacha20_soft.c')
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

for fn in ['aead_chacha20_block_ietf', 'aead_chacha20_xor', 'aead_chacha_permute',
           'aead_quarter_round', 'aead_chacha_load_key', 'aead_chacha_serialize']:
    body = extract(fn)
    if body:
        print('=== %s (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body[:1500])
        print()
    else:
        print('=== %s NOT FOUND ===' % fn)

