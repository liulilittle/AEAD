#!/usr/bin/env python3
# SP290: the "closing fences with trailing text" probe is WRONG: it matched
# the OPENING fence of the NEXT block (```c).  The real check: a closing
# fence line that has text after it.  Redo.
import io, os, re
ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
issues = []
for f in sorted(os.listdir(D)):
    if not f.endswith('.md'):
        continue
    lines = io.open(os.path.join(D, f), encoding='utf-8', errors='replace').read().split('\n')
    in_block = False
    fence = None
    for i, line in enumerate(lines):
        if not in_block:
            m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', line)
            if m:
                in_block = True
                fence = m.group(1)
        else:
            if re.match(r'^\s*' + re.escape(fence) + r'\s*$', line):
                in_block = False
            elif re.match(r'^\s*' + re.escape(fence) + r'\s*\S', line):
                issues.append((f, i + 1, line.strip()[:50]))
print('=== closing fences with trailing text: %d ===' % len(issues))
for f, ln, s in issues[:10]:
    print('  %-30s %-5d %s' % (f, ln, s))

