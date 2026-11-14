#!/usr/bin/env python3
# SP289: the phantom 'bytes' typedef is in the header dict but never in a doc
# block -> harmless today.  But it is a latent defect: if a doc ever inlines
# "typedef ... bytes;", the type comparison would compare against comment
# text.  More importantly, the header dict has 17 entries; how many are
# REAL typedefs vs phantom?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
TYPEDEF = re.compile(r'typedef\s+([^;{}]+?)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;', re.S)
names = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read())
    for m in TYPEDEF.finditer(t):
        names.setdefault(m.group(2), []).append((fn, m.group(1).strip()[:50]))
print('=== header typedef names: %d ===' % len(names))
for n, v in sorted(names.items()):
    print('  %-24s %s' % (n, v[0][1]))

