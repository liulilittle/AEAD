#!/usr/bin/env python3
# SP303: documented_files is IDENTICAL across 3 scripts (hash cdf122e2).
# documented_invocations differs between args and values (expected: values
# checks values, args checks flags). Print documented_files bodies.
import io, os, re
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')

def func_body(s, name):
    m = re.search(r'^def\s+%s\s*\(.*?\n(?:(?:    .*|)\n)*' % re.escape(name), s, re.M)
    return m.group(0) if m else None

for f in ['check-doc-args.py', 'check-doc-commands.py', 'check-doc-values.py']:
    s = io.open(os.path.join(SCRIPTS, f), encoding='utf-8', errors='replace').read()
    b = func_body(s, 'documented_files')
    print('=== %s ===' % f)
    print(b)
    print()

