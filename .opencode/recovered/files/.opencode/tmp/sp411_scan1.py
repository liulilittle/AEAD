#!/usr/bin/env python3
# SP411: compare aead_key_dbl (byte loop) vs aead_dbl_128 (64-bit) semantics.

def key_dbl(b):
    # byte loop: msb = b[0]>>7; out[i] = (b[i]<<1)|(b[i+1]>>7); out[15]=(b[15]<<1)^(0x87&mask)
    msb = (b[0] >> 7) & 1
    mask = 0 - msb
    out = bytearray(16)
    for i in range(15):
        out[i] = ((b[i] << 1) | (b[i + 1] >> 7)) & 0xFF
    out[15] = ((b[15] << 1) & 0xFF) ^ (0x87 & mask)
    return bytes(out)

def dbl_128(b):
    # 64-bit BE: hi/lo, nhi=(hi<<1)|(lo>>63), nlo=lo<<1, nlo ^= mask&0x87
    hi = int.from_bytes(b[:8], 'big')
    lo = int.from_bytes(b[8:], 'big')
    nhi = ((hi << 1) | (lo >> 63)) & 0xFFFFFFFFFFFFFFFF
    nlo = (lo << 1) & 0xFFFFFFFFFFFFFFFF
    mask = 0 - ((hi >> 63) & 1)
    nlo ^= (mask & 0x87)
    return nhi.to_bytes(8, 'big') + nlo.to_bytes(8, 'big')

vectors = [
    bytes(16),
    b'\x01' + bytes(15),
    b'\x80' + bytes(15),
    b'\xff' * 16,
    bytes(range(16)),
    b'\x00' * 15 + b'\x80',
    b'\x87' + bytes(15),
    bytes([0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef] * 2),
]
allok = True
for v in vectors:
    a = key_dbl(v)
    b = dbl_128(v)
    match = a == b
    allok = allok and match
    print('  in=%s key_dbl=%s dbl_128=%s %s' % (
        v.hex()[:16], a.hex()[:16], b.hex()[:16], 'OK' if match else 'FAIL'))
print()
print('all equivalent: %s' % allok)
print()
print('=== in-place support ===')
print('  aead_key_dbl: out[i] reads in[i+1] AFTER writing out[i] -> if out==in,')
print('    out[0] write clobbers in[0], but in[1] read happens before out[1] write,')
print('    so in==out is actually SAFE for this loop order (reads ahead of writes).')
print('  aead_dbl_128: loads hi/lo before stores -> explicitly in-place safe.')

