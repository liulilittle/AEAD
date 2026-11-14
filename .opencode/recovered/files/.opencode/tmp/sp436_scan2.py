#!/usr/bin/env python3
# SP436b: locate resolve/announce/name/selftest in src/core.
import io, os, re
ROOT = '/mnt/f/AEAD'

targets = ['aead_backend_resolve', 'aead_backend_announce', 'aead_backend_name',
           'aead_backend_selftest', 'aead_parse_backend', 'aead_name_eq']

for root, dirs, files in os.walk(os.path.join(ROOT, 'src/core')):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for t in targets:
            m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % t, s)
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
                print('=== %s in %s (%d lines) ===' % (t, f, body.count('\n') + 1))
                print(body[:1800])
                print()

