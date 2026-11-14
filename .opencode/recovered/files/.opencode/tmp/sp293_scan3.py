#!/usr/bin/env python3
# SP293: check-doc-values.py's value_validations() builds flag_to_var from
# the FIRST dispatcher's `case "$1"` branches that consume a value.  But a
# script may have a `case "$1"` with a flag whose value is read via `$2`
# (not `${1}` after shift) -- the gate's consumes rule requires both `shift`
# and `${1`.  Check whether any value-taking flag is missed.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-values.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import os
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')
# For each script, list flags the gate maps to a validator.
for fn in sorted(os.listdir(SCRIPTS)):
    if not fn.endswith('.sh'):
        continue
    p = os.path.join(SCRIPTS, fn)
    v = g.value_validations(p)
    if v:
        print('%-32s %s' % (fn, sorted(v.keys())))

