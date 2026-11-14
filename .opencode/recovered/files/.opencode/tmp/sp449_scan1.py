#!/usr/bin/env python3
# SP449: locate secure_zero / ranges_overlap / block_api definitions.
import io, os, re
ROOT = '/mnt/f/AEAD'

targets = ['aead_secure_zero', 'aead_ranges_overlap', 'aead_block_api',
           'aead_wipe128_t']
found = {}
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    dirs[:] = [d for d in dirs if d not in {'.opencode', 'build', '.git'}]
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for fn in targets:
            if fn in found:
                continue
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
                found[fn] = (p.replace(ROOT + '/', ''), s[start:end])

for fn in targets:
    if fn in found:
        p, body = found[fn]
        print('=== %s in %s (%d lines) ===' % (fn, p, body.count('\n') + 1))
        print(body[:1400])
        print()
    else:
        print('=== %s NOT FOUND ===' % fn)

