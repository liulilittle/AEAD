#!/usr/bin/env python3
import io, os, re

ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs/api')

TYPEDEF = re.compile(r'typedef\s+([^;{}]+?)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;', re.S)

names = set()
for fn in sorted(os.listdir(DOCS)):
    if not fn.endswith('.en.md'):
        continue
    t = io.open(os.path.join(DOCS, fn), encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S):
        for tm in TYPEDEF.finditer(m.group(1)):
            names.add(tm.group(2))

print('doc typedef names (%d):' % len(names))
for n in sorted(names):
    print('  %s' % n)

# Compare against grep of ctx_owner lines
import subprocess
r = subprocess.run(['grep', '-rh', 'typedef ctx_owner', DOCS], capture_output=True, text=True)
print()
print('grep ctx_owner lines: %d' % len([l for l in r.stdout.splitlines() if l.strip()]))

