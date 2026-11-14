#!/usr/bin/env python3
# SP299: MUTANT C survives on the real tree because no DOCUMENTED --jobs value
# exists (build-wsl.sh --jobs is never documented).  The negation-pattern
# recognition is only exercised by the selftest's b.sh --jobs 4.
# Why does the selftest not kill it?  Check what the gate reports for b.sh.
import importlib.util, os, tempfile, io
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-values.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
fix = '/mnt/f/AEAD/.opencode/tmp/sp299-selftest'
v = g.value_validations(os.path.join(fix, 'scripts/b.sh'))
print('b.sh validators:', v)
print('--jobs 4 legal?', g.value_ok('4', v.get('--jobs')))

