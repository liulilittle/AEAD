#!/usr/bin/env python3
# SP300: check-doc-commands.py line 56 uses r'\b(?:bash|\./)\s*(scripts/...)'
# -- the same \b-blocks-./ defect as SP298.
import importlib.util, re
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-commands.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import io, os
ROOT = '/mnt/f/AEAD'
# count scripts the gate sees
seen = set()
for path in g.documented_files():
    txt = g.strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
    for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)', txt):
        seen.add(m.group(1))
print('scripts the gate sees: %d' % len(seen))
for s in sorted(seen):
    print('  ' + s)
# and the ./scripts/ occurrences it misses
print()
print('=== ./scripts/ occurrences in docs ===')
for path in g.documented_files():
    txt = io.open(path, encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'\./scripts/[A-Za-z0-9_.-]+\.sh', txt):
        print('  %-44s %s' % (os.path.relpath(path, ROOT), m.group(0)))

