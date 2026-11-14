#!/usr/bin/env python3
# SP433b: dump sp4 KAT vectors + all check functions.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/sp4/sp4_selftest.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

def extract(name, pattern):
    m = re.search(pattern, s, re.S)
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

print('=== static vectors ===')
for m in re.finditer(r'static const uint8_t\s+(\w+)\s*\[[^\]]*\]\s*=\s*\{([^}]*)\}', s, re.S):
    vals = re.findall(r'0x([0-9a-fA-F]{2})', m.group(2))
    print('%-22s %s' % (m.group(1), ''.join(vals)))

print()
for fn in ['sp4_check_kat', 'sp4_check_block_parity', 'sp4_check_ctr', 'sp4_check_cbc',
           'sp4_check_chacha', 'sp4_check_ghash', 'sp4_check_poly1305', 'sp4_check_gcm_fused']:
    body = extract(fn, r'\b%s\s*\([^)]*\)\s*\{' % fn)
    if body:
        print('=== %s (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body[:900])
        print()

