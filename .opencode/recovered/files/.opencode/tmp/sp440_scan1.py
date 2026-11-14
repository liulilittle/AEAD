#!/usr/bin/env python3
# SP440: locate aead_mode_* functions.
import io, os, re
ROOT = '/mnt/f/AEAD'

for fname in ['src/core/aead_core.c', 'src/core/aead_cipher.c']:
    p = os.path.join(ROOT, fname)
    if not os.path.exists(p):
        continue
    s = io.open(p, encoding='utf-8', errors='replace').read()
    fns = re.findall(r'^(?:static\s+)?(?:aead_status|void|int|unsigned|size_t|const\s+\w+\s*\*|aead_mode)\s+(aead_mode_\w+)\s*\([^)]*\)\s*\{', s, re.M)
    if fns:
        print('=== %s: %s ===' % (fname, ', '.join(fns)))
        for fn in fns:
            m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, s)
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

