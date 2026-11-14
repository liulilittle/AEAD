#!/usr/bin/env python3
import os, re, io
ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include')
syms = ['AEAD_X509_KEY_EC', 'aead_aria_key', 'aead_ghash_soft', 'aead_mac_api',
        'aead_mode_fn', 'aead_siv', 'aead_tls_suites', 'aead_tls12_engine',
        'aead_backend_hooks', 'aead_pubkey_rng_fn', 'AEAD_X509_SIG_ED25519']
alltxt = {}
for dirpath, _, files in os.walk(INC):
    for f in files:
        if f.endswith('.h'):
            p = os.path.join(dirpath, f)
            alltxt[p] = io.open(p, encoding='utf-8', errors='replace').read()
for s in syms:
    hits = [p for p, t in alltxt.items() if re.search(r'\b%s\b' % re.escape(s), t)]
    print('%-24s %s' % (s, hits[:2] if hits else 'NOT FOUND in include/'))

