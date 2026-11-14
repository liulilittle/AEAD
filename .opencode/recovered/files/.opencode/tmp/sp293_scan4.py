#!/usr/bin/env python3
# SP293: the gate maps 29 value-flags.  Compare with the Usage-declared
# value-flags from check-doc-args.py (SP292).  Any value-flag declared in
# Usage but NOT in the gate's validators is a coverage gap.
import importlib.util
def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m
av = load('av', '/mnt/f/AEAD/scripts/check-doc-args.py')
vv = load('vv', '/mnt/f/AEAD/scripts/check-doc-values.py')
import os
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')
gaps = []
for fn in sorted(os.listdir(SCRIPTS)):
    if not fn.endswith('.sh'):
        continue
    p = os.path.join(SCRIPTS, fn)
    declared, found = av.usage_declared_args(p)
    if not found:
        continue
    validators = vv.value_validations(p)
    # declared value-flags: those with a value placeholder
    txt = open(p, encoding='utf-8', errors='replace').read()
    # find flags followed by a placeholder in Usage
    for d in declared:
        if d.endswith('=*'):
            continue
        # does the Usage line show a value after the flag?
        for line in txt.splitlines():
            if 'Usage:' in line or line.strip().startswith('#'):
                if d in line and re.search(re.escape(d) + r'\s+\[?<', line):
                    if d not in validators:
                        gaps.append((fn, d, sorted(validators.keys())))
                    break
print('=== value-flags declared in Usage but not validated: %d ===' % len(gaps))
for fn, d, have in gaps[:20]:
    print('  %-30s %-16s have=%s' % (fn, d, have[:6]))
import re

