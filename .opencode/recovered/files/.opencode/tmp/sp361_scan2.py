#!/usr/bin/env python3
# SP361: scan tests/ for references to the identity helpers.
import io, os, re
ROOT = '/mnt/f/AEAD'
syms = ['aead_cipher_name', 'aead_mode_name', 'aead_backend_name',
        'aead_cipher_block_size', 'aead_cipher_key_size', 'aead_cipher_key_len_ok',
        'aead_ctx_kind_name', 'aead_ctx_state_name']
hits = {}
for root, dirs, files in os.walk(os.path.join(ROOT, 'tests')):
    for f in files:
        if not f.endswith(('.c', '.h', '.hpp')):
            continue
        p = os.path.join(root, f)
        try:
            s = io.open(p, encoding='utf-8', errors='replace').read()
        except Exception:
            continue
        for sym in syms:
            if sym in s:
                for i, line in enumerate(s.splitlines(), 1):
                    if sym in line:
                        hits.setdefault(sym, []).append('%s:%d: %s' % (p.replace(ROOT + '/', ''), i, line.strip()[:100]))
for sym in syms:
    lst = hits.get(sym, [])
    print('=== %s: %d refs' % (sym, len(lst)))
    for h in lst[:8]:
        print('   ' + h)

