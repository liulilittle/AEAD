#!/usr/bin/env python3
# SP425b: model aead_name_eq and verify boundary cases.

def name_eq(a, b):
    i = 0
    while i < len(a) and i < len(b):
        ca, cb = a[i], b[i]
        if 'A' <= ca <= 'Z':
            ca = chr(ord(ca) - ord('A') + ord('a'))
        if 'A' <= cb <= 'Z':
            cb = chr(ord(cb) - ord('A') + ord('a'))
        if ca != cb:
            return 0
        i += 1
    return 1 if (i == len(a) and i == len(b)) else 0

cases = [
    ('aesni', 'aesni', 1),
    ('AESNI', 'aesni', 1),
    ('aesni', 'AESNI', 1),
    ('AESNI', 'AESNI', 1),
    ('arm-ce', 'ARM-CE', 1),
    ('aesni', 'aes', 0),
    ('aes', 'aesni', 0),
    ('aesni', 'aesni2', 0),
    ('', '', 1),
    ('a', '', 0),
    ('', 'a', 0),
    ('AES-128', 'aes-128', 1),
    ('avx512', 'AVX512', 1),
    ('riscv64', 'RISCV64', 1),
]
allok = True
for a, b, want in cases:
    got = name_eq(a, b)
    match = got == want
    allok = allok and match
    print('  name_eq(%-10s, %-10s) = %d want %d %s' % (repr(a), repr(b), got, want, 'OK' if match else 'FAIL'))
print()
print('all OK: %s' % allok)
print()
print('=== prefix-safety ===')
print('  "aes" vs "aesni" -> 0 (not prefix-match): %s' % (name_eq('aes', 'aesni') == 0))

