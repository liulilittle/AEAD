#!/usr/bin/env python3
# SP431d: fixed vector extraction (explicit array size).
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/x86/x86_selftest.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

def extract_vec(name):
    m = re.search(r'static const uint8_t\s+%s\s*\[[^\]]*\]\s*=\s*\{([^}]*)\}' % name, s, re.S)
    if not m:
        return None
    return bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', m.group(1)))

for name in ['kat_key128', 'kat_key192', 'kat_key256', 'kat_plain',
             'kat_aes128', 'kat_aes192', 'kat_aes256',
             'kat_sm4_key', 'kat_sm4_plain', 'kat_sm4_cipher']:
    v = extract_vec(name)
    print('%-14s %s' % (name, v.hex() if v else 'NOT FOUND'))

print()
try:
    from Crypto.Cipher import AES
    for kn, cn in [('kat_key128', 'kat_aes128'), ('kat_key192', 'kat_aes192'), ('kat_key256', 'kat_aes256')]:
        key = extract_vec(kn)
        pt = extract_vec('kat_plain')
        want = extract_vec(cn)
        got = AES.new(key, AES.MODE_ECB).encrypt(pt)
        print('%s -> %s: %s' % (kn, cn, 'OK' if got == want else 'FAIL'))
except ImportError:
    print('pycryptodome not available')

print()
sm4_key = extract_vec('kat_sm4_key')
sm4_pt = extract_vec('kat_sm4_plain')
sm4_ct = extract_vec('kat_sm4_cipher')
print('SM4 key: %s' % sm4_key.hex())
print('SM4 pt:  %s' % sm4_pt.hex())
print('SM4 ct:  %s' % sm4_ct.hex())
if sm4_key.hex() == '0123456789abcdeffedcba9876543210':
    print('SM4 ct == GB/T 32907 example: %s'
          % (sm4_ct.hex() == '681edf34d206965e86b3e94f536e4246'))

