#!/usr/bin/env python3
# SP388b: corrected vectors (pad byte must be buf[len-1]).
def stream_pad_ok(buf, length):
    pad = buf[15]
    diff = 0
    for i in range(1, 17):
        in_pad = 0xFFFFFFFF if i <= pad else 0
        diff |= (buf[length - i] ^ pad) & in_pad
    ok = (1 if diff == 0 else 0) & (1 if pad != 0 else 0) & (1 if pad <= 16 else 0)
    return ok, pad

def unpad(buf, length):
    if length == 0:
        return None
    if length < 16:
        block = bytearray(16)
        block[16 - length:] = buf
        ok, pad = stream_pad_ok(block, 16)
        if ok == 0 or pad > length:
            return None
        return length - pad
    ok, pad = stream_pad_ok(buf, length)
    if ok == 0:
        return None
    return length - pad

cases = [
    (b'\x01', 1, 0),
    (b'\x02\x02', 2, 0),
    (b'\x03\x03\x03', 3, 0),
    (b'\x01' * 15 + b'\x01', 16, 15),   # pad=1, 15 data bytes
    (b'\x10' * 16, 16, 0),              # pad=16
    (b'\x00', 1, None),                 # pad=0 reject
    (b'\x02\x03', 2, None),             # mismatch reject
    (b'\x05\x05\x05', 3, None),         # pad=5>3 reject
    (b'\x00' * 15 + b'\x01', 16, 15),   # 15 zero data + pad=1
]
allok = True
for buf, ln, want in cases:
    got = unpad(buf, ln)
    match = got == want
    allok = allok and match
    print('  len=%2d pad=0x%02X -> %s want %s %s' % (ln, buf[-1], got, want, 'OK' if match else 'FAIL'))
print()
print('all OK: %s' % allok)

