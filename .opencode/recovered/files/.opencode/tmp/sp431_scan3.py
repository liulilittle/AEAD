#!/usr/bin/env python3
# SP431c: verify x86 KAT vectors against independent implementations.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/x86/x86_selftest.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# extract AES KAT vectors
def extract_vec(name):
    m = re.search(r'static const uint8_t\s+%s\s*\[\s*\]\s*=\s*\{([^}]*)\}' % name, s, re.S)
    if not m:
        return None
    return [int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', m.group(1))]

for name in ['kat_key128', 'kat_key192', 'kat_key256', 'kat_plain', 'kat_aes128', 'kat_aes192', 'kat_aes256', 'kat_sm4_key', 'kat_sm4_plain', 'kat_sm4_cipher']:
    v = extract_vec(name)
    if v:
        print('%-14s %s' % (name, ''.join('%02x' % b for b in v)))

# verify AES with pycryptodome
print()
try:
    from Crypto.Cipher import AES
    for key_name, ct_name, key_len in [('kat_key128', 'kat_aes128', 16),
                                       ('kat_key192', 'kat_aes192', 24),
                                       ('kat_key256', 'kat_aes256', 32)]:
        key = bytes(extract_vec(key_name))
        pt = bytes(extract_vec('kat_plain'))
        want = bytes(extract_vec(ct_name))
        got = AES.new(key, AES.MODE_ECB).encrypt(pt)
        print('%s -> %s: %s' % (key_name, ct_name, 'OK' if got == want else 'FAIL'))
except ImportError:
    print('pycryptodome not available')

# verify SM4 (GB/T 32907-2016 example): key=0123456789abcdeffedcba9876543210,
# pt=0123456789abcdeffedcba9876543210, ct=681edf34d206965e86b3e94f536e4246
print()
sm4_key = bytes(extract_vec('kat_sm4_key'))
sm4_pt = bytes(extract_vec('kat_sm4_plain'))
sm4_ct = bytes(extract_vec('kat_sm4_cipher'))
print('SM4 key: %s' % sm4_key.hex())
print('SM4 pt:  %s' % sm4_pt.hex())
print('SM4 ct:  %s' % sm4_ct.hex())
# GB/T 32907 example vector
if sm4_key.hex() == '0123456789abcdeffedcba9876543210' and sm4_pt.hex() == '0123456789abcdeffedcba9876543210':
    print('SM4 ct == GB/T 32907 example (681edf34d206965e86b3e94f536e4246): %s'
          % (sm4_ct.hex() == '681edf34d206965e86b3e94f536e4246'))

