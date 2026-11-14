#!/usr/bin/env python3
# SP299: the source is correct.  But MUTANT C gives positive_int.
# The mutation replaces "if vals and not negation:" -> "if vals:".
# With vals={"''"} and no negation check, `if vals:` -> enum {''}.
# Unless the token loop in the MUTANT still has the negation check!
# The mutation only changes the `if vals` line -- the token loop still has
# `if tok == "''" ... negation = True; continue` -> tok="''" -> continue
# -> vals stays EMPTY -> `if vals:` false -> falls to numeric guard.
# THAT'S IT: the token loop's negation check runs regardless of the `if vals`
# line.  MUTANT C only removes the `not negation` guard, but the token loop
# already skips "''".  So the negation logic is in the TOKEN LOOP, not the
# `if vals` line.  MUTANT C is a no-op for this case.
# The real mutant should remove the token-loop negation check.
import io, os
ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-values.py')
orig = io.open(G, encoding='utf-8', newline='').read()
# MUTANT C': remove the token-loop negation check
mut = orig.replace(
    "                    if tok == \"''\" or tok.startswith('!') or tok.startswith('[!'):\n"
    "                        negation = True\n"
    "                        continue\n", "")
assert mut != orig, 'anchor C2 not found'
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
import importlib.util
spec = importlib.util.spec_from_file_location('gm', G)
gm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gm)
v = gm.value_validations('/mnt/f/AEAD/.opencode/tmp/sp299-selftest/scripts/b.sh')
print('MUTANT C2: b.sh --jobs =', v.get('--jobs'))
print('  --jobs 4 legal?', gm.value_ok('4', v.get('--jobs')))
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

