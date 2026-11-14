#!/usr/bin/env python3
# SP416: locate aead_cpu_supports and enumerate its branch/bit mapping.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

m = re.search(r'\baead_cpu_supports\s*\([^)]*\)\s*\{', s)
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
print(body)
print()
print('lines: %d' % (body.count('\n') + 1))
# count case/if branches
print('case labels: %d' % len(re.findall(r'case\s+', body)))
print('bit tests: %d' % len(re.findall(r'&', body)))

