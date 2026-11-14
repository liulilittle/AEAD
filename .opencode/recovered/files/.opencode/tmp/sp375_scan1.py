#!/usr/bin/env python3
# SP375: audit aead_key_sane / accessors / encrypt_block NULL+soft paths.
import io, os, re
ROOT = '/mnt/f/AEAD'
core = io.open(os.path.join(ROOT, 'src/core/aead_core.c'), encoding='utf-8', errors='replace').read()
key = io.open(os.path.join(ROOT, 'src/core/aead_key.c'), encoding='utf-8', errors='replace').read()
ih = io.open(os.path.join(ROOT, 'src/core/aead_internal.h'), encoding='utf-8', errors='replace').read()

# aead_key_sane
ks = re.search(r'aead_key_sane\(const aead_key \*key_ctx\)\s*\{(.*?)\n\}', core, re.S)
kbody = ks.group(1)
print('=== aead_key_sane ===')
print('NULL check: %s' % ('key_ctx != NULL' in kbody))
print('hdr_sane: %s' % ('aead_hdr_sane' in kbody))
print('kind==KEY: %s' % ('AEAD_CTX_KIND_KEY' in kbody))

# accessors
for fn, expect in [('aead_key_cipher', 'AEAD_CIPHER_NONE'),
                   ('aead_key_backend', 'AEAD_BACKEND_AUTO'),
                   ('aead_key_rounds', '0u')]:
    m = re.search(r'%s\(const aead_key \*key_ctx\)\s*\{(.*?)\n\}' % fn, core, re.S)
    b = m.group(1)
    sane = 'aead_key_sane' in b
    default = ('return %s' % expect) in b
    print('%-20s sane-guard=%s default=%s' % (fn, sane, default))

# key_clear
kc = re.search(r'aead_key_clear\(aead_key \*key_ctx\)\s*\{(.*?)\n\}', core, re.S)
kcb = kc.group(1)
print('aead_key_clear NULL-safe: %s' % ('key_ctx == NULL' in kcb))
print('aead_key_clear zeroises: %s' % ('aead_secure_zero' in kcb))

# encrypt_block: NULL ops slot -> soft + note_use
eb = re.search(r'aead_key_encrypt_block\(const aead_key \*key_ctx,\s*'
               r'uint8_t out\[16\],\s*const uint8_t in\[16\]\)\s*\{(.*?)\n\}', key, re.S)
if eb:
    ebody = eb.group(1)
    print()
    print('=== aead_key_encrypt_block ===')
    print('SM4 path: %s' % ('AEAD_CIPHER_SM4' in ebody))
    print('SM4 ops NULL check: %s' % ('ops->sm4_encrypt_block != NULL' in ebody))
    print('SM4 soft fallback: %s' % ('aead_sm4_encrypt_block_soft' in ebody))
    print('SM4 soft note_use: %s' % ('aead_backend_note_use(AEAD_BACKEND_SOFT)' in ebody))
    print('AES ops NULL check: %s' % ('ops->aes_encrypt_block != NULL' in ebody))
    print('AES soft fallback: %s' % ('aead_aes_encrypt_block_soft' in ebody))
    print('AES soft note_use: %s' % ('aead_backend_note_use(AEAD_BACKEND_SOFT)' in ebody))
    print('returns OK: %s' % ('return AEAD_OK' in ebody))
else:
    print('encrypt_block not matched')

# key_fail zeroises
kf = re.search(r'aead_key_fail\(aead_key \*key_ctx, aead_status st\)\s*\{(.*?)\n\}', key, re.S)
if kf:
    print()
    print('aead_key_fail zeroises: %s' % ('aead_secure_zero' in kf.group(1)))

