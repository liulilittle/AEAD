#!/usr/bin/env python3
# SP347: analyze aead_pkcs7_unpad len<16 path for underflow / oracle risks.
# Case: len in 1..15, block = 16 bytes (zeros then buf).
# stream_pad_ok reads buf[len-1] as pad, checks last `pad` bytes equal pad.
# If ok and pad <= len: out_len = len - pad (>= 0, no underflow).
# If pad > len: rejected.
# Question: can pad <= len but the padding still be invalid (oracle)?
# The zero-fill means bytes before buf are 0. If pad <= len, the last pad bytes
# are all within buf (since 16 - len >= 1 zeros are at the front, and the last
# `pad` bytes are buf[len-pad..len-1]). So the check is over real data. OK.
def analyze(length, last_byte):
    block = [0] * 16
    # fill block[16-len:] with buf (simulate buf = [0]*len with last=last_byte)
    block[16 - length] = 0  # first buf byte
    for i in range(16 - length, 16):
        block[i] = 0
    block[15] = last_byte
    pad = block[15]
    # stream_pad_ok: for i in 1..16: in_pad = 0xFFFFFFFF if i <= pad else 0
    # diff |= (block[16-i] ^ pad) & in_pad
    diff = 0
    for i in range(1, 17):
        in_pad = 0xFFFFFFFF if i <= pad else 0
        diff |= (block[16 - i] ^ pad) & in_pad
    ok = 1 if diff == 0 else 0
    ok &= (pad != 0)
    ok &= (pad <= 16)
    if ok == 0 or pad > length:
        return 'REJECT'
    out_len = length - pad
    return 'ACCEPT out_len=%d' % out_len
print('=== len=8, various last byte ===')
for lb in [1, 2, 4, 8, 9, 16, 0]:
    print('  last=%2d -> %s' % (lb, analyze(8, lb)))
print()
print('=== len=1..15, last=1 (minimum valid pad) ===')
for L in range(1, 16):
    print('  len=%2d last=1 -> %s' % (L, analyze(L, 1)))

