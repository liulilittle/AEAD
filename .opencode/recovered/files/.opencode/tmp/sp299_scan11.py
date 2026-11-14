#!/usr/bin/env python3
# SP299: b.sh body is ''|*[!0-9]*) -- same as build-wsl.sh.  With MUTANT C,
# tok="''" -> vals.add("''") -> enum {''} -> --jobs 4 rejected -> test 3 FAIL.
# But MUTANT C SURVIVED.  So the selftest's gate.py must not be picking up
# the mutated source!  The selftest copies the gate ONCE at the start:
#   mut=$(sed "s#ROOT = '/mnt/f/AEAD'#ROOT = '$FIX'#" "$ROOT/scripts/check-doc-values.py")
# The mutation test rewrites scripts/check-doc-values.py AFTER the selftest
# has already copied gate.py -- no wait, run_selftest() invokes the selftest
# script which RE-COPIES gate.py each run.  So it should see the mutation.
# Let me trace: does the selftest's gate.py have the negation check?
import io, subprocess, os
ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-values.py')
orig = io.open(G, encoding='utf-8', newline='').read()
mut = orig.replace("            if vals and not negation:\n", "            if vals:\n")
assert mut != orig
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
# run selftest and capture gate.py
r = subprocess.run(['bash', '-c',
    'cd %s && bash .opencode/tmp/sp299_selftest.sh >/dev/null 2>&1; '
    'grep -c "negation" .opencode/tmp/sp299-selftest/gate.py' % ROOT],
    capture_output=True, text=True, timeout=400)
print('negation occurrences in fixture gate.py:', r.stdout.strip())
print('stderr:', r.stderr.strip()[:200])
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

