#!/usr/bin/env python3
# SP298: the gate sees only 4 scripts; 5 ./scripts/ forms are NOT seen.
# Why?  The regex (?:bash|\./)\s*(scripts/...) -- for './scripts/build-all.sh',
# the '\./' matches '.', then '\s*' matches nothing, then 'scripts/...' must
# match 'scripts/build-all.sh' -- but the text is './scripts/build-all.sh',
# so after '\./' the remaining is 'scripts/build-all.sh'.  That should match!
# Unless the docs write 'cd /mnt/f/AEAD && ./scripts/...' and the regex is
# applied to a line where the preceding 'bash' or './' is not adjacent.
# Inspect one occurrence.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'.{0,20}\./scripts/build-all\.sh.{0,10}', t):
            print('%s :: %r' % (os.path.relpath(os.path.join(dirpath, fn), ROOT), m.group(0)))

