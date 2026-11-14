#!/usr/bin/env python3
# SP432c: verify arm selftest KAT vectors.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/arm/selftest.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

def extract_vec(name):
    m = re.search(r'static const uint8_t\s+%s\s*\[[^\]]*\]\s*=\s*\{([^}]*)\}' % name, s, re.S)
    if not m:
        return None
    return bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', m.group(1)))

# arm KAT vectors
print('=== vector dump ===')
for name in ['kat_sm4', 'kat_sm4_ct', 'kat_h', 'kat_c', 'kat_lenblk', 'kat_ghash']:
    v = extract_vec(name)
    print('%-12s %s' % (name, v.hex() if v else 'NOT FOUND'))

# g_aes_kats is a struct array; extract it
m = re.search(r'g_aes_kats\s*\[[^\]]*\]\s*=\s*\{(.*?)\};', s, re.S)
if m:
    print()
    print('=== g_aes_kats ===')
    block = m.group(1)
    # each entry: { key, key_len, pt, ct }
    entries = re.findall(r'\{([^}]*)\}', block, re.S)
    for i, e in enumerate(entries):
        toks = [t.strip() for t in e.split(',') if t.strip()]
        print('kat[%d]: %s' % (i, ' '.join(toks)))

# verify AES with pycryptodome
print()
try:
    from Crypto.Cipher import AES
    # g_aes_kats: parse via hex literals
    for i, e in enumerate(entries):
        toks = [t.strip() for t in e.split(',') if t.strip()]
        # find key_len
        kl = int(toks[1]) if len(toks) > 1 else None
        # hex arrays
        def hx(t):
            m2 = re.search(r'\{([^}]*)\}', t)
            return bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', m2.group(1))) if m2 else None
        key = hx(toks[0]); pt = hx(toks[2]); ct = hx(toks[3])
        if key and pt and ct:
            got = AES.new(key, AES.MODE_ECB).encrypt(pt)
            print('AES kat[%d] key_len=%d: %s' % (i, len(key), 'OK' if got == ct else 'FAIL'))
except ImportError:
    print('pycryptodome not available')

# SM4 GB/T 32907
print()
sm4 = extract_vec('kat_sm4')
sm4ct = extract_vec('kat_sm4_ct')
print('SM4 pt: %s' % sm4.hex() if sm4 else 'SM4 pt: NOT FOUND')
print('SM4 ct: %s' % sm4ct.hex() if sm4ct else 'SM4 ct: NOT FOUND')
if sm4 and sm4ct and sm4.hex() == '0123456789abcdeffedcba9876543210':
    print('SM4 ct == GB/T 32907 example: %s' % (sm4ct.hex() == '681edf34d206965e86b3e94f536e4246'))

