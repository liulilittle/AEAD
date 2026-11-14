#!/usr/bin/env python3
# SP292: find the dispatcher in oracle-diff.sh.
import io, re
p = '/mnt/f/AEAD/scripts/oracle-diff.sh'
txt = io.open(p, encoding='utf-8', errors='replace').read()
for m in re.finditer(r'case\s+"?\$\{?1[^"]*\}?"?\s+in', txt):
    print(repr(txt[m.start():m.start() + 400]))
    print('---')
# also look for '--jobs' anywhere
for i, line in enumerate(txt.splitlines()):
    if '--jobs' in line or 'jobs' in line.lower():
        print('%4d: %s' % (i + 1, line.strip()[:90]))

