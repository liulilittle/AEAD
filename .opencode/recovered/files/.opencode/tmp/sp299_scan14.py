#!/usr/bin/env python3
# SP299: the case block IS found.  The token loop:
#   line = "''|*[!0-9]*) echo ..."
#   vm = re.match(r'^([^)]+)\)', line) -> group(1) = "''|*[!0-9]*"
#   split('|') = ["''", "*[!0-9]*"]
#   tok="''": MUTANT C adds it to vals.
# But the result was positive_int.  So maybe the gate's `s = line.strip()`
# and the line starts with spaces -- vm matches after strip.  Fine.
# Let me directly run the MUTANT C token loop.
import re
line = "''|*[!0-9]*) echo \"error: --jobs needs a positive integer\" >&2; exit 2 ;;"
s = line.strip()
vm = re.match(r'^([^)]+)\)', s)
print('vm.group(1):', repr(vm.group(1)))
for tok in vm.group(1).split('|'):
    tok = tok.strip()
    print('  tok=%r' % tok)
    if tok == '' or tok == '*' or tok.startswith('*'):
        print('    -> skipped (empty/star)')
        continue
    if tok == "''" or tok.startswith('!') or tok.startswith('[!'):
        print('    -> NEGATION')
        continue
    print('    -> vals.add')

