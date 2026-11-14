import hashlib, hmac

def p_hash(hashfn, secret, seed, n):
    out = b''
    a = seed
    while len(out) < n:
        a = hmac.new(secret, a, hashfn).digest()
        out += hmac.new(secret, a + seed, hashfn).digest()
    return out[:n]

def prf10(secret, label, seed, n):
    return bytes(x ^ y for x, y in zip(
        p_hash(hashlib.md5, secret, label + seed, n),
        p_hash(hashlib.sha1, secret, label + seed, n)))

premaster = bytes(range(0x00, 0x30))
cr = bytes(range(0x00, 0x20))
sr = bytes(range(0x20, 0x40))
committed = bytes([
 0x53,0x93,0x91,0x82,0x8d,0x1d,0x13,0x16,0x78,0x64,0x61,0x80,0xc5,0xbd,0xa5,0xc9,
 0xa2,0xeb,0x62,0x38,0x2c,0x8c,0xfb,0x94,0x40,0x54,0x5c,0xae,0x85,0xc8,0xc2,0x05,
 0xb9,0x3e,0x0d,0x22,0x16,0x1e,0x06,0xbe,0x11,0x89,0x23,0x5a,0xef,0xca,0x75,0x70])

variants = {
    'label+cr+sr': b'master secret' + cr + sr,
    'label+sr+cr': b'master secret' + sr + cr,
    'label+NUL+cr+sr': b'master secret\x00' + cr + sr,
    'cr+sr+label': cr + sr + b'master secret',
}
for name, seed in variants.items():
    m = prf10(premaster, b'', seed, 48)
    print('%-20s match=%s  head=%s' % (name, m == committed,
          ', '.join('0x%02x' % b for b in m[:8])))

# Also: maybe the committed master came from a real handshake where premaster was
# random and only cr/sr were fixed -> then master is NOT derivable from these inputs.
# Check whether committed master looks like a real PRF output of *any* premaster:
# try treating the header's tls10_cr/sr as the seed and the header's premaster as secret
# but with the TLS 1.2 PRF (SHA-256) to rule it out.
def prf_tls12(secret, label, seed, n):
    return p_hash(hashlib.sha256, secret, label + seed, n)
for name, seed in variants.items():
    m = prf_tls12(premaster, b'', seed, 48)
    print('tls12 %-16s match=%s  head=%s' % (name, m == committed,
          ', '.join('0x%02x' % b for b in m[:8])))

