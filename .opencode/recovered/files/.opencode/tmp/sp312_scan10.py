#!/usr/bin/env python3
# SP312: trace stream_pad_ok's diff for various pad values.
def stream_pad_ok_diff(buf, length, pad):
    diff = 0
    for i in range(1, 17):
        in_pad = 0xFFFFFFFF if i <= pad else 0
        diff |= (buf[length - i] ^ pad) & in_pad
    return diff

# pad = 0x40, buf[15] = 0x40, buf[14] = 0x00 -> which i contributes?
buf = [0x40] * 16
buf[15] = 0x40
buf[14] = 0x00
pad = 0x40
print('pad=0x40, buf[14]=0x00:')
for i in range(1, 17):
    in_pad = 0xFFFFFFFF if i <= pad else 0
    v = (buf[16 - i] ^ pad) & in_pad
    if v:
        print('  i=%d: buf[%d]=0x%02x ^ 0x%02x = 0x%02x, & in_pad=0x%08x -> 0x%08x'
              % (i, 16 - i, buf[16 - i], pad, buf[16 - i] ^ pad, in_pad, v))
print('  diff = 0x%08x' % stream_pad_ok_diff(buf, 16, pad))
print()
# What pad value makes diff = 2^30?  Need (buf[i]^pad) & in_pad = 2^30.
# 2^30 = 0x40000000.  With a single byte XOR, the value is <= 0xFF, so
# diff can only be <= 0xFF.  To get 2^30, MULTIPLE bytes must OR together:
# byte 3 (bits 24..31) = 0x40 -> 0x40000000.
# So pad = 0x40 and buf[12] = 0x00 (byte 3 from the end) gives 0x40000000.
buf2 = [0x40] * 16
buf2[12] = 0x00   # byte 3 from the end
print('pad=0x40, buf[12]=0x00 (byte 3):')
print('  diff = 0x%08x' % stream_pad_ok_diff(buf2, 16, pad))

