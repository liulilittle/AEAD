#!/usr/bin/env python3
# SP333: what does check-text-encoding.py check?  Find the detection logic.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'scripts/check-text-encoding.py')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('=== detection logic ===')
for i, l in enumerate(s.splitlines(), 1):
    if re.search(r'(U\+FFFD|FFFD|replace|utf-8|decode|encoding|FAIL|RESULT)', l):
        print('  %4d: %s' % (i, l.strip()[:110]))

