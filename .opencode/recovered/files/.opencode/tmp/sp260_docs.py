#!/usr/bin/env python3
import os, re, io
ROOT = '/mnt/f/AEAD'

names = ['AEAD_AES_BCAST_BYTES', 'AEAD_ARIA_KEY_PAD_BYTES', 'AEAD_ARIA_MAX_KEY_SIZE',
         'AEAD_HKDF_MAX_OUT_BYTES', 'AEAD_HMAC_CTX_ALIGN',
         'AEAD_POLY1305_KEY_BYTES', 'AEAD_POLY1305_TAG_BYTES',
         'AEAD_TLS13_SCHEDULE_ALIGN', 'AEAD_TLS_HRR_RANDOM_BYTES',
         'AEAD_TLS_HS_MSG_HELLO_REQUEST']

print('=== exact-name mentions in docs/ ===')
for name in names:
    hits = []
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'docs')):
        for fn in filenames:
            if not fn.endswith('.md'):
                continue
            p = os.path.join(dirpath, fn)
            t = io.open(p, encoding='utf-8', errors='replace').read()
            if re.search(r'\b%s\b' % re.escape(name), t):
                hits.append(os.path.relpath(p, ROOT))
    print('  %-32s %s' % (name, hits[:2] if hits else 'NOT MENTIONED'))

print()
print('=== partial-name mentions (e.g. MAX_KEY_SIZE without prefix) ===')
for name in names:
    short = name.split('_')[-2] + '_' + name.split('_')[-1] if name.count('_') > 1 else name
    hits = []
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'docs')):
        for fn in filenames:
            if not fn.endswith('.md'):
                continue
            p = os.path.join(dirpath, fn)
            t = io.open(p, encoding='utf-8', errors='replace').read()
            if name not in t and re.search(r'\b%s\b' % re.escape(short), t):
                hits.append(os.path.relpath(p, ROOT))
    print('  %-32s short=%-24s %s' % (name, short, hits[:2] if hits else '-'))

