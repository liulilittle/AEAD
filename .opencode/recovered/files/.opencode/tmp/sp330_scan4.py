#!/usr/bin/env python3
# SP330: what does test_aead_any.c cover (cross-mode)?
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'tests/aead/test_aead_any.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
print('=== AEAD_TEST cases ===')
for m in re.finditer(r'^AEAD_TEST\(([^)]+)\)', s, re.M):
    print('  ' + m.group(1))
print()
print('=== mode mentions ===')
for m in re.finditer(r'.*(gcm|ccm|eax|ocb|siv|gcm_siv|chacha).*', s, re.I):
    line_no = s[:m.start()].count('\n') + 1
    print('  %4d: %s' % (line_no, m.group(0).strip()[:100]))

