#!/usr/bin/env python3
# SP397: locate one_block definition and all call sites; verify decrypt/want_sm4
# boolean semantics vs public API.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_block_api.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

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

m = re.search(r'\bone_block\s*\([^)]*\)\s*\{', s)
print('=== one_block definition ===')
print(extract(s, m.start()))
print()

# call sites
calls = []
for m in re.finditer(r'\bone_block\s*\(', s):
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
    line = s[:m.start()].count('\n') + 1
    calls.append((line, ' '.join(arg.split())))
print('one_block call sites: %d' % len(calls))
for line, arg in calls:
    print('  :%-5d %s' % (line, arg[:90]))

