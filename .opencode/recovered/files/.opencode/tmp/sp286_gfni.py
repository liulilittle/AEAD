#!/usr/bin/env python3
# SP286: inspect the GFNI body helpers -- are they a documented family?
import io
for fn, a, b in [
    ('src/x86/aria_gfni_body.inc', 1, 60),
    ('src/x86/aria_gfni_body.inc', 60, 110),
    ('src/x86/seed_gfni_body.inc', 60, 100),
]:
    lines = io.open('/mnt/f/AEAD/' + fn, encoding='utf-8', errors='replace').read().splitlines()
    print('=== %s lines %d..%d ===' % (fn, a, b))
    for i in range(a - 1, min(b, len(lines))):
        print('%5d: %s' % (i + 1, lines[i][:90]))
    print()

