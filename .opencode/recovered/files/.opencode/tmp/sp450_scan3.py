#!/usr/bin/env python3
# SP450c: independent AES-128 reference matching the soft implementation structure.
# Verifies: (a) FIPS-197 KAT encrypt; (b) encrypt->decrypt round-trip == plaintext.
# Mirrors aes_soft.c: SubBytes=inv-affine(sbox via GF inverse), ShiftRows, MixColumns, AddRoundKey,
# key schedule with rcon, sub-word rotation, sbox, and (for 256-bit) extra sub-word sbox.
# We only test AES-128 here (nk=4).

def rotl8(b, n):
    n &= 7
    return ((b << n) | (b >> (8 - n))) & 0xFF

# GF(2^8) xtime
def xtime(a):
    return (((a << 1) ^ 0x1b) & 0xFF) if (a & 0x80) else (a << 1)

# GF inverse via extended euclid / log tables (build log/antilog with generator 3)
# Build log table
log = [0] * 256
exp = [0] * 512
x = 1
for i in range(255):
    exp[i] = x
    log[x] = i
    x <<= 1
    if x & 0x100:
        x ^= 0x11b
for i in range(255, 512):
    exp[i] = exp[i - 255]

def gf_mul(a, b):
    if a == 0 or b == 0:
        return 0
    return exp[(log[a] + log[b]) % 255]

def gf_inv(a):
    if a == 0:
        return 0
    return exp[255 - log[a]]

def sbox(b):
    inv = gf_inv(b)
    return (inv ^ rotl8(inv, 1) ^ rotl8(inv, 2) ^ rotl8(inv, 3) ^ rotl8(inv, 4) ^ 0x63) & 0xFF

def inv_sbox(b):
    # affine inverse: first undo affine, then GF inverse
    # affine: b' = M*b + c; invert by applying inverse affine then gf_inv
    # We'll compute the inverse sbox by building it from sbox.
    pass

# Build full sbox and inverse sbox tables
SBOX = [sbox(i) for i in range(256)]
INV_SBOX = [0] * 256
for i in range(256):
    INV_SBOX[SBOX[i]] = i

rcon = [0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36]

def sub_bytes(state):
    return [SBOX[b] for b in state]

def inv_sub_bytes(state):
    return [INV_SBOX[b] for b in state]

def shift_rows(state):
    # state is 16 bytes column-major: state[col*4 + row]
    t = state[1]; state[1] = state[5]; state[5] = state[9]; state[9] = state[13]; state[13] = t
    t = state[2]; state[2] = state[10]; state[10] = t
    t = state[6]; state[6] = state[14]; state[14] = t
    t = state[15]; state[15] = state[11]; state[11] = state[7]; state[7] = state[3]; state[3] = t
    return state

def inv_shift_rows(state):
    t = state[13]; state[13] = state[9]; state[9] = state[5]; state[5] = state[1]; state[1] = t
    t = state[2]; state[2] = state[10]; state[10] = t
    t = state[6]; state[6] = state[14]; state[14] = t
    t = state[3]; state[3] = state[7]; state[7] = state[11]; state[11] = state[15]; state[15] = t
    return state

def mix_columns(state):
    for c in range(4):
        col = state[4*c:4*c+4]
        a0, a1, a2, a3 = col
        allx = a0 ^ a1 ^ a2 ^ a3
        state[4*c+0] = a0 ^ allx ^ xtime(a0 ^ a1)
        state[4*c+1] = a1 ^ allx ^ xtime(a1 ^ a2)
        state[4*c+2] = a2 ^ allx ^ xtime(a2 ^ a3)
        state[4*c+3] = a3 ^ allx ^ xtime(a3 ^ a0)
    return state

def inv_mix_columns(state):
    for c in range(4):
        col = state[4*c:4*c+4]
        a0, a1, a2, a3 = col
        def mul14(x): return gf_mul(x, 14)
        def mul11(x): return gf_mul(x, 11)
        def mul13(x): return gf_mul(x, 13)
        def mul9(x):  return gf_mul(x, 9)
        state[4*c+0] = mul14(a0) ^ mul11(a1) ^ mul13(a2) ^ mul9(a3)
        state[4*c+1] = mul9(a0)  ^ mul14(a1) ^ mul11(a2) ^ mul13(a3)
        state[4*c+2] = mul13(a0) ^ mul9(a1)  ^ mul14(a2) ^ mul11(a3)
        state[4*c+3] = mul11(a0) ^ mul13(a1) ^ mul9(a2)  ^ mul14(a3)
    return state

def add_round_key(state, rk, offset):
    return [state[i] ^ rk[offset + i] for i in range(16)]

def expand_key(key, key_len):
    nk = key_len // 4
    nr = nk + 6
    total = 4 * (nr + 1)
    rk = list(key)
    for i in range(nk, total):
        t = [rk[(i-1)*4+j] for j in range(4)]
        if i % nk == 0:
            first = t[0]
            t = [SBOX[t[1]], SBOX[t[2]], SBOX[t[3]], SBOX[first]]
            t[0] ^= rcon[i // nk]
        elif nk > 6 and (i % nk) == 4:
            t = [SBOX[b] for b in t]
        for j in range(4):
            rk.append(rk[(i-nk)*4+j] ^ t[j])
    return rk, nr

def encrypt_block(inb, rk, rounds):
    s = list(inb)
    s = add_round_key(s, rk, 0)
    for r in range(1, rounds):
        s = sub_bytes(s)
        s = shift_rows(s)
        s = mix_columns(s)
        s = add_round_key(s, rk, 16*r)
    s = sub_bytes(s)
    s = shift_rows(s)
    s = add_round_key(s, rk, 16*rounds)
    return s

def decrypt_block(inb, rk, rounds):
    s = list(inb)
    s = add_round_key(s, rk, 16*rounds)
    for r in range(rounds, 1, -1):
        s = inv_shift_rows(s)
        s = inv_sub_bytes(s)
        s = add_round_key(s, rk, 16*(r-1))
        s = inv_mix_columns(s)
    s = inv_shift_rows(s)
    s = inv_sub_bytes(s)
    s = add_round_key(s, rk, 0)
    return s

# FIPS-197 Appendix C.1: key=000102..0f, pt=00112233..effe, ct=69c4e0d86a7b0430d8cdb78070b4c55a
key = list(range(16))
pt = [0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff]
want_ct = [0x69,0xc4,0xe0,0xd8,0x6a,0x7b,0x04,0x30,0xd8,0xcd,0xb7,0x80,0x70,0xb4,0xc5,0x5a]

rk, rounds = expand_key(key, 16)
ct = encrypt_block(pt, rk, rounds)
print('AES-128 encrypt KAT: %s' % ('OK' if ct == want_ct else 'FAIL'))
if ct != want_ct:
    print('  got:  %s' % ''.join('%02x' % b for b in ct))
    print('  want: %s' % ''.join('%02x' % b for b in want_ct))

pt2 = decrypt_block(ct, rk, rounds)
print('AES-128 decrypt round-trip: %s' % ('OK' if pt2 == pt else 'FAIL'))
if pt2 != pt:
    print('  got:  %s' % ''.join('%02x' % b for b in pt2))
    print('  want: %s' % ''.join('%02x' % b for b in pt))

# Round counts
print('rounds for key_len 16: %s (want 10)' % rounds)

# 192 / 256 round counts
rk192, r192 = expand_key(list(range(24)), 24)
rk256, r256 = expand_key(list(range(32)), 32)
print('rounds key_len 24: %s (want 12)' % r192)
print('rounds key_len 32: %s (want 14)' % r256)

