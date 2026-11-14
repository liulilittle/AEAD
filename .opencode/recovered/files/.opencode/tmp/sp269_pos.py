#!/usr/bin/env python3
# Positive control for sp269_inv2: a comment separated from a declaration
# by a blank line must be detected.
import io, os, re

DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)?[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;')

fixture = '''/* This comment describes the function below. */

int aead_demo_fn(int x);

/* This one is attached. */
int aead_demo_fn2(int y);
'''

lines = fixture.splitlines()
i = 0
found = []
while i < len(lines):
    s = lines[i].strip()
    if s.startswith('/*'):
        j = i
        while j < len(lines) and '*/' not in lines[j]:
            j += 1
        k = j + 1
        gap = 0
        while k < len(lines) and lines[k].strip() == '':
            gap += 1
            k += 1
        if gap > 0 and k < len(lines) and DECL.match(lines[k]):
            found.append((i + 1, gap, lines[k].strip()[:40]))
        i = j + 1
    else:
        i += 1

print('detected %d detached comment(s):' % len(found))
for ln, gap, decl in found:
    print('  line %d gap=%d -> %s' % (ln, gap, decl))
assert len(found) == 1, 'positive control failed'
print('POSITIVE CONTROL: PASS')

