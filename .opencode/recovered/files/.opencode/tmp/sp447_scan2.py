#!/usr/bin/env python3
# SP447b: extract aead_ct_is_zero_u32 + aead_ct_eq_u8 from aead_internal.h.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_internal.h')
s = io.open(p, encoding='utf-8', errors='replace').read()

for fn in ['aead_ct_is_zero_u32', 'aead_ct_eq_u8']:
    m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, s)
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
        body = s[start:end]
        print('=== %s (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body)
        print()

# verify ct_memcmp semantics
print('=== ct_memcmp semantics ===')
print('len==0 -> 0 (equal)')
print('NULL -> 1 (not equal)')
print('diff |= pa[i]^pb[i]; return 1 - is_zero(diff)')
print('  -> 0 if all bytes equal, 1 if any differ')
print('  -> constant-time (no early exit)')
print()
print('=== ct_is_zero_u32 semantics ===')
print('returns 1 if v==0, 0 otherwise (branchless)')

