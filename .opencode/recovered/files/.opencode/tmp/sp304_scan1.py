#!/usr/bin/env python3
# SP304: compare the `blocks` function across check-doc-enums.py,
# check-doc-structs.py, check-doc-typedefs.py (C4-C6 duplication check).
import io, os, re, hashlib
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')

def func_body(s, name):
    m = re.search(r'^def\s+%s\s*\(.*?\n(?:(?:    .*|)\n)*' % re.escape(name), s, re.M)
    return m.group(0) if m else None

bodies = {}
for f in ['check-doc-enums.py', 'check-doc-structs.py', 'check-doc-typedefs.py']:
    s = io.open(os.path.join(SCRIPTS, f), encoding='utf-8', errors='replace').read()
    b = func_body(s, 'blocks')
    h = hashlib.md5(b.encode()).hexdigest()[:8] if b else None
    bodies.setdefault(h, []).append(f)
    print('=== %s (hash %s) ===' % (f, h))
    print(b)
    print()
print('=== summary ===')
for h, fs in bodies.items():
    print('  %-8s %s' % (h, ', '.join(sorted(fs))))
if len(bodies) > 1:
    print('  *** DIVERGENT ***')
else:
    print('  IDENTICAL (duplication)')

