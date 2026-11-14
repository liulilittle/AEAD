#!/usr/bin/env python3
# SP439b: verify cipher enum + constants vs switch coverage.
import io, os, re
ROOT = '/mnt/f/AEAD'

# cipher enum
p = os.path.join(ROOT, 'include/aead/aead_common.h')
s = io.open(p, encoding='utf-8', errors='replace').read()
m = re.search(r'AEAD_CIPHER_NONE\s*=\s*0\s*,(.*?)AEAD_CIPHER_COUNT', s, re.S)
ciphers = re.findall(r'AEAD_CIPHER_(\w+)', m.group(1)) if m else []
print('=== cipher enum (%d) ===' % len(ciphers))
for i, c in enumerate(ciphers):
    print('%2d. %s' % (i, c))

# constants
for pat in ['AEAD_BLOCK_BYTES', 'AEAD_CHACHA20_BLOCK_SIZE', 'AEAD_SM4_KEY_SIZE',
            'AEAD_CHACHA20_KEY_SIZE']:
    for mm in re.finditer(r'#define\s+%s\s+([^\n]+)' % pat, s):
        print('%s = %s' % (pat, mm.group(1).strip()))

# switch coverage
p2 = os.path.join(ROOT, 'src/core/aead_core.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
for fn in ['aead_cipher_block_size', 'aead_cipher_key_size', 'aead_cipher_key_len_ok']:
    m2 = re.search(r'\b%s\s*\([^)]*\)\s*\{(.*?)\n\}' % fn, s2, re.S)
    body = m2.group(1) if m2 else ''
    cases = re.findall(r'case\s+AEAD_CIPHER_(\w+):', body)
    print()
    print('=== %s cases ===' % fn)
    for c in cases:
        print('  %s' % c)
    missing = [c for c in ciphers if c not in cases and c != 'NONE']
    print('  missing (excl NONE): %s' % (missing if missing else 'NONE'))

