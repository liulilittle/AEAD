#!/usr/bin/env python3
# SP431: locate aead_x86_selftest and enumerate its KAT coverage.
import io, os, re
ROOT = '/mnt/f/AEAD'

def extract(s, start):
    brace = s.index('{', start)
    depth = 0
    for i in range(brace, len(s)):
        if s[i] == '{':
            depth += 1
        elif s[i] == '}':
            depth -= 1
            if depth == 0:
                return s[start:i + 1]
    return s[start:start + 2000]

p = os.path.join(ROOT, 'src/x86/x86_selftest.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
m = re.search(r'\baead_x86_selftest\s*\([^)]*\)\s*\{', s)
body = extract(s, m.start())
print('=== aead_x86_selftest (%d lines) ===' % (body.count('\n') + 1))
print(body)

