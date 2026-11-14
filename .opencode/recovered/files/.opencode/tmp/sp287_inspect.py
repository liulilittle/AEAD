#!/usr/bin/env python3
# SP287: inspect the two candidate gates for a per-line declaration match
# that could miss multi-line declarations.
import io, os, re

ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')

for fn in ('check-doc-enum-comments.py', 'check-doc-args.py'):
    p = os.path.join(SCRIPTS, fn)
    text = io.open(p, encoding='utf-8', errors='replace').read()
    lines = text.splitlines()
    print('=== %s ===' % fn)
    for i, line in enumerate(lines):
        if re.search(r'\.match\(.*line\)|\.match\(line\b', line):
            print('%5d: %s' % (i + 1, line.strip()[:100]))
    print()

