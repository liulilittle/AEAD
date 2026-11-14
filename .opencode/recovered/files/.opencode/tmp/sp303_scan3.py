#!/usr/bin/env python3
# SP303: inspect the 4 strip_comments variants to see if they are semantically
# identical (just formatted differently) or genuinely different.
import io, os, re
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')

def func_body(s, name):
    m = re.search(r'^def\s+%s\s*\(.*?\n(?:(?:    .*|)\n)*' % re.escape(name), s, re.M)
    return m.group(0) if m else None

for f in ['check-doc-args.py', 'check-doc-commands.py', 'check-doc-enums.py',
          'check-doc-signatures.py']:
    s = io.open(os.path.join(SCRIPTS, f), encoding='utf-8', errors='replace').read()
    b = func_body(s, 'strip_comments')
    print('=== %s ===' % f)
    print(b)
    print()

