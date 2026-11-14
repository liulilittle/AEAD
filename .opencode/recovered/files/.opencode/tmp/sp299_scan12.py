#!/usr/bin/env python3
# SP299: gate.py HAS the negation check (2 occurrences) -- so the fixture
# gate.py is NOT the mutated source!  Why?
# The selftest does: mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" ...)
# But the mutation test rewrote scripts/check-doc-values.py -- and the selftest
# re-copies it.  The grep shows 2 occurrences of 'negation' in gate.py, meaning
# the copy is the RESTORED version, not the mutant.
# AH: the mutation test writes the mutant, runs run_selftest() (which copies
# the mutant), but the selftest's `sed` may have failed to substitute and the
# gate.py is from a PREVIOUS run (the fixture dir is rm -rf'd each run, so
# gate.py is fresh).  Unless... the selftest runs `python3 "$FIX/gate.py"` and
# the FIX dir is recreated.  The grep ran AFTER the selftest, so gate.py is
# the mutant.  But it has 'negation'!
# Wait -- the mutation is `if vals and not negation:` -> `if vals:`.  The
# mutant still contains the `negation = False` line and the `negation = True`
# line (they're just unused).  So grep 'negation' finds 2 occurrences even in
# the mutant!  My detection method is wrong.
# The real question: does the mutant make --jobs enum {''}?  Test directly.
import io, os, subprocess
ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-values.py')
orig = io.open(G, encoding='utf-8', newline='').read()
mut = orig.replace("            if vals and not negation:\n", "            if vals:\n")
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
# import the mutated gate and check b.sh
import importlib.util
spec = importlib.util.spec_from_file_location('gm', G)
gm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gm)
v = gm.value_validations('/mnt/f/AEAD/.opencode/tmp/sp299-selftest/scripts/b.sh')
print('MUTANT C: b.sh --jobs validator =', v.get('--jobs'))
print('  --jobs 4 legal?', gm.value_ok('4', v.get('--jobs')))
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

