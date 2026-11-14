#!/usr/bin/env python3
# Python Keccak-f[1600] reference for comparison

def rotl64(x, n):
    n &= 63
    return ((x << n) | (x >> (64 - n))) & 0xFFFFFFFFFFFFFFFF

RC = [
    0x0000000000000001, 0x0000000000008082, 0x800000000000808A, 0x8000000080008000,
    0x000000000000808B, 0x0000000080000001, 0x8000000080008081, 0x8000000000008009,
    0x000000000000008A, 0x0000000000000088, 0x0000000080008009, 0x000000008000000A,
    0x000000008000808B, 0x000000000000008B, 0x0000000000008089, 0x0000000000008003,
    0x0000000080003003, 0x0000000000008002, 0x000000000000008A, 0x0000000080008009,
    0x000000008000808A, 0x0000000080008002, 0x000000000000008A, 0x000000008000000A,
    0x000000008000808A, 0x000000008000000A,
]

def keccak_f1600(st):
    st = list(st)
    for round in range(24):
        # Theta
        c = [st[i] ^ st[i+5] ^ st[i+10] ^ st[i+15] ^ st[i+20] for i in range(5)]
        d = [c[(i-1)%5] ^ rotl64(c[(i+1)%5], 1) for i in range(5)]
        for i in range(5):
            for j in range(5):
                st[i+5*j] ^= d[i]
        # Rho + Pi
        x, y = 1, 0
        current = st[x + 5*y]
        for t in range(24):
            x_new = y
            y_new = (2*x + 3*y) % 5
            x, y = x_new, y_new
            current, st[x + 5*y] = st[x + 5*y], rotl64(current, (t+1)*(t+2)//2)
        # Chi
        for j in range(5):
            row = [st[i + 5*j] for i in range(5)]
            for i in range(5):
                st[i + 5*j] = row[i] ^ ((~row[(i+1)%5]) & row[(i+2)%5])
        # Iota
        st[0] ^= RC[round]
    return st

# Test: absorb "abc" (3 bytes) + 0x06 + pad with 0x80 at byte 135
st = [0]*25
rate = bytearray(136)
rate[0] = ord('a'); rate[1] = ord('b'); rate[2] = ord('c')
rate[3] = 0x06
rate[135] = 0x80

for i in range(17):
    lane = int.from_bytes(rate[8*i:8*i+8], 'little')
    st[i] ^= lane

st = keccak_f1600(st)

# Squeeze first 32 bytes (lanes 0-3, LE)
digest = b''
for i in range(4):
    digest += st[i].to_bytes(8, 'little')[:4]  # Hmm, SHA3 squeezes full lanes? Let me think...

print("Lane 0:", hex(st[0]))
print("Lane 1:", hex(st[1]))
print("Lane 2:", hex(st[2]))
print("Lane 3:", hex(st[3]))

# SHA3 squeezes rate bytes in order: lane 0 bytes 0-7, lane 1 bytes 0-7, etc.
digest = b''
for i in range(4):
    digest += st[i].to_bytes(8, 'little')
print("First 32 bytes:", digest.hex())
print("Expected:        3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532")

