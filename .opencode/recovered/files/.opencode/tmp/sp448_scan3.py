#!/usr/bin/env python3
# SP448c: verify partial_overlap boundary + pkcs7 short-buffer edge cases.
import io, os, re
ROOT = '/mnt/f/AEAD'

# read stream_pad_ok
p = os.path.join(ROOT, 'src/modes/aead_stream.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
m = re.search(r'\bstream_pad_ok\s*\([^)]*\)\s*\{', s)
if m:
    start = m.start()
    brace = s.index('{', start)
    depth = 0
    for i in range(brace, len(s)):
        if s[i] == '{':
            depth += 1
        elif s[i] == '}':
            depth -= 1
            if depth == 0:
                end = i + 1
                break
    print('=== stream_pad_ok ===')
    print(s[start:end])

# partial_overlap simulation
def partial_overlap(p, ln, q, ln2):
    if p is None or q is None or ln == 0 or ln2 == 0:
        return 0
    a, b = p, q
    if a == b:
        return 0
    if a < b:
        return 1 if (b - a) < ln else 0
    return 1 if (a - b) < ln2 else 0

print()
print('=== partial_overlap test vectors ===')
cases = [
    (0, 10, 0, 10, 0, 'same ptr'),
    (0, 10, 10, 10, 0, 'adjacent'),
    (0, 10, 9, 10, 1, 'last byte overlap'),
    (0, 10, 5, 10, 1, 'overlap'),
    (100, 10, 0, 10, 0, 'far apart'),
    (0, 0, 0, 10, 0, 'len==0'),
    (0, 10, 0, 0, 0, 'len2==0'),
]
for p, ln, q, ln2, want, desc in cases:
    got = partial_overlap(p, ln, q, ln2)
    print('  %-20s -> %d (want %d) %s' % (desc, got, want, 'OK' if got == want else 'FAIL'))

