#!/usr/bin/env python3
# SP309: find the exact test that exercises aead_ct_is_zero_u32.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'tests/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'ct_is_zero' in s or 'ct_eq' in s:
        print('=== %s ===' % os.path.relpath(p, ROOT))
        for i, line in enumerate(s.splitlines()):
            if 'ct_is_zero' in line or 'ct_eq' in line:
                print('  %4d: %s' % (i + 1, line.strip()[:90]))

