#!/usr/bin/env python3
# SP389: locate aead_partial_overlap definition and all call sites.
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
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        m = re.search(r'\baead_partial_overlap\s*\([^)]*\)\s*\{', s)
        if m:
            print('=== definition %s ===' % p.replace(ROOT + '/', ''))
            print(extract(s, m.start()))
            print()
            break

calls = []
for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'aead_partial_overlap\s*\(', s):
            depth = 1
            i = m.end()
            arg = ''
            while i < len(s) and depth > 0:
                c = s[i]
                if c == '(':
                    depth += 1
                elif c == ')':
                    depth -= 1
                    if depth == 0:
                        break
                arg += c
                i += 1
            rel = p.replace(ROOT + '/', '')
            line = s[:m.start()].count('\n') + 1
            calls.append((rel, line, ' '.join(arg.split())))
print('call sites: %d' % len(calls))
for rel, line, arg in calls:
    print('  %-34s:%-5d %s' % (rel, line, arg))

