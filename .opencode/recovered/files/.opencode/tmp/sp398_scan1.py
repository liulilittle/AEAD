#!/usr/bin/env python3
# SP398: compare aead_ranges_overlap vs aead_partial_overlap semantics.

def ranges_overlap(p, length, q, length2):
    if p is None or q is None or length == 0 or length2 == 0:
        return 0
    if p <= q:
        return 1 if (q - p) < length else 0
    return 1 if (p - q) < length2 else 0

def partial_overlap(p, length, q, length2):
    if p is None or q is None or length == 0 or length2 == 0:
        return 0
    if p == q:
        return 0
    if p < q:
        return 1 if (q - p) < length else 0
    return 1 if (p - q) < length2 else 0

print('=== key difference: exact equality a==b ===')
for L in [1, 8, 16, 32]:
    r = ranges_overlap(0, L, 0, L)
    po = partial_overlap(0, L, 0, L)
    print('  p==q=0 len=%2d: ranges_overlap=%d partial_overlap=%d' % (L, r, po))

print()
print('=== all other cases identical? (exhaustive 5x4x5x4) ===')
bad = 0
for O in [0, 8, 16, 24, 32]:
    for L in [1, 8, 16, 32]:
        for I in [0, 8, 16, 24, 32]:
            for L2 in [1, 8, 16, 32]:
                r = ranges_overlap(O, L, I, L2)
                po = partial_overlap(O, L, I, L2)
                if r != po:
                    # only allowed difference is O==I (exact equality)
                    if O != I:
                        bad += 1
                        print('  UNEXPECTED DIFF O=%d L=%d I=%d L2=%d ranges=%d partial=%d' % (O, L, I, L2, r, po))
print('  unexpected diffs (non-equality): %d' % bad)

print()
print('=== usage semantics ===')
print('  ranges_overlap: a==b counts as overlap -> used where in-place is NOT allowed')
print('  partial_overlap: a==b is legal in-place -> used where in-place IS allowed')

