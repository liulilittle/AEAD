#!/usr/bin/env python3
# SP425: locate aead_name_eq definition and audit its semantics.
import io, os, re
ROOT = '/mnt/f/AEAD'
src_dir = os.path.join(ROOT, 'src')

def extract(s, start):
    brace = s.index('{', start)
    depth = 0
    for i in range(brace, len(s)):
        if s[i] == '{':
            depth += 1
        elif s[i] == '}':
            depth -= 1
            if depth == 0:
                return s[start:i + 1]
    return s[start:start + 2000]

for fn in ['aead_name_eq']:
    for root, dirs, files in os.walk(src_dir):
        for f in files:
            if not f.endswith(('.c', '.h')):
                continue
            p = os.path.join(root, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            m = re.search(r'\b%s\s*\([^)]*\)\s*(?:\{|$)' % fn, s, re.M)
            if m:
                # try to extract body if inline
                brace = s.find('{', m.start())
                if brace != -1 and brace - m.start() < 200:
                    print('=== %s %s ===' % (fn, p.replace(ROOT + '/', '')))
                    print(extract(s, m.start()))
                    print()
                    break
                else:
                    # declaration only
                    line = s[:m.start()].count('\n') + 1
                    print('%s declared at %s:%d' % (fn, p.replace(ROOT + '/', ''), line))

