#!/usr/bin/env python3
# SP430b: verify the AES and SHA-256 KAT vectors in aead_soft_selftest.
# AES-128 KAT: key=000102...0f, pt=00112233...ff, ct=69c4e0d8...c55a
# This is the well-known FIPS-197 Appendix B/C vector.

# SHA-256("abc") = ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
import hashlib
h = hashlib.sha256(b'abc').hexdigest()
want = 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad'
print('SHA-256("abc") matches KAT: %s' % (h == want))
if h != want:
    print('  got:  %s' % h)
    print('  want: %s' % want)

# AES-128 KAT via pycryptodome if available, else note
try:
    from Crypto.Cipher import AES
    key = bytes(range(16))
    pt = bytes.fromhex('00112233445566778899aabbccddeeff')
    ct = AES.new(key, AES.MODE_ECB).encrypt(pt)
    want_ct = bytes.fromhex('69c4e0d86a7b0430d8cdb78070b4c55a')
    print('AES-128 KAT matches: %s' % (ct == want_ct))
    if ct != want_ct:
        print('  got:  %s' % ct.hex())
        print('  want: %s' % want_ct.hex())
except ImportError:
    print('pycryptodome not available; AES KAT not verified computationally')
    print('  (FIPS-197 Appendix C.1 vector is well-known: 69c4e0d86a7b0430d8cdb78070b4c55a)')

