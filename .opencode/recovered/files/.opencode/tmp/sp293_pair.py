#!/usr/bin/env python3
# SP293: check-doc-pair-consistency.py's differing verification (SP279).
# Blind spots:
#  (1) The whitelist is keyed by stem; a whitelist entry for a pair that no
#      longer differs is stale (extra = wl - differing) -- verified.
#  (2) A whitelist entry whose stem has no pair is silently ignored?
#  (3) The comparison strips comments -- a block whose CODE differs only in
#      whitespace is considered identical.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
# (2) whitelist stems vs actual pairs
pairs = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in sorted(filenames):
        if fn.endswith('.en.md'):
            pairs.append(os.path.relpath(os.path.join(dirpath, fn), ROOT)[:-6])
print('=== en/zh pairs: %d ===' % len(pairs))
# load the gate's whitelist
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-pair-consistency.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
wl = getattr(g, 'WHITELIST', {})
print('=== whitelist entries: %d ===' % len(wl))
for k in sorted(wl):
    print('  %-50s %s' % (k, sorted(wl[k])[:3] if isinstance(wl[k], (set, list, tuple)) else wl[k]))

