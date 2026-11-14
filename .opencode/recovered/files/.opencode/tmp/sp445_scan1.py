#!/usr/bin/env python3
# SP445: locate aead_cpu_detect + platform branches.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

m = re.search(r'\baead_cpu_detect\s*\([^)]*\)\s*\{', s)
if not m:
    print('aead_cpu_detect NOT FOUND')
else:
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
    print('=== aead_cpu_detect (%d lines) ===' % (body.count('\n') + 1))
    print(body)

