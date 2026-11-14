#!/usr/bin/env python3
# SP436: locate aead_backend_resolve and related env handling.
import io, os, re
ROOT = '/mnt/f/AEAD'

# search in src/core only
p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

def extract(fn, src=None):
    src = src if src is not None else s
    m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, src)
    if not m:
        return None
    start = m.start()
    brace = src.index('{', start)
    depth = 0
    for i in range(brace, len(src)):
        if src[i] == '{':
            depth += 1
        elif src[i] == '}':
            depth -= 1
            if depth == 0:
                end = i + 1
                break
    return src[start:end]

for fn in ['aead_backend_resolve', 'aead_cpu_apply_env', 'aead_backend_announce',
           'aead_backend_name', 'aead_backend_selftest']:
    body = extract(fn)
    if body:
        print('=== %s (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body[:2000])
        print()
    else:
        print('=== %s NOT FOUND in aead_cpu.c ===' % fn)
        print()

