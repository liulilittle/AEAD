#!/usr/bin/env python3
# SP300: verify the gate now sees the ./scripts/ invocations.
import importlib.util, re, io, os
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-commands.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
seen = set()
for path in g.documented_files():
    txt = g.strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
    for m in re.finditer(r'(?:\bbash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', txt):
        seen.add(m.group(1))
print('scripts the gate sees: %d' % len(seen))
for s in sorted(seen):
    print('  ' + s)

