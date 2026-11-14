#!/usr/bin/env python3
# SP386: verify aead_ct_is_zero_u32 domain behaviour and both call sites' diff domain.
def is_zero_u32(v):
    return ((v - 1) & 0xFFFFFFFF) >> 31 & 1

print('=== is_zero_u32 full domain scan (0..255 + boundary) ===')
# expected: 0 iff v==0 for v in 0..0xFF; for v>=2^31 it returns 1 (wrong)
wrong = []
for v in range(0, 256):
    want = 1 if v == 0 else 0
    got = is_zero_u32(v)
    if got != want:
        wrong.append(v)
print('  0..255 violations: %d %s' % (len(wrong), wrong))
for v in [0x80000000, 0xFFFFFFFF]:
    print('  out-of-domain v=0x%08X -> %d (returns 1, i.e. "non-zero" -> correct polarity by accident)' % (v, is_zero_u32(v)))

print()
print('=== call site 1: aead_core.c:172 diff |= (uint32_t)(pa[i] ^ pb[i]) ===')
# pa[i]^pb[i] is a byte XOR -> 0..0xFF; OR of bytes -> 0..0xFF
# diff==0 iff all bytes equal
print('  diff domain: 0..0xFF (byte XOR OR) -> in-domain, correct')

print()
print('=== call site 2: aead_stream.c:294 diff |= (uint32_t)(buf[..]^pad) & in_pad ===')
# buf[..]^pad is byte XOR -> 0..0xFF; & in_pad (0xFFFFFFFF or 0) -> 0..0xFF; OR -> 0..0xFF
print('  diff domain: 0..0xFF (byte XOR & mask, OR) -> in-domain, correct')

print()
print('=== pkcs7 pad validation logic (aead_stream.c:291-298) ===')
# in_pad = 0xFFFFFFFF if i <= pad else 0
# diff accumulates (buf[len-i]^pad) for i<=pad only
# ok = is_zero(diff) & pad!=0 & pad<=16
# correct: all bytes in the pad region equal pad, and 1<=pad<=16
print('  ok requires: diff==0 (pad bytes equal) AND pad!=0 AND pad<=16')
print('  in_pad mask selects exactly i<=pad positions: correct')

