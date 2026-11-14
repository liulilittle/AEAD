#!/usr/bin/env python3
# SP441: extract aead_hdr_sane + aead_hdr_init + aead_ctx_kind_of.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_core.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

def extract(fn, src):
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

for fn in ['aead_hdr_sane', 'aead_hdr_init', 'aead_ctx_kind_of']:
    body = extract(fn, s)
    if body:
        print('=== %s (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body[:1500])
        print()
    else:
        print('=== %s NOT FOUND in aead_core.c ===' % fn)

# also check aead_internal.h for inline versions
p2 = os.path.join(ROOT, 'src/core/aead_internal.h')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
for fn in ['aead_hdr_sane', 'aead_hdr_init', 'aead_ctx_kind_of']:
    m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, s2)
    if m:
        start = m.start()
        brace = s2.index('{', start)
        depth = 0
        for i in range(brace, len(s2)):
            if s2[i] == '{':
                depth += 1
            elif s2[i] == '}':
                depth -= 1
                if depth == 0:
                    end = i + 1
                    break
        body = s2[start:end]
        print('=== %s in aead_internal.h (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body[:1500])
        print()

