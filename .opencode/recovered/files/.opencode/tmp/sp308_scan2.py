#!/usr/bin/env python3
# SP308: find a key judgement to mutate.  Look at test_constant_time and the
# functions it tests.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'tests/*.c')):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'constant_time' in s.lower():
        print('=== %s ===' % os.path.basename(p))
        for i, line in enumerate(s.splitlines()):
            if 'constant_time' in line.lower() or 'ct_' in line.lower():
                print('  %4d: %s' % (i + 1, line.strip()[:90]))

