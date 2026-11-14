#!/usr/bin/env python3
"""Independent, slow ML-KEM (FIPS-203) reference used to diagnose the C code.

Usage:
    python3 ref_mlkem.py <512|768|1024> <d_hex> <z_hex> <m_hex>

Prints pk, sk, ct and ss as hex (one per line).  This is a direct transcription
of FIPS-203 algorithms 5-18, deliberately sharing no code with the C
implementation.
"""
import hashlib
import sys

Q = 3329
N = 256
PARAMS = {512: (2, 3, 2, 10, 4), 768: (3, 2, 2, 10, 4), 1024: (4, 2, 2, 11, 5)}


def br7(i):
    return int(format(i, "07b")[::-1], 2)


ZETAS = [pow(17, br7(i), Q) for i in range(128)]
GAMMAS = [pow(17, 2 * br7(i) + 1, Q) for i in range(128)]


def ntt(f):
    f = f[:]
    i = 1
    length = 128
    while length >= 2:
        for start in range(0, N, 2 * length):
            zeta = ZETAS[i]
            i += 1
            for j in range(start, start + length):
                t = zeta * f[j + length] % Q
                f[j + length] = (f[j] - t) % Q
                f[j] = (f[j] + t) % Q
        length //= 2
    return f


def intt(f):
    f = f[:]
    i = 127
    length = 2
    while length <= 128:
        for start in range(0, N, 2 * length):
            zeta = ZETAS[i]
            i -= 1
            for j in range(start, start + length):
                t = f[j]
                f[j] = (t + f[j + length]) % Q
                f[j + length] = zeta * (f[j + length] - t) % Q
        length *= 2
    return [x * 3303 % Q for x in f]


def basemul(a, b, zeta):
    return ((a[0] * b[0] + a[1] * b[1] * zeta) % Q,
            (a[0] * b[1] + a[1] * b[0]) % Q)


def poly_mul_ntt(f, g):
    h = [0] * N
    for i in range(128):
        h[2 * i], h[2 * i + 1] = basemul((f[2 * i], f[2 * i + 1]),
                                         (g[2 * i], g[2 * i + 1]), GAMMAS[i])
    return h


def encode(f, d):
    out = bytearray()
    acc = 0
    bits = 0
    for x in f:
        acc |= (x & ((1 << d) - 1)) << bits
        bits += d
        while bits >= 8:
            out.append(acc & 0xFF)
            acc >>= 8
            bits -= 8
    return bytes(out)


def decode(data, d):
    f = []
    acc = 0
    bits = 0
    pos = 0
    for _ in range(N):
        while bits < d:
            acc |= data[pos] << bits
            pos += 1
            bits += 8
        f.append(acc & ((1 << d) - 1))
        acc >>= d
        bits -= d
    return f


def compress(x, d):
    return (((x << d) + 1664) // Q) & ((1 << d) - 1)


def decompress(y, d):
    return (y * Q + (1 << (d - 1))) >> d


def cbd(data, eta):
    def bit(i):
        return (data[i >> 3] >> (i & 7)) & 1
    out = []
    for j in range(N):
        pos = 2 * eta * j
        a = sum(bit(pos + i) for i in range(eta))
        b = sum(bit(pos + eta + i) for i in range(eta))
        out.append((a - b) % Q)
    return out


def prf(seed, nonce, eta):
    return hashlib.shake_256(seed + bytes([nonce])).digest(64 * eta)


def sample_ntt(rho, b0, b1):
    xof = hashlib.shake_128(rho + bytes([b0, b1]))
    out = []
    block = 0
    while len(out) < N:
        block += 1
        buf = xof.digest(168 * block)[168 * (block - 1):]
        for i in range(0, 168, 3):
            if len(out) >= N:
                break
            d1 = buf[i] | ((buf[i + 1] & 0x0F) << 8)
            d2 = (buf[i + 1] >> 4) | (buf[i + 2] << 4)
            if d1 < Q:
                out.append(d1)
            if len(out) < N and d2 < Q:
                out.append(d2)
    return out


def params(tag):
    return PARAMS[tag]


def keygen(tag, d, z):
    k, eta1, eta2, du, dv = params(tag)
    seed = hashlib.sha3_512(d + bytes([k])).digest()
    rho, sigma = seed[:32], seed[32:]
    A = [[sample_ntt(rho, j, i) for j in range(k)] for i in range(k)]
    s = [cbd(prf(sigma, i, eta1), eta1) for i in range(k)]
    e = [cbd(prf(sigma, k + i, eta1), eta1) for i in range(k)]
    shat = [ntt(x) for x in s]
    ehat = [ntt(x) for x in e]
    that = []
    for i in range(k):
        t = ehat[i][:]
        for j in range(k):
            prod = poly_mul_ntt(A[i][j], shat[j])
            t = [(t[x] + prod[x]) % Q for x in range(N)]
        that.append(t)
    ek = b"".join(encode(that[i], 12) for i in range(k)) + rho
    dk = b"".join(encode(shat[i], 12) for i in range(k))
    pk_bytes = 384 * k + 32
    assert len(ek) == pk_bytes
    dk = dk + ek + hashlib.sha3_256(ek).digest() + z
    return ek, dk


def encrypt(tag, ek, m, r):
    k, eta1, eta2, du, dv = params(tag)
    that = [decode(ek[384 * i:384 * (i + 1)], 12) for i in range(k)]
    rho = ek[384 * k:]
    y = [ntt(cbd(prf(r, i, eta1), eta1)) for i in range(k)]
    e1 = [cbd(prf(r, k + i, eta2), eta2) for i in range(k)]
    e2 = cbd(prf(r, 2 * k, eta2), eta2)
    u = []
    for i in range(k):
        acc = [0] * N
        for j in range(k):
            Aji = sample_ntt(rho, i, j)
            prod = poly_mul_ntt(Aji, y[j])
            acc = [(acc[x] + prod[x]) % Q for x in range(N)]
        u.append([(a + b) % Q for a, b in zip(intt(acc), e1[i])])
    acc = [0] * N
    for i in range(k):
        prod = poly_mul_ntt(that[i], y[i])
        acc = [(acc[x] + prod[x]) % Q for x in range(N)]
    v = intt(acc)
    v = [(a + b) % Q for a, b in zip(v, e2)]
    msg = [((m[i >> 3] >> (i & 7)) & 1) for i in range(N)]
    v = [(a + decompress(bit, 1)) % Q for a, bit in zip(v, msg)]
    c1 = b"".join(encode([compress(x, du) for x in u[i]], du) for i in range(k))
    c2 = encode([compress(x, dv) for x in v], dv)
    return c1 + c2


def decrypt(tag, dk, ct):
    k, eta1, eta2, du, dv = params(tag)
    shat = [decode(dk[384 * i:384 * (i + 1)], 12) for i in range(k)]
    u = []
    for i in range(k):
        raw = decode(ct[32 * du * i:32 * du * (i + 1)], du)
        u.append(ntt([decompress(x, du) for x in raw]))
    c1len = 32 * k * du
    v = [decompress(x, dv) for x in decode(ct[c1len:], dv)]
    acc = [0] * N
    for i in range(k):
        prod = poly_mul_ntt(shat[i], u[i])
        acc = [(acc[x] + prod[x]) % Q for x in range(N)]
    w = [(a - b) % Q for a, b in zip(v, intt(acc))]
    bits = [compress(x, 1) for x in w]
    m = bytearray(32)
    for i, b in enumerate(bits):
        m[i >> 3] |= b << (i & 7)
    return bytes(m)


def encaps(tag, ek, m):
    kr = hashlib.sha3_512(m + hashlib.sha3_256(ek).digest()).digest()
    return kr[:32], encrypt(tag, ek, m, kr[32:])


def decaps(tag, dk, ct):
    k = params(tag)[0]
    ek = dk[384 * k:384 * k + 384 * k + 32]
    z = dk[768 * k + 64:]
    m = decrypt(tag, dk, ct)
    kr = hashlib.sha3_512(m + hashlib.sha3_256(ek).digest()).digest()
    c2 = encrypt(tag, ek, m, kr[32:])
    kbar = hashlib.shake_256(z + ct).digest(32)
    return kr[:32] if c2 == ct else kbar


def main():
    tag = int(sys.argv[1])
    d = bytes.fromhex(sys.argv[2])
    z = bytes.fromhex(sys.argv[3])
    m = bytes.fromhex(sys.argv[4])
    ek, dk = keygen(tag, d, z)
    ss, ct = encaps(tag, ek, m)
    ss2 = decaps(tag, dk, ct)
    assert ss == ss2
    print(ek.hex())
    print(dk.hex())
    print(ct.hex())
    print(ss.hex())


if __name__ == "__main__":
    main()
