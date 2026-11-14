#!/usr/bin/env python3
# SP444: locate aead_backend_note_use + hooks counters.
import io, os, re
ROOT = '/mnt/f/AEAD'

files = ['src/core/aead_backend_hooks.c', 'src/core/aead_core.c', 'src/core/aead_dispatch.c']
for fname in files:
    p = os.path.join(ROOT, fname)
    if not os.path.exists(p):
        continue
    s = io.open(p, encoding='utf-8', errors='replace').read()
    for fn in ['aead_backend_note_use', 'aead_backend_use_count', 'aead_backend_use_reset',
               'aead_backend_use_get', 'aead_backend_forced_use_count']:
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
            print(body[:1500])
            print()

