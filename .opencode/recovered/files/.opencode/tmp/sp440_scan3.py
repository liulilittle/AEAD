#!/usr/bin/env python3
# SP440c: extract aead_mode_name + mode enum.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_core.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
m = re.search(r'\baead_mode_name\s*\([^)]*\)\s*\{', s)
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
print('=== aead_mode_name ===')
print(s[start:end])

# mode enum
for hp in ['include/aead/aead_common.h', 'include/aead/aead.h']:
    fp = os.path.join(ROOT, hp)
    if not os.path.exists(fp):
        continue
    hs = io.open(fp, encoding='utf-8', errors='replace').read()
    if 'AEAD_MODE_' in hs:
        for mm in re.finditer(r'AEAD_MODE_\w+\s*=\s*\d+', hs):
            print('%s: %s' % (hp, mm.group(0)))

