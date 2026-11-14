#!/usr/bin/env python3
# SP387: locate aead_memxor definition and all call sites; check overlap/NULL contract.
import io, os, re
ROOT = '/mnt/f/AEAD'
src_dir = os.path.join(ROOT, 'src')

def read(rel):
    return io.open(os.path.join(ROOT, rel), encoding='utf-8', errors='replace').read()

# definition
for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        m = re.search(r'\baead_memxor\s*\([^)]*\)\s*\{', s)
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

# call sites
calls = []
for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'aead_memxor\s*\(', s):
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

