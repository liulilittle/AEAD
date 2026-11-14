#!/usr/bin/env python3
import os, re, io
ROOT = '/mnt/f/AEAD'
syms = ['AEAD_ENABLE_TEST_HOOKS', 'AEAD_FORCE_BACKEND', 'AEAD_NO_TEST_HOOKS',
        'AEAD_PQ_BACKEND', 'AEAD_PQ_SLHDSA_SHA2_128S', 'AEAD_PQ_SLHDSA_SHAKE_128S',
        'AEAD_SINGLE_THREADED_INIT', 'aead_backend_hooks', 'aead_ghash_soft',
        'aead_mac_api', 'aead_mode_fn', 'aead_open_fn', 'aead_pubkey_rng_fn',
        'aead_seal_fn', 'aead_siv', 'aead_stream', 'aead_tls12_engine',
        'aead_tls_suites']
hits = {}
for dirpath, _, files in os.walk(ROOT):
    if '.opencode' in dirpath or 'build' in dirpath.split(os.sep)[-2:]:
        continue
    for f in files:
        if f.endswith(('.h', '.c', '.md')):
            p = os.path.join(dirpath, f)
            try:
                t = io.open(p, encoding='utf-8', errors='replace').read()
            except Exception:
                continue
            for s in syms:
                if re.search(r'\b%s\b' % re.escape(s), t):
                    hits.setdefault(s, []).append(os.path.relpath(p, ROOT))
for s in syms:
    h = hits.get(s, [])
    print('%-30s %s' % (s, h[:3] if h else 'NOWHERE'))

