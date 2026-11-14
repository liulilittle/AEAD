#!/usr/bin/env python3
# SP311: find tests for aead_ct_memcmp.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'tests/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'aead_ct_memcmp' in s:
        print('=== %s ===' % os.path.relpath(p, ROOT))
        for i, line in enumerate(s.splitlines()):
            if 'ct_memcmp' in line:
                print('  %4d: %s' % (i + 1, line.strip()[:90]))

