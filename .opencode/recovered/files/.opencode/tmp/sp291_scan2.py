#!/usr/bin/env python3
# SP291: check-doc-structs.py's blocks() only matches ```lang\n...``` -- a
# block with content on the fence line is missed.  Check the docs.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
same = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'```([a-zA-Z]*)([^\n]*)\n', t):
            if m.group(2).strip():
                same.append((os.path.relpath(os.path.join(dirpath, fn), ROOT),
                             m.group(0)[:50]))
print('=== fences with content on the same line: %d ===' % len(same))
for rel, s in same[:10]:
    print('  %-40s %s' % (rel, s))

