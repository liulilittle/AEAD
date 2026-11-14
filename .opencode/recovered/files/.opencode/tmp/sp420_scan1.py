#!/usr/bin/env python3
# SP420: locate aead_backend_announce and audit its side effects + callers.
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

for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        m = re.search(r'\baead_backend_announce\s*\([^)]*\)\s*\{', s)
        if m:
            print('=== aead_backend_announce %s ===' % p.replace(ROOT + '/', ''))
            print(extract(s, m.start()))
            print()
            break

# callers
calls = []
for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'aead_backend_announce\s*\(\s*([^)]*?)\s*\)', s):
            arg = ' '.join(m.group(1).split())
            line = s[:m.start()].count('\n') + 1
            calls.append((p.replace(ROOT + '/', ''), line, arg))
print('announce call sites: %d' % len(calls))
for rel, line, arg in calls:
    print('  %-34s:%-5d %s' % (rel, line, arg[:60]))

