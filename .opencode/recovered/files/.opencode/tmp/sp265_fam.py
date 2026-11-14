#!/usr/bin/env python3
# SP265: macro-family completeness — when docs inline one member of a family,
# do they show the whole family?
import io, os, re
from collections import defaultdict

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

DEFINE = re.compile(r'#define\s+([A-Z][A-Z0-9_]*)\s+(.+?)\s*(?:/\*|$)', re.M)

hdr = set()
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in DEFINE.finditer(t):
        hdr.add(m.group(1))

# Group header macros into families by their longest common prefix ending in '_'.
fam = defaultdict(set)
for n in hdr:
    parts = n.split('_')
    if len(parts) >= 2:
        prefix = '_'.join(parts[:-1]) + '_'
        fam[prefix].add(n)

# Only families with >= 3 members are meaningful.
families = {p: s for p, s in fam.items() if len(s) >= 3}
print('=== header families (>=3 members): %d ===' % len(families))
for p in sorted(families)[:10]:
    print('  %-28s %d members' % (p, len(families[p])))

# Which families appear in docs, and how completely?
doc = defaultdict(set)
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8',
                    errors='replace').read()
        for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S):
            for dm in DEFINE.finditer(m.group(1)):
                doc[dm.group(1)].add(os.path.relpath(os.path.join(dirpath, fn), ROOT))

partial = []
for prefix, members in sorted(families.items()):
    shown = sorted(m for m in members if m in doc)
    if not shown:
        continue
    if len(shown) < len(members):
        partial.append((prefix, shown, sorted(members - set(shown))))

print()
print('=== families partially shown in docs: %d ===' % len(partial))
for prefix, shown, missing in partial:
    print('  %s' % prefix)
    print('    shown:  %s' % shown)
    print('    missing: %s' % missing)

