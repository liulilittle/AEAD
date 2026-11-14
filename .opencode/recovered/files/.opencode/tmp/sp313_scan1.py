#!/usr/bin/env python3
# SP313: find a non-equivalent mutation of aead_ct_is_zero_u32 that is
# observable on the ACTUAL input domain (diff in 0..0xFF).
# The function: f(v) = ((v-1) >> 31) & 1 for v in 0..0xFF.
# For v=0: (0-1)>>31 = 1 -> 1.  For v=1: 0.  For v=2..0xFF: 0.
# A mutation that flips v=0 (e.g. >> 30 instead of >> 31 gives 3&1=1, same;
# & 2u gives 0 -> differs!) or adds an offset.
def f(v):
    return (((v - 1) & 0xFFFFFFFF) >> 31) & 1

def g_and2(v):
    return (((v - 1) & 0xFFFFFFFF) >> 31) & 2

def g_or1(v):
    return ((((v - 1) & 0xFFFFFFFF) >> 31) & 1) | 2

def g_not(v):
    return 1 - ((((v - 1) & 0xFFFFFFFF) >> 31) & 1)

for v in [0, 1, 2, 0x80, 0xFF]:
    print('v=0x%02x: f=%d  &2u=%d  |2=%d  not=%d' % (v, f(v), g_and2(v), g_or1(v), g_not(v)))
print()
print('The caller uses 1u - f(v):')
for v in [0, 1, 2, 0xFF]:
    print('  v=0x%02x: 1-f=%d  1-&2u=%d  1-|2=%d  1-not=%d'
          % (v, 1 - f(v), 1 - g_and2(v), 1 - g_or1(v), 1 - g_not(v)))

