#!/usr/bin/env python3
import os, re, io
ROOT = '/mnt/f/AEAD'

names = ['AEAD_AES_BCAST_BYTES', 'AEAD_ARIA_KEY_PAD_BYTES', 'AEAD_ARIA_MAX_KEY_SIZE',
         'AEAD_HKDF_MAX_OUT_BYTES', 'AEAD_HMAC_CTX_ALIGN', 'AEAD_POLY1305_KEY_BYTES',
         'AEAD_POLY1305_TAG_BYTES', 'AEAD_TLS13_SCHEDULE_ALIGN',
         'AEAD_TLS_HRR_RANDOM_BYTES', 'AEAD_TLS_HS_MSG_HELLO_REQUEST']

for name in names:
    hits = []
    for base in ['src', 'tests', 'bench', 'docs', 'scripts']:
        for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
            dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git', 'backups')]
            for fn in filenames:
                if not fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
                    continue
                p = os.path.join(dirpath, fn)
                try:
                    t = io.open(p, encoding='utf-8', errors='replace').read()
                except Exception:
                    continue
                if name in t:
                    hits.append(os.path.relpath(p, ROOT))
    print('%-32s %s' % (name, hits[:3] if hits else 'TRULY UNUSED'))

