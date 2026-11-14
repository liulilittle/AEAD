#!/usr/bin/env python3
# SP433: locate sp4_selftest entry and enumerate its check functions.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/sp4/sp4_selftest.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('file size: %d bytes' % len(s))

# find entry points
for pat in [r'\baead_sp4_selftest\s*\([^)]*\)\s*\{', r'\bsp4_selftest\s*\([^)]*\)\s*\{']:
    m = re.search(pat, s)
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
        print('=== %s (%d lines) ===' % (pat, body.count('\n') + 1))
        print(body)
        print()

# list all check_* / static functions
print('=== all functions ===')
for m in re.finditer(r'^(?:static\s+)?(?:int|void|aead_status|uint\d+_t|size_t|bool)\s+(\w+)\s*\([^)]*\)\s*\{', s, re.M):
    print(m.group(1))

