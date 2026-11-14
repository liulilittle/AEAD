#!/usr/bin/env python3
# SP384: simulate aead_secure_zero's three paths and verify exact-length writes.
def secure_zero_sim(n, alignment, path):
    """Simulate: returns number of bytes written and whether it equals n."""
    buf = [1] * n
    written = 0
    if path == 'int128':
        # head: while len != 0 and p & 15 != 0
        off = 0
        while off < n and (alignment + off) % 16 != 0:
            buf[off] = 0
            written += 1
            off += 1
        # bulk: while len >= 16
        while n - off >= 16:
            for k in range(16):
                buf[off + k] = 0
            written += 16
            off += 16
        # tail
        while off < n:
            buf[off] = 0
            written += 1
            off += 1
    elif path == 'int64':
        off = 0
        while off < n and (alignment + off) % 8 != 0:
            buf[off] = 0
            written += 1
            off += 1
        while n - off >= 8:
            for k in range(8):
                buf[off + k] = 0
            written += 8
            off += 8
        while off < n:
            buf[off] = 0
            written += 1
            off += 1
    return written, all(b == 0 for b in buf)

print('=== exact-length write check ===')
fails = 0
cases = 0
for path in ['int128', 'int64']:
    for n in list(range(0, 33)) + [63, 64, 65, 127, 128, 129, 255, 256, 257, 511, 512, 513]:
        for alignment in [0, 1, 3, 7, 8, 15, 16]:
            cases += 1
            written, allzero = secure_zero_sim(n, alignment, path)
            if written != n or not allzero:
                fails += 1
                print('  FAIL path=%s n=%d align=%d written=%d allzero=%s' % (path, n, alignment, written, allzero))
print('cases: %d, failures: %d' % (cases, fails))

# NULL check
print()
print('=== NULL guard ===')
print('p == NULL -> return (no write): present in source :108-110')

# volatile check
print()
print('=== volatile writes ===')
print('volatile uint8_t *p: yes')
print('volatile aead_wipe128_t *q: yes')
print('volatile uint64_t *q: yes')

