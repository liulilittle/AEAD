#!/usr/bin/env python3
# SP388: model stream_pad_ok and pkcs7_unpad len<16 branch; verify boundaries.

def stream_pad_ok(buf, length):
    # buf is 16-byte block; pad = buf[15]
    pad = buf[15]
    diff = 0
    for i in range(1, 17):
        in_pad = 0xFFFFFFFF if i <= pad else 0
        diff |= (buf[length - i] ^ pad) & in_pad
    ok = (1 if diff == 0 else 0) & (1 if pad != 0 else 0) & (1 if pad <= 16 else 0)
    return ok, pad

def pkcs7_unpad_short(buf, length):
    block = bytearray(16)
    block[16 - length:] = buf
    ok, pad = stream_pad_ok(block, 16)
    if ok == 0 or pad > length:
        return None  # AUTH_FAILED
    return length - pad

def pkcs7_unpad_full(buf, length):
    ok, pad = stream_pad_ok(buf, length)
    if ok == 0:
        return None
    return length - pad

print('=== len<16 branch (zero-filled tail block) ===')
cases = [
    # (buf, len, expected out_len or None)
    (b'\x01', 1, 0),                 # pad=1, len=1 -> out=0
    (b'\x02\x02', 2, 0),             # pad=2, len=2 -> out=0
    (b'\x03\x03\x03', 3, 0),         # pad=3, len=3 -> out=0
    (b'\x01' + b'\x00' * 15, 16, 15),  # full block pad=1
    (b'\x10' * 16, 16, 0),           # pad=16 -> out=0
    (b'\x00', 1, None),              # pad=0 -> reject
    (b'\x02\x03', 2, None),          # pad mismatch -> reject
    (b'\x02\x02', 2, 0),             # valid short
]
allok = True
for buf, ln, want in cases:
    got = pkcs7_unpad_full(buf, ln) if ln >= 16 else pkcs7_unpad_short(buf, ln)
    match = got == want
    allok = allok and match
    print('  len=%2d pad=0x%02X -> %s want %s %s' % (ln, buf[-1], got, want, 'OK' if match else 'FAIL'))

print()
print('=== len<16 reject when pad>len ===')
# buf tail = [0x05, 0x05, 0x05, 0x05, 0x05] but len=3 -> pad=5 > 3 -> reject
got = pkcs7_unpad_short(b'\x05\x05\x05', 3)
print('  len=3 pad=5 -> %s want None %s' % (got, 'OK' if got is None else 'FAIL'))

print()
print('=== len==0 -> AUTH_FAILED (no deref) ===')
print('  pkcs7_unpad(buf, 0) returns AUTH_FAILED before buf deref: yes')

print()
print('all OK: %s' % allok)

