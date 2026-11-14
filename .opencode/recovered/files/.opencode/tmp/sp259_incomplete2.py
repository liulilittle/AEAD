#!/usr/bin/env python3
# SP259: a doc that inlines MOST of a small macro group must inline ALL of it.
#
# Refinement over the naive version: `AEAD_` matches 364 macros, so "inlines
# one, misses 363" is not drift.  The signal is a SMALL group (3..12 members)
# where the doc inlines a strict majority but not all -- e.g. 4 of 7
# AEAD_TLS_HS_MILESTONE_* (the SP248 drift).
import os, re, io

ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
INC = os.path.join(ROOT, 'include/aead')

GROUP_MIN, GROUP_MAX = 3, 12


def header_macro_groups():
    groups = {}
    for f in sorted(os.listdir(INC)):
        if not f.endswith('.h'):
            continue
        txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
        txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
        for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt):
            name = m.group(1)
            parts = name.split('_')
            for i in range(1, len(parts)):
                prefix = '_'.join(parts[:i]) + '_'
                groups.setdefault(prefix, set()).add(name)
    return {p: s for p, s in groups.items() if GROUP_MIN <= len(s) <= GROUP_MAX}


def doc_blocks(path):
    txt = io.open(path, encoding='utf-8', errors='replace').read()
    blocks = []
    lines = txt.split('\n')
    i = 0
    while i < len(lines):
        m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
        if m:
            fence, info = m.group(1), m.group(2)
            body = []
            i += 1
            while i < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[i]):
                body.append(lines[i])
                i += 1
            blocks.append((info, '\n'.join(body)))
        i += 1
    return blocks


groups = header_macro_groups()
print('small macro groups (3..12): %d' % len(groups))

drift = 0
for f in sorted(os.listdir(D)):
    if not f.endswith('.en.md'):
        continue
    for k, (info, body) in enumerate(doc_blocks(os.path.join(D, f))):
        if info.lower() not in ('c', 'cpp', 'h', ''):
            continue
        defined = set(re.findall(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', body))
        seen = set()
        for name in defined:
            parts = name.split('_')
            for i in range(1, len(parts)):
                prefix = '_'.join(parts[:i]) + '_'
                if prefix not in groups or prefix in seen:
                    continue
                seen.add(prefix)
                members = groups[prefix]
                have = len(members & defined)
                missing = members - defined
                # a strict majority inlined but not all -> stale subset
                if have >= 2 and have * 2 > len(members) and missing:
                    drift += 1
                    print('INCOMPLETE %s block %d: %s (%d of %d)'
                          % (f, k, prefix, have, len(members)))
                    print('    missing: %s' % sorted(missing)[:6])

print()
print('total incomplete groups: %d' % drift)

