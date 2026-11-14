#!/usr/bin/env python3
# SP330: is check_kat_coverage.sh wired into the gate set?
import io, os, re
ROOT = '/mnt/f/AEAD'
print('=== scripts/check-doc-gates.sh stages ===')
p = os.path.join(ROOT, 'scripts/check-doc-gates.sh')
if os.path.isfile(p):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    for i, l in enumerate(s.splitlines(), 1):
        if re.search(r'(check_kat|kat_coverage)', l, re.I):
            print('  %4d: %s' % (i, l.strip()[:100]))
print()
print('=== any build-all.sh / gate references to check_kat_coverage ===')
for f in ['build-all.sh', 'scripts/build-all.sh', 'scripts/check-doc-gates.sh']:
    p = os.path.join(ROOT, f)
    if os.path.isfile(p):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'check_kat_coverage' in s:
            print('  %s: YES' % f)
        else:
            print('  %s: no' % f)

