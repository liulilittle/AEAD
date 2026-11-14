#!/usr/bin/env python3
# SP311: find the test file that tests aead_memeq / aead_ct_is_zero_u32.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'tests/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'aead_memeq' in s or 'ct_is_zero' in s or 'memeq' in s:
        print('=== %s ===' % os.path.relpath(p, ROOT))
        for i, line in enumerate(s.splitlines()):
            if 'memeq' in line.lower() or 'ct_is_zero' in line:
                print('  %4d: %s' % (i + 1, line.strip()[:90]))

