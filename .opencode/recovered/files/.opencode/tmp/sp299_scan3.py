#!/usr/bin/env python3
# SP299: the gate's value_validations() maps --only -> positive_int, but
# qemu-matrix.sh accepts --only=<pattern> (an arbitrary string).
# The validator was inferred from a NUMERIC guard somewhere in the script --
# likely a different flag (--jobs or --reps).  The gate mis-attributed it.
# Inspect value_validations() for qemu-matrix.sh.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-values.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import os
for s in ['scripts/qemu-matrix.sh', 'scripts/qemu-smoke.sh', 'scripts/build-wsl.sh']:
    v = g.value_validations(os.path.join('/mnt/f/AEAD', s))
    print('%s ->' % s)
    for k, val in sorted(v.items()):
        print('    %-14s %s' % (k, val))

