#!/usr/bin/env python3
# SP457b: extract aead_keccak_f1600.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/soft/sha3_soft.c')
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

body = extract('aead_keccak_f1600')
if body:
    print('=== aead_keccak_f1600 (%d lines) ===' % body.count('\n') + 1)
    print(body[:2500])
else:
    print('=== aead_keccak_f1600 NOT FOUND ===')

