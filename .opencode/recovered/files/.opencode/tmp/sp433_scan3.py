#!/usr/bin/env python3
# SP433c: verify sp4 KAT vectors independently.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/sp4/sp4_selftest.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

def extract_vec(name):
    m = re.search(r'static const uint8_t\s+%s\s*\[[^\]]*\]\s*=\s*\{([^}]*)\}' % name, s, re.S)
    if not m:
        return None
    return bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', m.group(1)))

# AES-128 KAT
key = extract_vec('sp4_aes128_key')
pt = extract_vec('sp4_aes128_pt')
ct = extract_vec('sp4_aes128_ct')
print('AES key: %s' % key.hex())
print('AES pt:  %s' % pt.hex())
print('AES ct:  %s' % ct.hex())
try:
    from Crypto.Cipher import AES
    got = AES.new(key, AES.MODE_ECB).encrypt(pt)
    print('AES-128 KAT: %s' % ('OK' if got == ct else 'FAIL'))
except ImportError:
    print('pycryptodome not available')

# ChaCha20 keystream (RFC 8439 test vector)
print()
ck = extract_vec('sp4_chacha_key')
cn = extract_vec('sp4_chacha_nonce')
cks = extract_vec('sp4_chacha_ks')
print('chacha key:   %s' % ck.hex())
print('chacha nonce: %s' % cn.hex())
print('chacha ks:    %s' % cks.hex())
# RFC 8439 section 2.3.2: key=000102..1f, nonce=000000090000004a00000000, counter=1
# keystream = 10f1e7e4d13b5915500fdd1fa32071c4c7d1f4c733c068030422aa9ac3d46c4e
#             d2826446079faa0914c2d705d98b02a2b5129cd1de164eb9cbd083e8a2503c4e
want_ks = bytes.fromhex('10f1e7e4d13b5915500fdd1fa32071c4c7d1f4c733c068030422aa9ac3d46c4ed2826446079faa0914c2d705d98b02a2b5129cd1de164eb9cbd083e8a2503c4e')
print('chacha ks == RFC 8439: %s' % (cks == want_ks))

# GHASH (NIST GCM test case 2)
print()
h = extract_vec('sp4_ghash_h')
c = extract_vec('sp4_ghash_ct')
gs = extract_vec('sp4_ghash_s')
print('ghash h: %s' % h.hex())
print('ghash c: %s' % c.hex())
print('ghash s: %s' % gs.hex())
print('ghash == NIST GCM case 2: %s' % (gs.hex() == 'f38cbb1ad69223dcc3457ae5b6b0f885'))

# Poly1305 (RFC 8439 section 2.5.2)
print()
pk = extract_vec('sp4_p1305_key')
pm = extract_vec('sp4_p1305_msg')
ptag = extract_vec('sp4_p1305_tag')
print('p1305 key: %s' % pk.hex())
print('p1305 msg len: %d' % len(pm) if pm else 'p1305 msg: NOT FOUND')
print('p1305 tag: %s' % ptag.hex())
print('p1305 key == RFC 8439: %s' % (pk.hex() == '85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b'))
print('p1305 tag == RFC 8439 (a8061dc1305136c6c22b8baf0c0127a9): %s' % (ptag.hex() == 'a8061dc1305136c6c22b8baf0c0127a9'))

