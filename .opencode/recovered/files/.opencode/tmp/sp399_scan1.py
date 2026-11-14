#!/usr/bin/env python3
# SP399: model block_key_get and verify want_sm4/cipher consistency branches.
CIPHERS = {
    'SM4': 0, 'AES_128': 1, 'AES_192': 2, 'AES_256': 3,
    'ARIA': 4, 'CAMELLIA': 5, 'DES': 6, 'SEED': 7, 'RC2': 8,
    'IDEA': 9, 'NONE': 10, 'UNKNOWN': 99,
}

def block_key_get(cipher, want_sm4, rounds=10, hdr_valid=True, key_null=False):
    if key_null:
        return 'ERR_NULL_PTR'
    if not hdr_valid:
        return 'ERR_CTX_CORRUPT'
    if cipher == 'SM4':
        if not want_sm4:
            return 'ERR_STATE'
        return ('OK', 1, 32)
    if cipher in ('AES_128', 'AES_192', 'AES_256'):
        if want_sm4:
            return 'ERR_STATE'
        if rounds not in (10, 12, 14):
            return 'ERR_CTX_CORRUPT'
        return ('OK', 0, rounds)
    return 'ERR_STATE'

tests = [
    # (cipher, want_sm4, rounds, expected)
    ('SM4', 1, 32, ('OK', 1, 32)),
    ('SM4', 0, 32, 'ERR_STATE'),       # SM4 key but AES requested
    ('AES_128', 0, 10, ('OK', 0, 10)),
    ('AES_192', 0, 12, ('OK', 0, 12)),
    ('AES_256', 0, 14, ('OK', 0, 14)),
    ('AES_128', 1, 10, 'ERR_STATE'),   # AES key but SM4 requested
    ('AES_128', 0, 11, 'ERR_CTX_CORRUPT'),  # bad rounds
    ('ARIA', 0, 10, 'ERR_STATE'),      # unsupported cipher
    ('NONE', 0, 0, 'ERR_STATE'),
]
allok = True
for cipher, want, rounds, want_r in tests:
    got = block_key_get(cipher, want, rounds)
    match = got == want_r
    allok = allok and match
    print('  cipher=%-9s want_sm4=%d rounds=%2d -> %s want %s %s' % (
        cipher, want, rounds, got, want_r, 'OK' if match else 'FAIL'))
print()
print('all OK: %s' % allok)
print()
print('=== poison backend branch ===')
print('  poison -> ERR_INTERNAL + note_use (dispatch path fails): covered by code read')

