#!/usr/bin/env python3
# SP259: group completeness, scoped per header.
#
# The naive version grouped macros by prefix across ALL headers, so
# AEAD_STREAM_ matched AEAD_STREAM_CTX_* (aead.h) and AEAD_STREAM_ALIGN
# (aead_aead.h) -- different concepts in different headers.  A group must live
# in ONE header.
import os, re, io

ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
INC = os.path.join(ROOT, 'include/aead')

GROUP_MIN, GROUP_MAX = 3, 12


def header_macro_groups():
    """prefix -> set of names, but only within a single header."""
    groups = {}
    for f in sorted(os.listdir(INC)):
        if not f.endswith('.h'):
            continue
        txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
        txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
        names = set(re.findall(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt))
        for name in names:
            parts = name.split('_')
            for i in range(1, len(parts)):
                prefix = '_'.join(parts[:i]) + '_'
                groups.setdefault((prefix, f), set()).add(name)
    out = {}
    for (prefix, f), names in groups.items():
        if GROUP_MIN <= len(names) <= GROUP_MAX:
            out.setdefault(prefix, []).append((f, names))
    return out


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
                if prefix in seen:
                    continue
                seen.add(prefix)
                for hf, members in groups.get(prefix, []):
                    have = len(members & defined)
                    missing = members - defined
                    if have >= 2 and have * 2 > len(members) and missing:
                        drift += 1
                        print('INCOMPLETE %s block %d: %s in %s (%d of %d)'
                              % (f, k, prefix, hf, have, len(members)))
                        print('    missing: %s' % sorted(missing)[:6])

print()
print('total incomplete groups: %d' % drift)

