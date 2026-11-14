#!/usr/bin/env python3
# SP344: verify aead_ct_is_zero_u32 for the FULL 32-bit domain.
# (v-1) >> 31 for v=0 -> 0xFFFFFFFF >> 31 = 1 (correct: 0 -> 1)
# for v=1..2^31 -> (v-1) in 0..2^31-1 -> >>31 = 0 (correct: nonzero -> 0)
# for v=2^31..2^32-1 -> (v-1) in 2^31-1..2^32-2 -> >>31 = 1 (WRONG if v!=0)
def is_zero_ref(v):
    return 1 if v == 0 else 0
def is_zero_impl(v):
    return ((v - 1) & 0xFFFFFFFF) >> 31 & 1
wrong = []
for v in range(0, 0x100000000, 0x1000000):  # sample every 2^24
    if is_zero_ref(v) != is_zero_impl(v):
        wrong.append(v)
# exhaustive over 0..0xFFFF and boundaries
for v in list(range(0, 0x10000)) + [0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFE, 0xFFFFFFFF]:
    if is_zero_ref(v) != is_zero_impl(v):
        wrong.append(v)
print('mismatches: %d' % len(wrong))
if wrong:
    print('first 5: %s' % [hex(w) for w in wrong[:5]])

