#!/usr/bin/env python3
# SP432: locate aead_arm_selftest and enumerate its KAT coverage.
import io, os, re
ROOT = '/mnt/f/AEAD'

# find arm selftest file
hits = []
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if 'selftest' in f.lower() or 'arm' in f.lower():
            hits.append(os.path.join(root, f))
print('=== candidate files ===')
for h in sorted(hits):
    print(h.replace(ROOT + '/', ''))

# locate aead_arm_selftest definition
print()
for rel in sorted(hits):
    p = os.path.join(ROOT, rel)
    s = io.open(p, encoding='utf-8', errors='replace').read()
    m = re.search(r'\baead_arm_selftest\s*\([^)]*\)\s*\{', s)
    if m:
        print('=== aead_arm_selftest found in %s ===' % rel)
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
        print('(%d lines)' % (body.count('\n') + 1))
        print(body)

