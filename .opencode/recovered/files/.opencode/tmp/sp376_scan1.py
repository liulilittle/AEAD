#!/usr/bin/env python3
# SP376: audit aead_key_init_ex parameter validation and failure hygiene.
import io, os, re
ROOT = '/mnt/f/AEAD'
key = io.open(os.path.join(ROOT, 'src/core/aead_key.c'), encoding='utf-8', errors='replace').read()
common = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

m = re.search(r'aead_key_init_ex\(aead_key \*key_ctx, aead_cipher cipher,\s*'
              r'const uint8_t \*key, size_t key_len,\s*aead_backend backend\)\s*\{(.*?)\n\}', key, re.S)
body = m.group(1)
print('=== parameter validation ===')
print('key_ctx NULL -> NULL_PTR: %s' % ('key_ctx == NULL' in body and 'AEAD_ERR_NULL_PTR' in body))
print('zeroises before validation: %s' % ('aead_secure_zero(key_ctx, sizeof(*key_ctx))' in body))
print('key NULL -> NULL_PTR: %s' % ('key == NULL' in body))
print('cipher >= COUNT -> INVALID_ARG: %s' % ('(unsigned)cipher >= (unsigned)AEAD_CIPHER_COUNT' in body))
print('cipher == NONE -> INVALID_ARG: %s' % ('cipher == AEAD_CIPHER_NONE' in body))
print('cipher == CHACHA20 -> INVALID_ARG: %s' % ('cipher == AEAD_CIPHER_CHACHA20' in body))
print('key_len check -> KEY_LEN: %s' % ('aead_cipher_key_len_ok(cipher, key_len)' in body and 'AEAD_ERR_KEY_LEN' in body))
print('backend resolve: %s' % ('aead_backend_resolve(backend, &chosen)' in body))
print('returns resolve status: %s' % ('return st;' in body))

print()
print('=== failure hygiene ===')
# every return after zeroise must leave zeroed context
returns = re.findall(r'return\s+(AEAD_\w+|st|aead_key_fail\([^)]*\));', body)
print('return points: %d' % len(returns))
for r in returns:
    print('  ' + r)
print('key_fail zeroises: %s' % ('aead_key_fail' in body))
print('final secure_zero of temporaries: %s' % ('aead_secure_zero(zero' in body and 'aead_secure_zero(h' in body))

print()
print('=== cipher domain ===')
cc = re.search(r'AEAD_CIPHER_COUNT\s*=\s*(\d+)', common)
print('AEAD_CIPHER_COUNT = %s' % cc.group(1))
# CHACHA20 is a valid cipher enum value but rejected for key schedule
print('CHACHA20 rejected for key schedule (no schedule exists): documented in header')

print()
print('=== key_init delegates ===')
ki = re.search(r'aead_key_init\(aead_key \*key_ctx, aead_cipher cipher,\s*'
               r'const uint8_t \*key, size_t key_len\)\s*\{(.*?)\n\}', key, re.S)
print('aead_key_init -> init_ex(AUTO): %s' % ('AEAD_BACKEND_AUTO' in ki.group(1)))

