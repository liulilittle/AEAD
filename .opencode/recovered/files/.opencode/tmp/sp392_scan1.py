#!/usr/bin/env python3
# SP392: locate aead_ctx_bytes / aead_ctx_align definitions and all call sites.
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

for fn in ['aead_ctx_bytes', 'aead_ctx_align']:
    for root, dirs, files in os.walk(src_dir):
        for f in files:
            if not f.endswith(('.c', '.h')):
                continue
            p = os.path.join(root, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, s)
            if m:
                print('=== %s definition %s ===' % (fn, p.replace(ROOT + '/', '')))
                print(extract(s, m.start()))
                print()
                break

for fn in ['aead_ctx_bytes', 'aead_ctx_align']:
    calls = []
    for root, dirs, files in os.walk(src_dir):
        for f in files:
            if not f.endswith(('.c', '.h')):
                continue
            p = os.path.join(root, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            for m in re.finditer(r'\b%s\s*\(' % fn, s):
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
    print('%s call sites: %d' % (fn, len(calls)))
    for rel, line, arg in calls:
        print('  %-34s:%-5d %s' % (rel, line, arg))
    print()

