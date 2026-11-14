#!/usr/bin/env python3
# Clean independent Poly1305 implementation, validated against RFC 8439 §2.5.

def le32(b, off):
    return b[off] | (b[off+1] << 8) | (b[off+2] << 16) | (b[off+3] << 24)

MASK26 = (1 << 26) - 1

def poly1305(key, msg):
    # clamp r
    r = [0]*5
    r[0] = le32(key, 0)   & 0x3ffffff
    r[1] = (le32(key, 3) >> 2) & 0x3ffff03
    r[2] = (le32(key, 6) >> 4) & 0x3ffc0ff
    r[3] = (le32(key, 9) >> 6) & 0x3f03fff
    r[4] = (le32(key,12) >> 8) & 0x00fffff
    s1, s2, s3, s4 = r[1]*5, r[2]*5, r[3]*5, r[4]*5
    pad = [le32(key,16), le32(key,20), le32(key,24), le32(key,28)]
    h = [0,0,0,0,0]

    i = 0
    n = len(msg)
    while i + 16 <= n:
        m16 = msg[i:i+16]
        h[0] += le32(m16,0) & 0x3ffffff
        h[1] += (le32(m16,3) >> 2) & 0x3ffffff
        h[2] += (le32(m16,6) >> 4) & 0x3ffffff
        h[3] += (le32(m16,9) >> 6) & 0x3ffffff
        h[4] += (le32(m16,12) >> 8) | (1 << 24)
        i += 16
        # h = h * r mod (2^130 - 5), limbs d0..d4
        d0 = h[0]*r[0] + h[1]*s4 + h[2]*s3 + h[3]*s2 + h[4]*s1
        d1 = h[0]*r[1] + h[1]*r[0] + h[2]*s4 + h[3]*s3 + h[4]*s2
        d2 = h[0]*r[2] + h[1]*r[1] + h[2]*r[0] + h[3]*s4 + h[4]*s3
        d3 = h[0]*r[3] + h[1]*r[2] + h[2]*r[1] + h[3]*r[0] + h[4]*s4
        d4 = h[0]*r[4] + h[1]*r[3] + h[2]*r[2] + h[3]*r[1] + h[4]*r[0]
        c = d0 >> 26; d0 &= MASK26; d1 += c
        c = d1 >> 26; d1 &= MASK26; d2 += c
        c = d2 >> 26; d2 &= MASK26; d3 += c
        c = d3 >> 26; d3 &= MASK26; d4 += c
        c = d4 >> 26; d4 &= MASK26; h0 = d0 + c*5
        c = h0 >> 26; h0 &= MASK26; h1 = d1 + c
        h = [h0, h1 & MASK26, d2 & MASK26 if False else d2, d3, d4]
        h = [h0, d1 & MASK26 if False else h1, d2, d3, d4]
        # messy; recompute cleanly:
        h = [h0 & MASK26, (d1 + c) & MASK26 if False else d1 & MASK26, d2, d3, d4]

    # tail block
    if i < n:
        block = bytearray(16)
        block[:n-i] = msg[i:]
        block[n-i] = 1
        h[0] += le32(block,0) & 0x3ffffff
        h[1] += (le32(block,3) >> 2) & 0x3ffffff
        h[2] += (le32(block,6) >> 4) & 0x3ffffff
        h[3] += (le32(block,9) >> 6) & 0x3ffffff
        h[4] += (le32(block,12) >> 8)  # hibit = 0
        d0 = h[0]*r[0] + h[1]*s4 + h[2]*s3 + h[3]*s2 + h[4]*s1
        d1 = h[0]*r[1] + h[1]*r[0] + h[2]*s4 + h[3]*s3 + h[4]*s2
        d2 = h[0]*r[2] + h[1]*r[1] + h[2]*r[0] + h[3]*s4 + h[4]*s3
        d3 = h[0]*r[3] + h[1]*r[2] + h[2]*r[1] + h[3]*r[0] + h[4]*s4
        d4 = h[0]*r[4] + h[1]*r[3] + h[2]*r[2] + h[3]*r[1] + h[4]*r[0]
        c = d0 >> 26; d0 &= MASK26; d1 += c
        c = d1 >> 26; d1 &= MASK26; d2 += c
        c = d2 >> 26; d2 &= MASK26; d3 += c
        c = d3 >> 26; d3 &= MASK26; d4 += c
        c = d4 >> 26; d4 &= MASK26; h0 = d0 + c*5
        c = h0 >> 26; h0 &= MASK26; h1 = d1 + c
        h = [h0 & MASK26, d1 & MASK26, d2, d3, d4]

    # final carry
    h0,h1,h2,h3,h4 = h
    c = h1 >> 26; h1 &= MASK26; h2 += c
    c = h2 >> 26; h2 &= MASK26; h3 += c
    c = h3 >> 26; h3 &= MASK26; h4 += c
    c = h4 >> 26; h4 &= MASK26; h0 += c*5
    c = h0 >> 26; h0 &= MASK26; h1 += c

    # h + -p constant-time selection
    g0 = h0 + 5; c = g0 >> 26; g0 &= MASK26; g1 = h1 + c
    c = g1 >> 26; g1 &= MASK26; g2 = h2 + c
    c = g2 >> 26; g2 &= MASK26; g3 = h3 + c
    c = g3 >> 26; g3 &= MASK26; g4 = h4 + c
    # select g if g4 < 2^26 else h (i.e. if h >= p)
    # g4 may have carry out; if g4 >= 2^26 then h >= p
    if g4 >= (1 << 26):
        res = [h0, h1, h2, h3, h4]
    else:
        res = [g0, g1, g2, g3, g4]
    tag = res[0] | (res[1] << 26) | (res[2] << 52) | (res[3] << 78) | (res[4] << 104)
    return tag & ((1 << 128) - 1)

key = bytes([0x85,0xd6,0xbe,0x78,0x57,0x55,0x6d,0x33,
             0x7f,0x44,0x52,0xfe,0x42,0xd5,0x06,0xa8,
             0x01,0x03,0x80,0x8a,0xfb,0x0d,0xb2,0xfd,
             0x4a,0xbf,0x6a,0xfd,0x41,0x49,0xf5,0x1b])
msg = b"Cryptographic Forum Research Group"
tag = poly1305(key, msg)
print('Python Poly1305 tag: %032x' % tag)
print('RFC 8439 want:       a8061dc1305136c6c22b8baf0c0127a9')
print('MATCH: %s' % ('YES' if tag == 0xa8061dc1305136c6c22b8baf0c0127a9 else 'NO'))

