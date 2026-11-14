#!/usr/bin/env python3
# SP286: inspect the 21 uncovered functions' preceding lines to see whether
# they are genuine gaps or a walk-back artifact.
import io
cases = [
    ('src/aead/aead_modes_internal.h', 349),
    ('src/arm/aead_arm_byteslice.h', 58),
    ('src/arm/aead_arm_byteslice.h', 73),
    ('src/arm/aead_arm_byteslice.h', 88),
    ('src/arm/aead_arm_ghash_internal.h', 55),
    ('src/core/aead_atomic.h', 59),
    ('src/core/aead_atomic.h', 71),
    ('src/core/aead_internal.h', 88),
    ('src/x86/aead_ghash_vp_internal.h', 34),
    ('src/x86/aead_ghash_vp_internal.h', 40),
    ('src/x86/aead_ghash_vp_internal.h', 191),
    ('src/x86/aead_ghash_vp_internal.h', 289),
    ('src/x86/aead_ghash_vp_internal.h', 410),
    ('src/x86/aria_gfni_body.inc', 53),
    ('src/x86/aria_gfni_body.inc', 62),
    ('src/x86/aria_gfni_body.inc', 71),
    ('src/x86/aria_gfni_body.inc', 77),
    ('src/x86/aria_gfni_body.inc', 83),
    ('src/x86/aria_gfni_body.inc', 92),
    ('src/x86/seed_gfni_body.inc', 84),
    ('src/x86/seed_gfni_body.inc', 90),
]
for fn, ln in cases:
    lines = io.open('/mnt/f/AEAD/' + fn, encoding='utf-8', errors='replace').read().splitlines()
    print('=== %s : %d ===' % (fn, ln))
    for i in range(max(0, ln - 4), min(len(lines), ln + 2)):
        print('%5d: %s' % (i + 1, lines[i][:95]))
    print()

