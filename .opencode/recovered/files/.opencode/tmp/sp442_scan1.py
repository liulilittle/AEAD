#!/usr/bin/env python3
# SP442: extract aead_status_str + status enum.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_core.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
m = re.search(r'\baead_status_str\s*\([^)]*\)\s*\{', s)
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
print('=== aead_status_str ===')
print(s[start:end])

# status enum
p2 = os.path.join(ROOT, 'include/aead/aead_common.h')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
for mm in re.finditer(r'AEAD_\w+\s*=\s*\d+', s2):
    txt = mm.group(0)
    if 'OK' in txt or 'ERR' in txt:
        print('enum: %s' % txt)

