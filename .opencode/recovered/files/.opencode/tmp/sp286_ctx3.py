#!/usr/bin/env python3
# SP286: print wider context for the 21 uncovered functions.
import io
cases = [
    ('src/aead/aead_modes_internal.h', 337, 350),
    ('src/arm/aead_arm_byteslice.h', 20, 62),
    ('src/arm/aead_arm_byteslice.h', 62, 92),
    ('src/arm/aead_arm_ghash_internal.h', 25, 60),
    ('src/core/aead_atomic.h', 1, 80),
    ('src/core/aead_internal.h', 78, 100),
    ('src/x86/aead_ghash_vp_internal.h', 1, 45),
    ('src/x86/aead_ghash_vp_internal.h', 180, 200),
    ('src/x86/aead_ghash_vp_internal.h', 278, 295),
    ('src/x86/aead_ghash_vp_internal.h', 400, 415),
    ('src/x86/aria_gfni_body.inc', 45, 56),
    ('src/x86/seed_gfni_body.inc', 74, 95),
]
for fn, a, b in cases:
    lines = io.open('/mnt/f/AEAD/' + fn, encoding='utf-8', errors='replace').read().splitlines()
    print('=== %s lines %d..%d ===' % (fn, a, b))
    for i in range(a - 1, min(b, len(lines))):
        print('%5d: %s' % (i + 1, lines[i][:95]))
    print()

