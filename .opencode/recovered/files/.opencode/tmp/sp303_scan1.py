#!/usr/bin/env python3
# SP303: find duplicated helper functions across gate scripts (C4-C6).
import io, os, re
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')

# extract top-level function definitions per script
funcs = {}
for f in sorted(os.listdir(SCRIPTS)):
    if not f.endswith('.py'):
        continue
    p = os.path.join(SCRIPTS, f)
    s = io.open(p, encoding='utf-8', errors='replace').read()
    names = re.findall(r'^def\s+([a-z_][a-z0-9_]*)\s*\(', s, re.M)
    funcs[f] = names

# group by function name
from collections import defaultdict
by_name = defaultdict(list)
for f, names in funcs.items():
    for n in names:
        by_name[n].append(f)

print('=== functions defined in 2+ scripts ===')
for n, fs in sorted(by_name.items()):
    if len(fs) > 1:
        print('  %-28s %s' % (n, ', '.join(sorted(fs))))

