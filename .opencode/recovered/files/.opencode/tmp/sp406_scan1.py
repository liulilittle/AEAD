#!/usr/bin/env python3
# SP406: verify aead_key_clear zeroes the whole key struct and check
# sizeof(aead_key) coverage.
import io, os, re
ROOT = '/mnt/f/AEAD'
s = io.open(os.path.join(ROOT, 'src/core/aead_core.c'), encoding='utf-8', errors='replace').read()
m = re.search(r'\baead_key_clear\s*\([^)]*\)\s*\{', s)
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
print('=== aead_key_clear ===')
print(s[start:end])
print()

# check sizeof(aead_key) vs AEAD_KEY_BYTES
h = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()
for m in re.finditer(r'#define\s+AEAD_KEY_BYTES\s+(\w+)', h):
    print('AEAD_KEY_BYTES = %s' % m.group(1))
for m in re.finditer(r'typedef[^;]*\}\s*aead_key\s*;', h, re.S):
    body = m.group(0)
    print('aead_key typedef: %d bytes (chars)' % len(body))
    print(body[:400])

