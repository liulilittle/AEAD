#!/usr/bin/env python3
# SP259: public macros that are defined but used NOWHERE outside their header.
import os, re, io

ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')

# Collect all macro definitions.
defs = {}
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
    for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]*)', txt):
        name = m.group(1)
        if name.endswith('_H'):
            continue
        defs.setdefault(name, []).append((f, m.group(2).strip()[:50]))

# Collect all usage: src/, tests/, bench/, docs/
usage = {}
for base in ['src', 'tests', 'bench', 'docs']:
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
        for fn in filenames:
            if not fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md')):
                continue
            p = os.path.join(dirpath, fn)
            try:
                t = io.open(p, encoding='utf-8', errors='replace').read()
            except Exception:
                continue
            for name in defs:
                if re.search(r'\b%s\b' % re.escape(name), t):
                    usage.setdefault(name, set()).add(os.path.relpath(p, ROOT))

unused = []
for name, where in sorted(defs.items()):
    hdr = where[0][0]
    used_elsewhere = [p for p in usage.get(name, set())
                      if os.path.basename(p) != hdr]
    if not used_elsewhere:
        unused.append((name, hdr, where[0][1]))

print('=== public macros used nowhere outside their own header: %d ===' % len(unused))
for name, hdr, val in unused:
    print('  %-40s %-22s %s' % (name, hdr, val[:40]))

