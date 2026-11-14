#!/usr/bin/env python3
# SP330: what does test_aead_siv.c cover?  List its AEAD_TEST cases.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'tests/aead/test_aead_siv.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('=== AEAD_TEST cases in test_aead_siv.c ===')
for m in re.finditer(r'^AEAD_TEST\(([^)]+)\)', s, re.M):
    print('  ' + m.group(1))
print()
print('=== comments mentioning error/edge ===')
for i, l in enumerate(s.splitlines(), 1):
    if re.search(r'(ERR_|invalid|empty|truncat|null|boundary|wrong)', l, re.I):
        print('  %4d: %s' % (i, l.strip()[:100]))

