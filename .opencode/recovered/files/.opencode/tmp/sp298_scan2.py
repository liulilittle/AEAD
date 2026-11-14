#!/usr/bin/env python3
# SP298: info strings are only '', 'c', 'cpp' -> all pass the filter.  No gap.
# Next: check-doc-macro-values.py's doc_blocks() matches the CLOSING fence as
# `^\s*FENCE\s*$` -- a closing fence with trailing text is NOT recognized, so
# the block would extend past it.  Check for such fences.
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

