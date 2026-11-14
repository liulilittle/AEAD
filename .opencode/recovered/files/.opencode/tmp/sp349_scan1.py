#!/usr/bin/env python3
# SP349: audit every aead_tag_equal call site for polarity consistency.
# Contract (aead_common.c:29): returns 0 when equal, 1 when different.
# A call site must REJECT when the return is NON-ZERO (different).
import io, os, re
ROOT = '/mnt/f/AEAD'
sites = [
    ('src/aead/aead_aegis.c', 1210),
    ('src/aead/aead_ascon.c', 394),
    ('src/aead/aead_ccm.c', 590),
    ('src/aead/aead_ccp.c', 688),
    ('src/aead/aead_eax.c', 425),
    ('src/aead/aead_gcm.c', 797),
    ('src/aead/aead_gcm_siv.c', 663),
    ('src/aead/aead_ocb.c', 856),
    ('src/aead/aead_siv.c', 711),
]
for path, ln in sites:
    p = os.path.join(ROOT, path)
    lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    print('=== %s:%d ===' % (path, ln))
    for i in range(max(0, ln - 4), min(len(lines), ln + 4)):
        marker = '>>' if i + 1 == ln else '  '
        print('  %s %4d: %s' % (marker, i + 1, lines[i].rstrip()[:100]))
    print()

