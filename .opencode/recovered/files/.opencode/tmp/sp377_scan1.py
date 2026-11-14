#!/usr/bin/env python3
# SP377: audit aead_key_dbl GF(2^128) doubling against SP 800-38B.
# The algorithm: out = in << 1 (128-bit); if MSB(in) was 1, XOR 0x87 into the
# last byte. Verify the C code implements exactly that.
import io, os, re
ROOT = '/mnt/f/AEAD'
key = io.open(os.path.join(ROOT, 'src/core/aead_key.c'), encoding='utf-8', errors='replace').read()

m = re.search(r'aead_key_dbl\(uint8_t out\[16\], const uint8_t in\[16\]\)\s*\{(.*?)\n\}', key, re.S)
body = m.group(1)
print('=== aead_key_dbl implementation ===')
print('msb extraction (in[0] >> 7): %s' % ('in[0] >> 7' in body))
print('mask = 0 - msb: %s' % ('0u - msb' in body))
print('shift loop 0..14: %s' % ('i + 1u < 16u' in body))
print('left shift with carry: %s' % ('in[i] << 1' in body and 'in[i + 1u] >> 7' in body))
print('last byte no carry: %s' % ('in[15] << 1' in body))
print('conditional 0x87: %s' % ('0x87u & mask' in body))

# Python reference implementation and test vectors
def dbl(data: bytes) -> bytes:
    msb = data[0] >> 7
    out = bytearray(16)
    for i in range(15):
        out[i] = ((data[i] << 1) | (data[i + 1] >> 7)) & 0xFF
    out[15] = (data[15] << 1) & 0xFF
    if msb:
        out[15] ^= 0x87
    return bytes(out)

# SP 800-38B test: dbl(00..00) = 00..00; dbl(80..00) = 00..00^87 = 87 in last
# Actually dbl(80 00 ... 00) = (00 00 ... 00) with MSB=1 -> 00...87
vectors = [
    (bytes(16), bytes(16)),
    (bytes([0x80]) + bytes(15), bytes(15) + bytes([0x87])),
    (bytes([0xFF]) * 16, bytes([0xFF] * 15) + bytes([0x78])),
    (bytes([0x01]) + bytes(15), bytes([0x02]) + bytes(15)),
]
print()
print('=== reference vectors ===')
ok = True
for inp, want in vectors:
    got = dbl(inp)
    match = got == want
    ok = ok and match
    print('  dbl(%s) = %s  want %s  %s' % (inp.hex()[:16], got.hex()[-4:], want.hex()[-4:], 'OK' if match else 'FAIL'))
print()
print('all vectors OK: %s' % ok)

# check callers: dbl(lstar, h) then dbl(ldol, lstar) - order correct (L* = dbl(H), L$ = dbl(L*))
callers = re.findall(r'aead_key_dbl\((\w+), (\w+)\);', key)
print()
print('callers: %s' % callers)
print('L* = dbl(H): %s' % (('lstar', 'h') in callers))
print('L$ = dbl(L*): %s' % (('ldol', 'lstar') in callers))

