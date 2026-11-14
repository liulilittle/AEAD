#!/usr/bin/env python3
# SP330: check KAT coverage -- what does check_kat_coverage.sh verify?
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'tests/oracle/check_kat_coverage.sh')
if os.path.isfile(p):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    print('=== check_kat_coverage.sh (%d lines) ===' % (s.count('\n') + 1))
    for i, l in enumerate(s.splitlines(), 1):
        if re.search(r'(KAT|MODE|alg|gcm|ccm|eax|ocb|siv|chacha|sm4)', l, re.I):
            print('  %4d: %s' % (i, l.strip()[:100]))

