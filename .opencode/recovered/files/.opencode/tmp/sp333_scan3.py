#!/usr/bin/env python3
# SP333: what does check-floor-model.py check?  Find the floor values.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'scripts/check-floor-model.py')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('=== floors ===')
for i, l in enumerate(s.splitlines(), 1):
    if re.search(r'(floor|model|CHECK|gate|PASS|FAIL)', l, re.I):
        print('  %4d: %s' % (i, l.strip()[:110]))

