#!/usr/bin/env python3
# SP431b: enumerate check_* helper KAT vectors in x86_selftest.c.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/x86/x86_selftest.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

for fn in ['check_aes', 'check_ctr', 'check_ghash', 'check_sm4']:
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
        print(body[:1200])
        print()

