#!/usr/bin/env python3
# SP330: does test_camellia.c actually iterate KAT_CAMELLIA_COUNT?
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'tests/soft/test_camellia.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('total lines: %d' % (s.count('\n') + 1))
for i, l in enumerate(s.splitlines(), 1):
    if re.search(r'(KAT_|COUNT|for|loop|vector)', l, re.I):
        print('  %4d: %s' % (i, l.strip()[:100]))

