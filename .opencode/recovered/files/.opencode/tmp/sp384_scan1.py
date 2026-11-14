#!/usr/bin/env python3
# SP384: locate the aead_secure_zero definition and audit its loop bounds.
import io, os, re
ROOT = '/mnt/f/AEAD'
target = None
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        m = re.search(r'^void aead_secure_zero\(', s, re.M)
        if m:
            target = p
            # extract the function body
            start = m.start()
            # find the opening brace
            brace = s.index('{', start)
            depth = 0
            end = brace
            for i in range(brace, len(s)):
                if s[i] == '{':
                    depth += 1
                elif s[i] == '}':
                    depth -= 1
                    if depth == 0:
                        end = i + 1
                        break
            body = s[start:end]
            print('definition: %s' % p.replace(ROOT + '/', ''))
            print('line: %d' % s[:start].count('\n') + 1)
            print()
            print('=== body ===')
            print(body)
            break
    if target:
        break
if not target:
    print('NOT FOUND')

