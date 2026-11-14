#!/usr/bin/env python3
# SP290: 'examples/' is not scanned.  Does any macro appear only in examples/?
# And do the whitelisted macros appear in examples/ (which would make them
# 'used' if examples/ were scanned)?
import io, os, re
ROOT = '/mnt/f/AEAD'
WHITELIST = {
    'AEAD_AES_BCAST_BYTES', 'AEAD_ARIA_KEY_PAD_BYTES', 'AEAD_ARIA_MAX_KEY_SIZE',
    'AEAD_HKDF_MAX_OUT_BYTES', 'AEAD_HMAC_CTX_ALIGN', 'AEAD_POLY1305_KEY_BYTES',
    'AEAD_POLY1305_TAG_BYTES', 'AEAD_TLS13_SCHEDULE_ALIGN',
    'AEAD_TLS_HRR_RANDOM_BYTES', 'AEAD_TLS_HS_MSG_HELLO_REQUEST',
}
# scan examples/
ex_text = ''
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'examples')):
    for fn in sorted(filenames):
        try:
            ex_text += io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        except Exception:
            pass
print('examples/ files scanned:', len(ex_text), 'chars')
for name in sorted(WHITELIST):
    if re.search(r'\b%s\b' % name, ex_text):
        print('  %s appears in examples/' % name)
# Also: does examples/ use any public macro that is otherwise unused?

