#!/usr/bin/env python3
import io, os, re

ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs/api')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

def members_of(body):
    body = strip_comments(body)
    out = {}
    for f in body.split(','):
        f = re.sub(r'\s+', ' ', f).strip()
        if not f:
            continue
        if '=' in f:
            n, v = f.split('=', 1)
            out[n.strip()] = v.strip()
        else:
            out[f] = None
    return out

for fn in ('aead_tls_handshake.en.md', 'aead_tls_handshake.zh.md'):
    t = io.open(os.path.join(DOCS, fn), encoding='utf-8', errors='replace').read()
    print('=== %s ===' % fn)
    for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S):
        blk = m.group(1)
        for em in ENUM.finditer(blk):
            print('  %s -> %s' % (em.group(3), members_of(em.group(2))))

