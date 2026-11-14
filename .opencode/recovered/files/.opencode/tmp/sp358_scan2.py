#!/usr/bin/env python3
# SP358: verify each call site passes the kind matching the context type.
import io, os, re
ROOT = '/mnt/f/AEAD'
# map: variable prefix -> expected kind
EXPECT = {
    'AEAD_CTX_KIND_KEY': 'key',
    'AEAD_CTX_KIND_SIV_KEY': 'siv_key',
    'AEAD_CTX_KIND_CCM_STREAM': 'ccm_stream',
    'AEAD_CTX_KIND_CCP_STREAM': 'ccp_stream',
    'AEAD_CTX_KIND_EAX_STREAM': 'eax_stream',
    'AEAD_CTX_KIND_GCM_STREAM': 'gcm_stream',
    'AEAD_CTX_KIND_OCB_STREAM': 'ocb_stream',
    'AEAD_CTX_KIND_ANY_STREAM': 'any_stream',
    'AEAD_CTX_KIND_CHACHA20': 'chacha20',
    'AEAD_CTX_KIND_CMAC': 'cmac',
    'AEAD_CTX_KIND_GHASH': 'ghash',
    'AEAD_CTX_KIND_POLYVAL': 'polyval',
    'AEAD_CTX_KIND_POLY1305': 'poly1305',
}
mismatch = []
count = 0
for dp, dn, fn in os.walk(os.path.join(ROOT, 'src')):
    for f in fn:
        if not f.endswith('.c'):
            continue
        p = os.path.join(dp, f)
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
        for i, l in enumerate(lines):
            if 'aead_hdr_valid(' not in l:
                continue
            m = re.search(r'aead_hdr_valid\((\w+),\s*(AEAD_CTX_KIND_\w+)\)', l)
            if not m:
                continue
            count += 1
            var, kind = m.group(1), m.group(2)
            # the variable name should hint the type; flag if clearly mismatched
            v = var.lower()
            if kind == 'AEAD_CTX_KIND_KEY' and v in ('s', 'st', 'ctx', 'stream'):
                mismatch.append((os.path.relpath(p, ROOT), i + 1, var, kind, l.strip()[:70]))
            if kind.endswith('_STREAM') and v in ('key', 'key1', 'key2'):
                mismatch.append((os.path.relpath(p, ROOT), i + 1, var, kind, l.strip()[:70]))
            if kind == 'AEAD_CTX_KIND_CHACHA20' and v in ('key', 'key1', 'key2'):
                mismatch.append((os.path.relpath(p, ROOT), i + 1, var, kind, l.strip()[:70]))
print('parsed call sites: %d' % count)
print('suspicious kind/var mismatches: %d' % len(mismatch))
for m in mismatch:
    print('  %s:%d var=%s kind=%s' % m[:4])
    print('      %s' % m[4])

