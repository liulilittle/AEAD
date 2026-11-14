#!/usr/bin/env python3
# SP454b: extract SHA-256 core functions.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/soft/sha256_soft.c')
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

for fn in ['aead_sha256_block', 'aead_sha256_compress', 'aead_sha256_compress_bulk']:
    body = extract(fn)
    if body:
        print('=== %s (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body[:2000])
        print()
    else:
        print('=== %s NOT FOUND ===' % fn)

