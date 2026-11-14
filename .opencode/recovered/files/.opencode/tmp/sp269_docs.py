#!/usr/bin/env python3
# Are the 32 uncovered declarations documented in docs/api?
import io, os, re

ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs/api')

doc_text = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in filenames:
        if fn.endswith('.md'):
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                    errors='replace').read())
all_doc = '\n'.join(doc_text)

names = ['aead_siv_key_clear', 'aead_any_stream_clear', 'aead_gcm_stream_clear',
         'aead_ccm_stream_clear', 'aead_eax_stream_clear', 'aead_ocb_stream_clear',
         'aead_chacha20_poly1305_stream_clear', 'aead_backend_force_poison',
         'aead_cpu_get_info', 'aead_digest_init', 'aead_digest_clear',
         'aead_blake2b', 'aead_blake2s', 'aead_sm3', 'aead_sha256_init',
         'aead_sha256_clear', 'aead_hmac_sha256_clear',
         'aead_hkdf_sha256_expand_clear', 'aead_hmac_clear',
         'aead_tls13_schedule_master', 'aead_tls13_schedule_clear',
         'aead_ctr_remaining']

for n in names:
    hits = len(re.findall(r'\b%s\b' % re.escape(n), all_doc))
    print('%-42s doc hits=%d' % (n, hits))

