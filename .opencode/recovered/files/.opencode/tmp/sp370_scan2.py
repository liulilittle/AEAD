#!/usr/bin/env python3
# SP370: corrected call-site inventory + SCOPE coverage check.
import io, os, re
ROOT = '/mnt/f/AEAD'
# collect all note_use lines with file:line
calls = []
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'aead_backend_note_use' not in s:
            continue
        for i, line in enumerate(s.splitlines(), 1):
            if 'aead_backend_note_use' in line and '(' in line:
                rel = p.replace(ROOT + '/', '')
                calls.append((rel, i, line.strip()))
print('total note_use call sites: %d' % len(calls))
print()
# group by file
from collections import defaultdict
byfile = defaultdict(list)
for rel, i, line in calls:
    byfile[rel].append((i, line))
for rel in sorted(byfile):
    print('%s (%d):' % (rel, len(byfile[rel])))
    for i, line in byfile[rel]:
        print('  %5d: %s' % (i, line))
print()
# SCOPE claim: block, ChaCha20, Poly1305, CMAC/GHASH/POLYVAL, XTS
scope_files = {
    'block': ['aead_block_api.c', 'aead_dispatch.c'],
    'chacha20': ['aead_chacha20.c'],
    'poly1305': ['aead_poly1305.c'],
    'cmac/ghash/polyval': ['aead_mac_api.c'],
    'xts': ['aead_xts.c'],
}
print('=== SCOPE coverage ===')
for prim, files in scope_files.items():
    n = sum(len(byfile.get('src/' + f if not f.startswith('src/') else f, [])) for f in files)
    print('  %-18s %d calls in %s' % (prim, n, files))

