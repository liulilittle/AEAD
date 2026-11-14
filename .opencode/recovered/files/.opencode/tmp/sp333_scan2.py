#!/usr/bin/env python3
# SP333: what does check-missing.sh check?  Find the logic.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'scripts/check-missing.sh')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('=== logic ===')
for i, l in enumerate(s.splitlines(), 1):
    print('  %4d: %s' % (i, l.rstrip()[:110]))

