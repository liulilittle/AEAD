#!/usr/bin/env python3
# SP283: probe check-doc-api-comments.py DECL regex.
# Does it miss AEAD_API declarations with:
#   - a return type containing parentheses (function pointer return)?
#   - a macro between AEAD_API and the type?
#   - a trailing attribute?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;')

missed = []
total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    lines = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read().splitlines()
    for i, line in enumerate(lines):
        if 'AEAD_API' not in line:
            continue
        total += 1
        if not DECL.match(line):
            missed.append((fn, i + 1, line.strip()[:80]))

print('AEAD_API lines: %d' % total)
print('NOT matched by DECL: %d' % len(missed))
for fn, ln, s in missed[:20]:
    print('  %s :: %d :: %s' % (fn, ln, s))

