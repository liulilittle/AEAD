#!/usr/bin/env python3
# SP348: correct simulation -- stream_pad_ok indexes buf[len - i].
def stream_pad_ok(buf):
    length = len(buf)
    pad = buf[length - 1]
    diff = 0
    for i in range(1, 17):
        in_pad = 0xFFFFFFFF if i <= pad else 0
        diff |= (buf[length - i] ^ pad) & in_pad
    ok = 1 if diff == 0 else 0
    ok &= (pad != 0)
    ok &= (pad <= 16)
    return ok, pad
def unpad(block):
    length = len(block)
    if length == 0:
        return 'REJECT'
    if length < 16:
        b = [0] * 16
        b[16 - length:] = block
        ok, pad = stream_pad_ok(b)
        if ok == 0 or pad > length:
            return 'REJECT'
        return 'ACCEPT out_len=%d' % (length - pad)
    ok, pad = stream_pad_ok(block)
    if ok == 0:
        return 'REJECT'
    return 'ACCEPT out_len=%d' % (length - pad)
print('=== len=16, valid pads ===')
for pad in [1, 2, 8, 16]:
    blk = [0] * 16
    for i in range(16 - pad, 16):
        blk[i] = pad
    print('  pad=%2d -> %s' % (pad, unpad(blk)))
print()
print('=== len=16, invalid pads ===')
for pad in [0, 17, 3]:
    blk = [0] * 16
    blk[15] = pad if pad <= 255 else 0
    if pad <= 16:
        for i in range(16 - pad, 16):
            blk[i] = pad
        blk[15] = 0
    print('  pad=%2d (broken) -> %s' % (pad, unpad(blk)))
print()
print('=== len=32, valid pad=4 ===')
blk = [0x41] * 28 + [4, 4, 4, 4]
print('  -> %s (expect ACCEPT out_len=28)' % unpad(blk))
print('=== len=32, pad=4 broken (byte 27=5) ===')
blk2 = [0x41] * 27 + [5, 4, 4, 4]
print('  -> %s (expect REJECT)' % unpad(blk2))
print('=== len=17, pad=1 ===')
blk3 = [0x41] * 16 + [1]
print('  -> %s (expect ACCEPT out_len=16)' % unpad(blk3))
print('=== len=32, pad=16 ===')
blk4 = [0x41] * 16 + [16] * 16
print('  -> %s (expect ACCEPT out_len=16)' % unpad(blk4))

