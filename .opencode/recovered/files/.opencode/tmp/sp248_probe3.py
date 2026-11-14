#!/usr/bin/env python3
import os, re, io
ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')
syms = ['AEAD_ENABLE_TEST_HOOKS', 'AEAD_FORCE_BACKEND', 'AEAD_NO_TEST_HOOKS',
        'AEAD_PQ_BACKEND', 'AEAD_PQ_SLHDSA_SHA2_128S', 'AEAD_PQ_SLHDSA_SHAKE_128S',
        'AEAD_SINGLE_THREADED_INIT', 'aead_backend_hooks', 'aead_ghash_soft',
        'aead_mac_api', 'aead_mode_fn', 'aead_open_fn', 'aead_pubkey_rng_fn',
        'aead_seal_fn', 'aead_siv', 'aead_stream', 'aead_tls_suites']
live = {}
for f in os.listdir(INC):
    if f.endswith('.h'):
        p = os.path.join(INC, f)
        live[p] = io.open(p, encoding='utf-8', errors='replace').read()
for s in syms:
    hits = [os.path.basename(p) for p, t in live.items()
            if re.search(r'\b%s\b' % re.escape(s), t)]
    print('%-30s %s' % (s, hits[:2] if hits else 'NOT in live include/aead'))

