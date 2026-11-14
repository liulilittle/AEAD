#!/usr/bin/env python3
# SP385: model aead_ct_memcmp and check the diff==0 boundary.
def ct_is_zero_u32(v):
    # (v - 1) >> 31 for v in 0..0xFF: 0 when v==0, 1 otherwise
    return ((v - 1) & 0xFFFFFFFF) >> 31

def ct_memcmp(a, b):
    if len(a) == 0:
        return 0
    if a is None or b is None:
        return 1
    diff = 0
    for x, y in zip(a, b):
        diff |= x ^ y
    return 1 - ct_is_zero_u32(diff)

print('=== diff boundary ===')
for diff in [0, 1, 2, 0x7F, 0x80, 0xFF]:
    print('  diff=0x%02X -> is_zero=%d -> return=%d' % (diff, ct_is_zero_u32(diff), 1 - ct_is_zero_u32(diff)))

print()
print('=== vectors ===')
tests = [
    (b'', b'', 0),
    (b'\x00', b'\x00', 0),
    (b'\x00', b'\x01', 1),
    (b'\x01\x02', b'\x01\x02', 0),
    (b'\x01\x02', b'\x01\x03', 1),
    (b'\xff' * 16, b'\xff' * 16, 0),
    (b'\xff' * 16, b'\x00' * 16, 1),
]
ok = True
for a, b, want in tests:
    got = ct_memcmp(a, b)
    match = got == want
    ok = ok and match
    print('  ct_memcmp(%s, %s) = %d want %d %s' % (a.hex()[:8], b.hex()[:8], got, want, 'OK' if match else 'FAIL'))
print()
print('all OK: %s' % ok)

print()
print('=== loop timing property ===')
print('loop runs len iterations unconditionally (no early break): yes')
print('diff accumulates with |= (no branch on value): yes')

