#!/usr/bin/env python3
import os, re, io
ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

for name in ['AEAD_DIGEST_H', 'AEAD_ED25519_H', 'AEAD_ED448_H', 'AEAD_TLS_HANDSHAKE_H',
             'AEAD_ED448_MAGIC', 'AEAD_HKDF_MAX_OUT_BYTES', 'AEAD_STREAM_ALIGN']:
    hits = []
    for f in sorted(os.listdir(INC)):
        if not f.endswith('.h'):
            continue
        txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'#\s*define\s+%s\s+([^\n]*)' % re.escape(name), txt):
            hits.append((f, m.group(1).strip()[:60]))
    print('%-24s %s' % (name, hits if hits else 'NOT FOUND'))

