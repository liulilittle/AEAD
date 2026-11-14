#!/usr/bin/env python3
# SP438b: read full aead_key_init_ex + aead_key_clear + aead_key_sane.
import io, os, re
ROOT = '/mnt/f/AEAD'

def extract(fn, fname):
    p = os.path.join(ROOT, fname)
    s = io.open(p, encoding='utf-8', errors='replace').read()
    m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, s)
    if not m:
        return None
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
    return s[start:end]

print('=== aead_key_init_ex (full) ===')
print(extract('aead_key_init_ex', 'src/core/aead_key.c'))

print()
print('=== aead_key_clear (full) ===')
print(extract('aead_key_clear', 'src/core/aead_core.c'))

print()
print('=== aead_key_sane (full) ===')
print(extract('aead_key_sane', 'src/core/aead_core.c'))

