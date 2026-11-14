#!/usr/bin/env python3
# SP446: extract aead_init + aead_selftest_all.
import io, os, re
ROOT = '/mnt/f/AEAD'

for fname in ['src/core/aead_init.c', 'src/core/aead_core.c']:
    p = os.path.join(ROOT, fname)
    if not os.path.exists(p):
        continue
    s = io.open(p, encoding='utf-8', errors='replace').read()
    for fn in ['aead_init', 'aead_selftest_all', 'aead_selftest']:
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
            print('=== %s in %s (%d lines) ===' % (fn, fname, body.count('\n') + 1))
            print(body[:2000])
            print()

