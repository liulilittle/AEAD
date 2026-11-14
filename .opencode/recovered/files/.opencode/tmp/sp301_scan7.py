#!/usr/bin/env python3
# SP301: check-doc-gates.sh lists 17 gates.  Does build-all.sh invoke it?
# And are there doc gates NOT in the list (e.g. check-doc-snippets.sh)?
import io, os, re
ROOT = '/mnt/f/AEAD'
s = io.open(os.path.join(ROOT, 'scripts/build-all.sh'), encoding='utf-8', errors='replace').read()
for i, line in enumerate(s.splitlines()):
    if 'doc-gates' in line or 'check-doc' in line or 'documentation' in line.lower():
        print('%4d: %s' % (i + 1, line.strip()[:100]))
print()
# all check-doc-* scripts vs the GATES list
gates = ['check-macro-shifts.py', 'check-internal-comments.py',
         'check-doc-api-comments.py', 'check-doc-field-comments.py',
         'check-doc-enum-comments.py', 'check-doc-orphans.py',
         'check-doc-typedefs.py', 'check-doc-enums.py', 'check-doc-structs.py',
         'check-doc-signatures.py', 'check-doc-pair-consistency.py',
         'check-doc-args.py', 'check-doc-values.py', 'check-doc-commands.py',
         'check-doc-macro-values.py', 'check-doc-macro-usage.py',
         'check-header-self-containment.sh']
all_doc = sorted(f for f in os.listdir(os.path.join(ROOT, 'scripts'))
                 if f.startswith('check-doc-') or f.startswith('check-internal-')
                 or f.startswith('check-macro-'))
print('=== scripts not in GATES list ===')
for f in all_doc:
    if f not in gates:
        print('  ' + f)

