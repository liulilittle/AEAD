#!/usr/bin/env python3
# SP287: scan all 17 doc gates for the same per-line .match() blind spot
# (a multi-line declaration that the gate cannot see).
import io, os, re

ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')

# Patterns that indicate a per-line declaration match.
pat = re.compile(r'\.match\(.*line\)|\.match\(line\b|for.*enumerate\(lines\)')
hits = []
for fn in sorted(os.listdir(SCRIPTS)):
    if not fn.endswith('.py'):
        continue
    p = os.path.join(SCRIPTS, fn)
    text = io.open(p, encoding='utf-8', errors='replace').read()
    if pat.search(text):
        hits.append(fn)

print('=== gates using per-line .match(): %d ===' % len(hits))
for h in hits:
    print('  ' + h)

