#!/usr/bin/env python3
# SP334: KAT generator consistency -- gen-kats.py vs tests/vectors/.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'scripts/gen-kats.py')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('=== gen-kats.py (%d lines) ===' % (s.count('\n') + 1))
for i, l in enumerate(s.splitlines(), 1):
    if re.search(r'(kat_|vectors|header|output|write|COUNT|def |class )', l):
        print('  %4d: %s' % (i, l.strip()[:110]))

