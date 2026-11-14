#!/usr/bin/env python3
# SP436c: full aead_backend_resolve + aead_backend_compiled + aead_backend_forced.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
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

print('=== aead_backend_resolve (full) ===')
print(extract('aead_backend_resolve'))

print()
for fn in ['aead_backend_compiled', 'aead_backend_forced', 'aead_cpu_env_status']:
    body = extract(fn)
    if body:
        print('=== %s ===' % fn)
        print(body)
        print()

