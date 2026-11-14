#!/usr/bin/env python3
"""verify_gcmsiv.py -- independent cross-check of the AES-GCM-SIV KATs.

verify_kats.c contains its own POLYVAL + counter-mode implementation (see
tests/oracle/verify_kats.c), which is the primary check.  This script is a
second, independent opinion using the `cryptography` package, which ships its
own AES-GCM-SIV implementation.

It parses tests/vectors/kat_gcmsiv.h and re-encrypts every vector.

Usage: python3 tests/oracle/verify_gcmsiv.py
Exit:  0 = all match, 1 = mismatch or parse failure.
"""
import re
import sys
import os

HERE = os.path.dirname(os.path.abspath(__file__))
KAT = os.path.join(HERE, "..", "vectors", "kat_gcmsiv.h")

try:
    from cryptography.hazmat.primitives.ciphers.aead import AESGCMSIV
except ImportError:
    print("SKIP: the `cryptography` package is not installed")
    sys.exit(0)

ROW = re.compile(r'^\s*\{\s*"([^"]*)",\s*"([0-9a-f]*)",\s*"([0-9a-f]*)",\s*'
                 r'"([0-9a-f]*)",\s*"([0-9a-f]*)",\s*"([0-9a-f]*)",\s*'
                 r'"([0-9a-f]*)",\s*"([0-9a-f]*)",\s*(\d+)', re.M)

ok = 0
bad = 0
for m in ROW.finditer(open(KAT, encoding="utf-8").read()):
    ident, key, nonce, aad, _aad2, pt, ct, tag, _tl = m.groups()
    got = AESGCMSIV(bytes.fromhex(key)).encrypt(
        bytes.fromhex(nonce), bytes.fromhex(pt),
        bytes.fromhex(aad) if aad else None)
    want = bytes.fromhex(ct) + bytes.fromhex(tag)
    if got == want:
        ok += 1
    else:
        bad += 1
        print("MISMATCH %s\n  got  %s\n  want %s" % (ident, got.hex(), want.hex()))

print("AES-GCM-SIV: %d ok, %d bad" % (ok, bad))
sys.exit(0 if bad == 0 and ok > 0 else 1)
