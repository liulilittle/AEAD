#!/usr/bin/env python3
# SP343: find assignments whose RHS is a command substitution containing a pipe.
import io, os, glob, re
ROOT = '/mnt/f/AEAD'
hits = []
pat = re.compile(r'^\s*([A-Za-z_][A-Za-z0-9_]*)=(\$\(.*\|.*\))\s*$')
for p in glob.glob(os.path.join(ROOT, 'scripts', '**', '*.sh'), recursive=True):
    lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    for i, l in enumerate(lines):
        if pat.match(l):
            hits.append((os.path.relpath(p, ROOT), i + 1, l.strip()[:100]))
print('hits: %d' % len(hits))
for h in hits:
    print('  %s:%d  %s' % h)

