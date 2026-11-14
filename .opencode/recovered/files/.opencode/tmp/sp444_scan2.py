#!/usr/bin/env python3
# SP444b: read full aead_backend_hooks.c + use count accessors.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_backend_hooks.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('=== file size: %d bytes ===' % len(s))
print()
# print all function definitions
for m in re.finditer(r'^(?:static\s+)?(?:aead_status|void|int|unsigned|uint\d+_t|size_t|const\s+\w+\s*\*)\s+(\w+)\s*\([^)]*\)\s*\{', s, re.M):
    fn = m.group(1)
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
    print('--- %s (%d lines) ---' % (fn, body.count('\n') + 1))
    print(body[:1200])
    print()

