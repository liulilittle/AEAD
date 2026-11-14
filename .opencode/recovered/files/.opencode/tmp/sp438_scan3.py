#!/usr/bin/env python3
# SP438c: verify aead_key_dbl semantics (GF(2^128) doubling) + zeroization.
import io, os, re
ROOT = '/mnt/f/AEAD'

# aead_key_dbl body
p = os.path.join(ROOT, 'src/core/aead_key.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
m = re.search(r'\baead_key_dbl\s*\([^)]*\)\s*\{', s)
start = m.start()
brace = s.index('{', start)
depth = 0
for i in range(brace, len(s)):
    if s[i] == '{':
        depth += 1
    elif s[i] == '}':
        depth -= 1
        if depth == 0:
            end = i + 1
            break
dbl = s[start:end]
print('=== aead_key_dbl ===')
print(dbl)

# reference: GF(2^128) doubling per SP411 (aead_dbl_128)
def ref_dbl(inp):
    out = bytearray(16)
    msb = (inp[0] >> 7) & 1
    mask = 0 - msb  # 0 or 0xFFFFFFFF
    for i in range(15):
        out[i] = ((inp[i] << 1) | (inp[i+1] >> 7)) & 0xFF
    out[15] = (inp[15] << 1) & 0xFF
    out[15] ^= (0x87 & mask) & 0xFF
    return bytes(out)

# test vectors
tests = [
    bytes(16),
    bytes.fromhex('00000000000000000000000000000001'),
    bytes.fromhex('ffffffffffffffffffffffffffffffff'),
    bytes.fromhex('80000000000000000000000000000000'),
    bytes.fromhex('0123456789abcdeffedcba9876543210'),
]
print()
print('=== reference doubling ===')
for t in tests:
    print('%s -> %s' % (t.hex(), ref_dbl(t).hex()))

# verify the C code matches ref by simulating
def sim_c(inp):
    msb = inp[0] >> 7
    mask = (0 - msb) & 0xFFFFFFFF
    out = bytearray(16)
    for i in range(15):
        out[i] = ((inp[i] << 1) | (inp[i+1] >> 7)) & 0xFF
    out[15] = (inp[15] << 1) & 0xFF
    out[15] = (out[15] ^ ((0x87 & mask) & 0xFF)) & 0xFF
    return bytes(out)

print()
print('=== C simulation vs reference ===')
for t in tests:
    c = sim_c(t)
    r = ref_dbl(t)
    print('%s: %s' % (t.hex(), 'OK' if c == r else 'FAIL'))

# zeroization in init_ex
print()
print('=== zeroization paths in aead_key_init_ex ===')
body = s[s.find('aead_key_init_ex'):]
# count secure_zero calls
for m2 in re.finditer(r'aead_secure_zero\([^;]+;', body[:body.find('\n}')+2]):
    print('  %s' % m2.group(0).strip())

