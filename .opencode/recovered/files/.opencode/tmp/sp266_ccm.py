#!/usr/bin/env python3
# SP266: verify AEAD_CCM_MAX_BYTES_FOR_L against RFC 3610.
# RFC 3610: the length field is L octets (L in 2..8), so the max message
# length is 2^(8L) - 1 bytes.
import io, os, re

ROOT = '/mnt/f/AEAD'

# The macro: (~0ULL) >> (64 - 8L)
def macro(L):
    return (~0) & 0xFFFFFFFFFFFFFFFF >> (64 - 8 * L) if False else ((~0) & 0xFFFFFFFFFFFFFFFF) >> (64 - 8 * L)

# Careful with Python operator precedence: mask first, then shift.
def macro_py(L):
    return ((~0) & 0xFFFFFFFFFFFFFFFF) >> (64 - 8 * L)

print('%-4s %-24s %-24s %s' % ('L', 'macro', 'RFC (2^(8L)-1)', 'match'))
ok = True
for L in range(2, 9):
    got = macro_py(L)
    want = (1 << (8 * L)) - 1
    m = got == want
    ok = ok and m
    print('%-4d %-24d %-24d %s' % (L, got, want, m))

# L=1 would shift by 56 -> 2^56-1, but RFC requires L>=2; L=0 would shift by 64 (UB).
print()
print('all match:', ok)

# Check the doc claim and the header comment.
for fn in ('include/aead/aead_aead.h',):
    t = io.open(os.path.join(ROOT, fn), encoding='utf-8', errors='replace').read()
    i = t.find('AEAD_CCM_MAX_BYTES_FOR_L')
    print()
    print(t[max(0, i - 400):i + 200])

