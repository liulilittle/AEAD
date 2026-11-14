#!/usr/bin/env python3
# SP383: map clear functions to ctx kinds by name convention, and verify
# every non-FREE kind has a clear path.
import io, os, re
ROOT = '/mnt/f/AEAD'
common = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

ck = re.search(r'typedef enum aead_ctx_kind\s*\{(.*?)\}\s*aead_ctx_kind;', common, re.S)
kinds = [n for n, v in re.findall(r'(AEAD_CTX_KIND_\w+)\s*=\s*(\d+)', ck.group(1)) if not n.endswith('_COUNT')]
real_kinds = [k for k in kinds if k != 'AEAD_CTX_KIND_FREE']
print('non-FREE kinds (%d): %s' % (len(real_kinds), real_kinds))

# collect all clear function names
clear_fns = set()
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'\b(\w*clear\w*)\s*\([^)]*\)\s*\{', s):
            clear_fns.add(m.group(1))
print()
print('clear functions (%d): %s' % (len(clear_fns), sorted(clear_fns)))

# name-based mapping
name_map = {
    'AEAD_CTX_KIND_KEY': 'aead_key_clear',
    'AEAD_CTX_KIND_SIV_KEY': 'aead_siv_key_clear',
    'AEAD_CTX_KIND_STREAM': 'aead_stream_clear',
    'AEAD_CTX_KIND_XTS': 'aead_xts_clear',
    'AEAD_CTX_KIND_CMAC': 'aead_cmac_clear',
    'AEAD_CTX_KIND_GHASH': 'aead_ghash_clear',
    'AEAD_CTX_KIND_POLYVAL': 'aead_polyval_clear',
    'AEAD_CTX_KIND_CHACHA20': 'aead_chacha20_clear',
    'AEAD_CTX_KIND_POLY1305': 'aead_poly1305_clear',
    'AEAD_CTX_KIND_SHA256': 'aead_sha256_clear',
    'AEAD_CTX_KIND_HMAC_SHA256': 'aead_hmac_sha256_clear',
    'AEAD_CTX_KIND_HKDF_SHA256': 'aead_hkdf_sha256_expand_clear',
    'AEAD_CTX_KIND_GCM_STREAM': 'gcm_clear',
    'AEAD_CTX_KIND_CCM_STREAM': 'ccm_clear',
    'AEAD_CTX_KIND_EAX_STREAM': 'eax_clear',
    'AEAD_CTX_KIND_OCB_STREAM': 'ocb_clear',
    'AEAD_CTX_KIND_CCP_STREAM': 'ccp_clear',
    'AEAD_CTX_KIND_ANY_STREAM': 'aead_any_stream_clear',
}
print()
print('=== coverage ===')
missing = []
for kind, fn in name_map.items():
    found = fn in clear_fns
    if not found:
        missing.append((kind, fn))
    print('  %-28s %-32s %s' % (kind, fn, 'FOUND' if found else 'MISSING'))
print()
print('missing: %d' % len(missing))
for kind, fn in missing:
    print('  %s -> %s' % (kind, fn))

