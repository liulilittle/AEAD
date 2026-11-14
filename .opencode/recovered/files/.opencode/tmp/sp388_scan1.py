#!/usr/bin/env python3
# SP388: locate aead_pkcs7_unpad definition and audit len==0 / len<16 paths.
import io, os, re
ROOT = '/mnt/f/AEAD'

for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        m = re.search(r'\baead_pkcs7_unpad\s*\([^)]*\)\s*\{', s)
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
            print('=== definition %s ===' % p.replace(ROOT + '/', ''))
            print(s[start:end])
            print()
            break

