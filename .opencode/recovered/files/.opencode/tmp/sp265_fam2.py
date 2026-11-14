#!/usr/bin/env python3
import io, os, re
from collections import defaultdict

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

DEFINE = re.compile(r'#define\s+([A-Z][A-Z0-9_]*)\s+(.+?)\s*(?:/\*|$)', re.M)

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in DEFINE.finditer(t):
        hdr[m.group(1)] = (fn, m.group(2).strip())

doc = set()
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8',
                    errors='replace').read()
        for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S):
            for dm in DEFINE.finditer(m.group(1)):
                doc.add(dm.group(1))

# Per-header-file families: group by (file, prefix-before-last-underscore).
fam = defaultdict(list)
for n, (fn, v) in hdr.items():
    prefix = n.rsplit('_', 1)[0] + '_'
    fam[(fn, prefix)].append(n)

for (fn, prefix), members in sorted(fam.items()):
    if len(members) < 3:
        continue
    shown = sorted(m for m in members if m in doc)
    miss = sorted(m for m in members if m not in doc)
    print('%-24s %-28s %2d members  shown=%2d missing=%2d' % (
        fn, prefix, len(members), len(shown), len(miss)))
    if shown and miss:
        print('    shown:   %s' % shown)
        print('    missing: %s' % miss)

