#!/usr/bin/env python3
# SP265: for each undocumented macro, check whether it is used by public API
# headers (i.e. appears in a prototype's parameter/return type or a struct
# field) vs only in .c files (internal).
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
SRC = os.path.join(ROOT, 'src')
TESTS = os.path.join(ROOT, 'tests')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

names = ['AEAD_ARIA_KEY_SIZE_192', 'AEAD_ARIA_KEY_SIZE_256',
         'AEAD_ARIA_MAX_KEY_SIZE', 'AEAD_CPU_ADX', 'AEAD_CPU_AVX512IFMA',
         'AEAD_HKDF_MAX_OUT_BYTES', 'AEAD_HMAC_CTX_ALIGN',
         'AEAD_POLY1305_KEY_BYTES', 'AEAD_POLY1305_TAG_BYTES',
         'AEAD_RSA_MAX_BITS', 'AEAD_TLS13_SCHEDULE_ALIGN',
         'AEAD_TLS_HRR_RANDOM_BYTES', 'AEAD_TLS_HS_ECDHE_MAX',
         'AEAD_TLS_HS_MSG_HELLO_REQUEST', 'AEAD_TLS_HS_SECRET_MAX']

for n in names:
    used_in_hdr = []
    for fn in sorted(os.listdir(HDR)):
        if not fn.endswith('.h'):
            continue
        t = io.open(os.path.join(HDR, fn), encoding='utf-8',
                    errors='replace').read()
        if re.search(r'\b%s\b' % re.escape(n), t):
            used_in_hdr.append(fn)
    used_in_src = []
    for dirpath, dirnames, filenames in os.walk(SRC):
        for fn in sorted(filenames):
            if not fn.endswith(('.c', '.h')):
                continue
            t = io.open(os.path.join(dirpath, fn), encoding='utf-8',
                        errors='replace').read()
            if re.search(r'\b%s\b' % re.escape(n), t):
                used_in_src.append(os.path.relpath(os.path.join(dirpath, fn), ROOT))
    print('%-36s hdr=%s src=%s' % (n, used_in_hdr, used_in_src[:3]))

