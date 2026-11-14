#!/usr/bin/env python3
# SP319: enumerate the primitives perf-floor-gate.sh supports.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'scripts/perf-floor-gate.sh')
s = io.open(p, encoding='utf-8', errors='replace').read()
# find the primitive list / case branches
for m in re.finditer(r'--primitives\)|PRIMITIVES|primitive', s):
    i = m.start()
    print('--- at %d ---' % i)
    print(s[max(0, i - 100):i + 400])
    print()
    break

