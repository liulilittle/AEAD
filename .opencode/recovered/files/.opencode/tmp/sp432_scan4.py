#!/usr/bin/env python3
# SP432d: verify arm AES KATs + GHASH NIST vector.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/arm/selftest.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

def extract_vec(name):
    m = re.search(r'static const uint8_t\s+%s\s*\[[^\]]*\]\s*=\s*\{([^}]*)\}' % name, s, re.S)
    if not m:
        return None
    return bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', m.group(1)))

# AES vectors
print('=== AES vectors ===')
for name in ['kat_key128', 'kat_key192', 'kat_key256', 'kat_pt', 'kat_ct128', 'kat_ct192', 'kat_ct256']:
    v = extract_vec(name)
    print('%-12s %s' % (name, v.hex() if v else 'NOT FOUND'))

print()
try:
    from Crypto.Cipher import AES
    for kn, cn, kl in [('kat_key128', 'kat_ct128', 16), ('kat_key192', 'kat_ct192', 24), ('kat_key256', 'kat_ct256', 32)]:
        key = extract_vec(kn)
        pt = extract_vec('kat_pt')
        ct = extract_vec(cn)
        got = AES.new(key, AES.MODE_ECB).encrypt(pt)
        print('%s -> %s (len %d): %s' % (kn, cn, kl, 'OK' if got == ct else 'FAIL'))
except ImportError:
    print('pycryptodome not available')

# GHASH NIST GCM test case 2: H=66e94bd4ef8a2c3b884cfa59ca342b2e,
# C=0388dace60b6a392f328c2b971b2fe78, len=0000...0080,
# expected S = f38cbb1ad69223dcc3457ae5b6b0f885
print()
print('=== GHASH NIST GCM test case 2 ===')
print('H        = 66e94bd4ef8a2c3b884cfa59ca342b2e')
print('C        = 0388dace60b6a392f328c2b971b2fe78')
print('len      = 00000000000000000000000000000080')
print('expected = f38cbb1ad69223dcc3457ae5b6b0f885')
print('kat_ghash= %s' % extract_vec('kat_ghash').hex())
print('matches NIST: %s' % (extract_vec('kat_ghash').hex() == 'f38cbb1ad69223dcc3457ae5b6b0f885'))

