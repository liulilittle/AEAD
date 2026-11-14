#!/usr/bin/env python3
# SP259: the second half of the check SP248 found by hand -- a doc that inlines
# a GROUP of related macros must inline ALL of them, not a stale subset.
# Drift 2 was exactly this: en inlined 4 AEAD_TLS_HS_MILESTONE_* while the
# header had 7.
import os, re, io

ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
INC = os.path.join(ROOT, 'include/aead')


def header_macro_groups():
    """Map a macro prefix -> set of full names, for the public headers.

    A group is the set of macros sharing a prefix ending in '_'.
    """
    groups = {}
    for f in sorted(os.listdir(INC)):
        if not f.endswith('.h'):
            continue
        txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
        txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
        for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt):
            name = m.group(1)
            # find the longest prefix ending in _ that has siblings
            parts = name.split('_')
            for i in range(1, len(parts)):
                prefix = '_'.join(parts[:i]) + '_'
                groups.setdefault(prefix, set()).add(name)
    # keep only prefixes with >= 3 members (real groups, not coincidence)
    return {p: s for p, s in groups.items() if len(s) >= 3}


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
print('macro groups (>=3 members): %d' % len(groups))

drift = 0
for f in sorted(os.listdir(D)):
    if not f.endswith('.en.md'):
        continue
    for k, (info, body) in enumerate(doc_blocks(os.path.join(D, f))):
        if info.lower() not in ('c', 'cpp', 'h', ''):
            continue
        defined = set(re.findall(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', body))
        for name in defined:
            parts = name.split('_')
            for i in range(1, len(parts)):
                prefix = '_'.join(parts[:i]) + '_'
                if prefix not in groups:
                    continue
                hdr_members = groups[prefix]
                missing = hdr_members - defined
                if missing:
                    drift += 1
                    print('INCOMPLETE %s block %d: prefix %s' % (f, k, prefix))
                    print('    doc defines : %d of %d' % (len(hdr_members & defined), len(hdr_members)))
                    print('    missing      : %s' % sorted(missing)[:6])

print()
print('total incomplete groups: %d' % drift)

