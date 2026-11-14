#!/usr/bin/env python3
# SP324: search all source for STATUS_DEPRECATED usage (including aead_tls.c).
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'src/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'STATUS_DEPRECATED' in s:
        print('=== %s ===' % os.path.relpath(p, ROOT))
        for i, line in enumerate(s.splitlines()):
            if 'STATUS_DEPRECATED' in line or 'STATUS_DISCOURAGED' in line:
                print('  %4d: %s' % (i + 1, line.strip()[:95]))

