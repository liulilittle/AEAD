#!/usr/bin/env python3
# SP299: with the negation check, tok="''" -> negation=True, vals stays empty
# -> falls through to numeric guard -> positive_int.  Correct.
# With MUTANT C (if vals:), tok="''" -> vals.add("''") -> enum {''}.
# But scan12 said MUTANT C gives positive_int!  Contradiction.
# Unless the mutation didn't apply.  Check the actual mutant text.
import io, os
ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-values.py')
orig = io.open(G, encoding='utf-8', newline='').read()
mut = orig.replace("            if vals and not negation:\n", "            if vals:\n")
print('mutation applied:', mut != orig)
i = mut.find('if vals')
print(repr(mut[i-40:i+40]))
io.open(G, 'w', encoding='utf-8', newline='').write(mut)
# now import and check
import importlib.util
spec = importlib.util.spec_from_file_location('gm', G)
gm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gm)
v = gm.value_validations('/mnt/f/AEAD/.opencode/tmp/sp299-selftest/scripts/b.sh')
print('MUTANT C: b.sh --jobs =', v.get('--jobs'))
io.open(G, 'w', encoding='utf-8', newline='').write(orig)

