#!/usr/bin/env python3
# SP281: inspect the real aead_tls_handshake pair's enum decls.
import io, os, re
ROOT = '/mnt/f/AEAD'
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]

for lang in ('en', 'zh'):
    p = os.path.join(ROOT, 'docs/api/aead_tls_handshake.%s.md' % lang)
    t = io.open(p, encoding='utf-8', errors='replace').read()
    for i, b in enumerate(blocks(t)):
        for m in ENUM.finditer(b):
            print('%s block %d: %s' % (lang, i, m.group(3)))

