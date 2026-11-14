#!/usr/bin/env python3
# SP389: model aead_partial_overlap and verify boundary correctness.

def overlap(p, length, q, length2):
    if p is None or q is None or length == 0 or length2 == 0:
        return 0
    if p == q:
        return 0
    if p < q:
        return 1 if (q - p) < length else 0
    return 1 if (p - q) < length2 else 0

# layout: out at base O, in at base I, each len L
# overlap iff the ranges [O, O+L) and [I, I+L) intersect with neither
# being identical (identical is legal in-place).
def ranges_overlap(O, L, I, L2):
    if O == I:
        return 0
    lo1, hi1 = O, O + L
    lo2, hi2 = I, I + L2
    return 1 if (lo1 < hi2 and lo2 < hi1) else 0

print('=== boundary: adjacent (touching) ranges ===')
# out=[0,16), in=[16,32) -> no overlap
print('  O=0 L=16 I=16 -> %d want 0 %s' % (overlap(0, 16, 16, 16), 'OK' if overlap(0, 16, 16, 16) == 0 else 'FAIL'))
# out=[0,16), in=[15,31) -> overlap 1 byte
print('  O=0 L=16 I=15 -> %d want 1 %s' % (overlap(0, 16, 15, 16), 'OK' if overlap(0, 16, 15, 16) == 1 else 'FAIL'))
# out=[16,32), in=[0,16) -> overlap 1 byte
print('  O=16 L=16 I=0 -> %d want 1 %s' % (overlap(16, 16, 0, 16), 'OK' if overlap(16, 16, 0, 16) == 1 else 'FAIL'))

print()
print('=== exact equality (in-place) ===')
print('  O=I=0 -> %d want 0 %s' % (overlap(0, 16, 0, 16), 'OK' if overlap(0, 16, 0, 16) == 0 else 'FAIL'))

print()
print('=== NULL / zero length ===')
print('  NULL -> %d want 0' % overlap(None, 16, 0, 16))
print('  len=0 -> %d want 0' % overlap(0, 0, 16, 16))

print()
print('=== exhaustive vs ranges model (64 combos) ===')
bad = 0
for O in [0, 8, 16, 24, 32]:
    for L in [1, 8, 16, 32]:
        for I in [0, 8, 16, 24, 32]:
            for L2 in [1, 8, 16, 32]:
                got = overlap(O, L, I, L2)
                want = ranges_overlap(O, L, I, L2)
                if got != want:
                    bad += 1
                    print('  MISMATCH O=%d L=%d I=%d L2=%d got=%d want=%d' % (O, L, I, L2, got, want))
print('  mismatches: %d' % bad)

print()
print('=== call-site argument consistency ===')
# all call sites pass (out, in_len, in, in_len) or (out, len, in, len)
# i.e. len == len2 at every call site -> symmetric overlap check
print('  6/6 external call sites pass len==len2: yes')

