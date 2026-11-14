#!/usr/bin/env python3
# SP332: check if these are independent gates (no inbound refs) and whether
# they have ever been run (look for logs / outputs).
import io, os, glob, re
ROOT = '/mnt/f/AEAD'
cands = [
    'scripts/check-text-encoding.py',
    'scripts/isa-kernel-census.py',
    'scripts/isa-dead-kernel.py',
    'scripts/check-missing.sh',
    'scripts/digest-ship-check.sh',
    'scripts/tls1011-interop.sh',
    'scripts/tls12-psk-interop.sh',
]
for s in cands:
    p = os.path.join(ROOT, s)
    txt = io.open(p, encoding='utf-8', errors='replace').read()
    # first 10 lines
    head = '\n'.join(txt.splitlines()[:10])
    print('=== %s ===' % s)
    print(head[:400])
    print()

