#!/usr/bin/env python3
# SP337: is >>30 vs >>31 distinguishable for diff > 0xFF?
# Simulate aead_ct_is_zero_u32's (diff-1) >> 31 vs >> 30 for diff in 0..0xFFFFFFFF
def is_zero_31(diff):
    return 1 if ((diff - 1) >> 31) & 1 else 0
def is_zero_30(diff):
    return 1 if ((diff - 1) >> 30) & 1 else 0
diffs = []
for d in range(0, 0x1000000, 1):
    if is_zero_31(d) != is_zero_30(d):
        diffs.append(d)
        if len(diffs) >= 5:
            break
print('first 5 diffs where >>31 != >>30: %s' % [hex(d) for d in diffs])
# but diff is a byte-wise OR of XORs, so max diff = 0xFF (single byte) OR 0xFF (multi-byte)
# Actually: diff |= (a[i]^b[i]) -- each term is 0..0xFF, OR of multiple terms can exceed 0xFF
print()
print('OR of two byte terms can exceed 0xFF:')
for x in range(0, 256, 17):
    for y in range(0, 256, 17):
        d = x | y
        if d > 0xFF:
            print('  0x%02X | 0x%02X = 0x%02X' % (x, y, d))
            break
    else:
        continue
    break

