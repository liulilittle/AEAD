#!/usr/bin/env python3
# SP299: numeric guard matched (line 72).  But the enum branch comes FIRST in
# value_validations(), so --jobs gets enum {''} and never reaches the numeric
# guard.  The gate should prefer a numeric guard when the case body is a
# negation pattern (''|*[!0-9]*), not an enumeration of legal values.
# Confirm: does the gate report --jobs 4 as illegal?
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-values.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import os
v = g.value_validations(os.path.join('/mnt/f/AEAD', 'scripts/build-wsl.sh'))
print('--jobs validator:', v.get('--jobs'))
print('--jobs 4 legal?', g.value_ok('4', v.get('--jobs')))
print('--jobs 16 legal?', g.value_ok('16', v.get('--jobs')))

