#!/usr/bin/env python3
# SP311: prove >>30 is EQUIVALENT to >>31 for diff in 0..0xFF (the actual
# input domain of aead_ct_is_zero_u32 from aead_ct_memcmp).
def f31(v):
    return (((v - 1) & 0xFFFFFFFF) >> 31) & 1

def f30(v):
    return (((v - 1) & 0xFFFFFFFF) >> 30) & 1

bad = [v for v in range(0x100) if f31(v) != f30(v)]
print('v in 0..0xFF where >>30 != >>31: %d' % len(bad))
if bad:
    print('  first few: %s' % bad[:10])
# also check the boundary: v-1 = 2^30
v = (1 << 30) + 1
print('v-1 = 2^30 (v=%d): >>31 & 1 = %d, >>30 & 1 = %d' % (v, f31(v), f30(v)))

