#!/usr/bin/env python3
# SP333: what does floor_tsc_cpb() return in sha512_floor.py?
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'scripts/floor-model/sha512_floor.py')
s = io.open(p, encoding='utf-8', errors='replace').read()
for i, l in enumerate(s.splitlines(), 1):
    if re.search(r'(floor_tsc|return|def )', l):
        print('  %4d: %s' % (i, l.strip()[:110]))

