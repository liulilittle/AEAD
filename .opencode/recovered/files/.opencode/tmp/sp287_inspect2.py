#!/usr/bin/env python3
# SP287: the regex matched but printed nothing -- inspect the raw lines.
import io, os, re
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')
for fn in ('check-doc-enum-comments.py', 'check-doc-args.py'):
    p = os.path.join(SCRIPTS, fn)
    text = io.open(p, encoding='utf-8', errors='replace').read()
    lines = text.splitlines()
    print('=== %s ===' % fn)
    for i, line in enumerate(lines):
        if '.match(' in line and ('line' in line or 'lines' in line):
            print('%5d: %s' % (i + 1, line.strip()[:110]))
    print()

