#!/usr/bin/env python3
# SP293: inspect the two differing blocks -- are they whitelisted, or real
# drift that the gate should catch?
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
for rel, idx in [('docs/api/aead_tls_handshake', 1), ('docs/guide/quickstart', 4)]:
    en = os.path.join(ROOT, rel + '.en.md')
    zh = os.path.join(ROOT, rel + '.zh.md')
    be = blocks(io.open(en, encoding='utf-8', errors='replace').read())
    bz = blocks(io.open(zh, encoding='utf-8', errors='replace').read())
    print('=== %s block %d ===' % (rel, idx))
    print('--- en ---')
    print(be[idx][:300])
    print('--- zh ---')
    print(bz[idx][:300])
    print()

