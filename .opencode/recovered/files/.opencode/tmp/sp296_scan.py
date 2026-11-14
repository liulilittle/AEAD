#!/usr/bin/env python3
# SP296: check-doc-signatures.py's DECL and DECL_STAR may BOTH match the same
# declaration, double-counting it.  Check the real tree for declarations
# matched by both patterns.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-signatures.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DECL = g.DECL
DECL_STAR = g.DECL_STAR
both = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = g.strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read())
    names_decl = set(m.group(2) for m in DECL.finditer(text))
    names_star = set(m.group(2) for m in DECL_STAR.finditer(text))
    overlap = names_decl & names_star
    if overlap:
        both.append((fn, sorted(overlap)))
print('=== declarations matched by BOTH DECL and DECL_STAR: %d ===' % len(both))
for fn, names in both[:10]:
    print('  %-22s %s' % (fn, names))

