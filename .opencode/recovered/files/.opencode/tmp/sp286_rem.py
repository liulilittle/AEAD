#!/usr/bin/env python3
# SP286: inspect the 7 remaining uncovered functions' preceding lines.
import io
cases = [
    ('src/arm/aead_arm_byteslice.h', 70, 80),
    ('src/x86/aria_gfni_body.inc', 60, 100),
    ('src/x86/seed_gfni_body.inc', 84, 96),
]
for fn, a, b in cases:
    lines = io.open('/mnt/f/AEAD/' + fn, encoding='utf-8', errors='replace').read().splitlines()
    print('=== %s lines %d..%d ===' % (fn, a, b))
    for i in range(a - 1, min(b, len(lines))):
        print('%5d: %s' % (i + 1, lines[i][:95]))
    print()

