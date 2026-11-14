#!/usr/bin/env python3
# SP434b: read the CBC part of check_ctr_cbc and sp4_check_gcm_fused fully.
import io, os, re
ROOT = '/mnt/f/AEAD'

def read_full(path, fn):
    s = io.open(path, encoding='utf-8', errors='replace').read()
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

print('=== check_ctr_cbc (full) ===')
print(read_full(os.path.join(ROOT, 'src/arm/selftest.c'), 'check_ctr_cbc'))

print()
print('=== sp4_check_gcm_fused (full) ===')
print(read_full(os.path.join(ROOT, 'src/sp4/sp4_selftest.c'), 'sp4_check_gcm_fused'))

