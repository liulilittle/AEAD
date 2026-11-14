#!/usr/bin/env python3
# SP440b: locate mode functions by name pattern (may be aead_cipher_mode_*).
import io, os, re
ROOT = '/mnt/f/AEAD'

for root, dirs, files in os.walk(os.path.join(ROOT, 'src/core')):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        fns = re.findall(r'^(?:static\s+)?(?:aead_status|void|int|unsigned|size_t|const\s+char\s*\*)\s+(\w*mode\w*)\s*\([^)]*\)\s*\{', s, re.M | re.I)
        if fns:
            print('=== %s: %s ===' % (f, ', '.join(fns)))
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

