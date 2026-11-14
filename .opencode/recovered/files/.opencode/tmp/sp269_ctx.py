#!/usr/bin/env python3
import io, os

ROOT = '/mnt/f/AEAD'
checks = [
    ('include/aead/aead_aead.h', 139),
    ('include/aead/aead_aead.h', 530),
    ('include/aead/aead_cpu.h', 182),
    ('include/aead/aead_digest.h', 61),
    ('include/aead/aead_digest.h', 104),
    ('include/aead/aead_kdf.h', 40),
    ('include/aead/aead_modes.h', 158),
]
for rel, ln in checks:
    lines = io.open(os.path.join(ROOT, rel), encoding='utf-8',
                    errors='replace').read().splitlines()
    print('=== %s:%d ===' % (rel, ln))
    for i in range(max(0, ln - 5), min(len(lines), ln + 1)):
        print('  %4d: %s' % (i + 1, lines[i][:80]))
    print()

