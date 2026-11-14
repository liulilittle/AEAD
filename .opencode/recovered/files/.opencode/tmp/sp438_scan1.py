#!/usr/bin/env python3
# SP438: locate remaining aead_key_* functions in src/core.
import io, os, re
ROOT = '/mnt/f/AEAD'

# search key.c and related
for fname in ['src/core/aead_key.c', 'src/core/aead_core.c']:
    p = os.path.join(ROOT, fname)
    if not os.path.exists(p):
        continue
    s = io.open(p, encoding='utf-8', errors='replace').read()
    print('=== %s ===' % fname)
    # list all aead_key_* function definitions
    for m in re.finditer(r'^(?:static\s+)?(?:aead_status|void|int|unsigned|size_t|const\s+\w+\s*\*)\s+(aead_key_\w+)\s*\([^)]*\)\s*\{', s, re.M):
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
        print('--- %s (%d lines) ---' % (m.group(1), body.count('\n') + 1))
        print(body[:1200])
        print()

