#!/usr/bin/env python3
# SP412: locate aead_key_encrypt_block soft fallback note_use and compare
# with block_encrypt's note_use semantics.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_key.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# extract aead_key_encrypt_block
m = re.search(r'\baead_key_encrypt_block\s*\([^)]*\)\s*\{', s)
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
print('=== aead_key_encrypt_block ===')
print(s[start:end])
print()

# note_use calls
for m in re.finditer(r'aead_backend_note_use\s*\(\s*(\w+)\s*\)', s):
    line = s[:m.start()].count('\n') + 1
    print('note_use(%s) at :%d' % (m.group(1), line))

