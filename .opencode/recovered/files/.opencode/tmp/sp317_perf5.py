#!/usr/bin/env python3
# SP317: find the perf-floor report the build actually uses (the one with the
# staleness marker and performance rows).
import io, os, glob

ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'build/**/*.md'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'perf' in os.path.basename(p).lower() and ('floor' in s.lower() or 'headroom' in s.lower()):
        lines = [l for l in s.splitlines() if l.strip()]
        if lines and ('RESULT' in s or 'PASS' in s or 'FAIL' in s):
            print('=== %s (%d lines) ===' % (os.path.relpath(p, ROOT), len(lines)))
            for l in lines[:4]:
                print('  ' + l[:100])
            print()

