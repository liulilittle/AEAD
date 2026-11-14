#!/usr/bin/env python3
# SP330: what boundary cases does each AEAD test file cover?
import io, os, re
ROOT = '/mnt/f/AEAD'
KEYS = ['empty', 'zero-length', 'null', 'invalid', 'tamper', 'wrong key',
        'wrong nonce', 'aad', 'tag', 'overflow', 'truncat', 'boundary',
        'edge', 'max', 'min', 'malformed', 'reject']
for name in ['test_aead_any.c', 'test_aead_ccm.c', 'test_aead_eax.c',
             'test_aead_gcm.c', 'test_aead_ocb.c', 'test_aead_siv.c',
             'test_aead_gcm_siv.c', 'test_aead_extra.c']:
    p = os.path.join(ROOT, 'tests/aead', name)
    if not os.path.isfile(p):
        continue
    s = io.open(p, encoding='utf-8', errors='replace').read()
    hits = []
    for k in KEYS:
        if re.search(k, s, re.I):
            hits.append(k)
    print('%-28s %4d lines  keys: %s' % (name, s.count('\n') + 1, ','.join(hits)))

