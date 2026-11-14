#!/usr/bin/env python3
# SP417b: verify every arch branch has a matching detect_* definition.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# arch branches in aead_cpu_detect
m = re.search(r'\baead_cpu_detect\s*\([^)]*\)\s*\{', s)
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
called = re.findall(r'(aead_detect_\w+)\s*\(\s*features\s*\)', body)
print('detect calls in aead_cpu_detect: %d' % len(called))
print('  %s' % called)

# definitions in file
defs = re.findall(r'\b(aead_detect_\w+)\s*\([^)]*\)\s*\{', s)
print('detect definitions in aead_cpu.c: %d' % len(defs))
print('  %s' % defs)

missing = [c for c in called if c not in defs]
print('called but not defined here: %s' % (missing or 'none'))

# check declarations in headers
hdr_dir = os.path.join(ROOT, 'src/core')
hdrs = []
for f in os.listdir(hdr_dir):
    if f.endswith('.h'):
        hs = io.open(os.path.join(hdr_dir, f), encoding='utf-8', errors='replace').read()
        for mm in re.finditer(r'\b(aead_detect_\w+)\s*\(', hs):
            hdrs.append((mm.group(1), f))
print('detect declarations in src/core headers: %d' % len(hdrs))
for name, f in sorted(set(hdrs)):
    print('  %-24s %s' % (name, f))

