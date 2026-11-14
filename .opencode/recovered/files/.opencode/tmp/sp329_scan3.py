#!/usr/bin/env python3
# SP329: is CT_ROUNDS=5 enough under qemu?  Check the negative control's
# margin under qemu (t^2 values printed) vs the 20.25 threshold.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
# find any qemu logs with ct output
for p in glob.glob(os.path.join(ROOT, 'build*', '**', '*.log'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'rounds flagged' in s:
        print('=== %s ===' % os.path.relpath(p, ROOT))
        for line in s.splitlines():
            if 'rounds flagged' in line or 't^2' in line:
                print('  ' + line.strip()[:100])

