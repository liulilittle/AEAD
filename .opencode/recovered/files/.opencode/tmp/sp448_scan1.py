#!/usr/bin/env python3
# SP448: locate memxor/partial_overlap/tag_equal/pkcs7_unpad.
import io, os, re
ROOT = '/mnt/f/AEAD'

# search in core + soft
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    dirs[:] = [d for d in dirs if d not in {'.opencode', 'build', '.git'}]
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for fn in ['aead_memxor', 'aead_partial_overlap', 'aead_tag_equal', 'aead_pkcs7_unpad']:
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
                print('=== %s in %s (%d lines) ===' % (fn, p.replace(ROOT + '/', ''), body.count('\n') + 1))
                print(body[:1200])
                print()

