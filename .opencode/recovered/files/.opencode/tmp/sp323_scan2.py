#!/usr/bin/env python3
# SP323: find tests for aead_tls_suite_status.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'tests/**/*.c'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'suite_status' in s or 'DEPRECATED' in s or 'DISCOURAGED' in s:
        print('=== %s ===' % os.path.relpath(p, ROOT))
        for i, line in enumerate(s.splitlines()):
            if 'suite_status' in line or 'DEPRECATED' in line or 'DISCOURAGED' in line:
                print('  %4d: %s' % (i + 1, line.strip()[:95]))

