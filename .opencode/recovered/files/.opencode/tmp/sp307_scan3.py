#!/usr/bin/env python3
# SP307: the earlier regex matched the .c prefix of .cpp.  Re-check with a
# boundary-aware pattern.
import io, os, re
ROOT = '/mnt/f/AEAD'
refs = set()
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'docs')):
    for f in filenames:
        if not f.endswith('.md'):
            continue
        p = os.path.join(dirpath, f)
        t = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'(snippet_[a-z0-9_]+\.(?:c|cpp))\b', t):
            refs.add(m.group(1))
sd = os.path.join(ROOT, 'docs/snippets')
present = set(os.listdir(sd)) if os.path.isdir(sd) else set()
missing = refs - present
print('referenced: %d' % len(refs))
print('present: %d' % len(present))
print('referenced but missing: %d' % len(missing))
for m in sorted(missing):
    print('  ' + m)

