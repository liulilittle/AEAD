#!/usr/bin/env python3
# SP450b: extract AES helper primitives from aes_soft.c.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/soft/aes_soft.c')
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

for fn in ['aead_aes_add_round_key', 'aead_aes_sub_bytes', 'aead_aes_shift_rows',
           'aead_aes_mix_columns', 'aead_aes_sbox',
           'aead_aes_inv_shift_rows', 'aead_aes_inv_sub_bytes',
           'aead_aes_inv_mix_columns']:
    body = extract(fn)
    if body:
        print('=== %s (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body[:900])
        print()
    else:
        print('=== %s NOT FOUND ===' % fn)

