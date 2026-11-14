#!/usr/bin/env python3
# SP271: which directive classes sit between an AEAD_API declaration and its
# family comment in include/aead?
import io, os, re

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;')

DIRECTIVE = re.compile(r'^\s*#\s*(\w+)')

classes = {}
for fn in sorted(os.listdir(INC)):
    if not fn.endswith(('.h', '.hpp')):
        continue
    p = os.path.join(INC, fn)
    lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    for idx, line in enumerate(lines):
        if not DECL.match(line):
            continue
        j = idx - 1
        while j >= 0:
            m = DIRECTIVE.match(lines[j])
            if m:
                classes[m.group(1)] = classes.get(m.group(1), 0) + 1
                j -= 1
                continue
            break

print('=== directives directly above AEAD_API declarations ===')
for k, v in sorted(classes.items(), key=lambda x: -x[1]):
    print('  %-12s %d' % (k, v))

