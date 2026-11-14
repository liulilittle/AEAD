#!/usr/bin/env python3
# SP301: check-doc-snippets.sh is NOT in the GATES list.  Is it run elsewhere
# (CTest)?  And check-doc-gates.sh is the aggregator (correctly not listed).
import io, os, re
ROOT = '/mnt/f/AEAD'
# search CMakeLists for snippets
for p in [os.path.join(ROOT, 'CMakeLists.txt')]:
    if os.path.isfile(p):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for i, line in enumerate(s.splitlines()):
            if 'snippet' in line.lower():
                print('%s:%d: %s' % (os.path.basename(p), i + 1, line.strip()[:100]))
# search tests/ for snippets
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'tests')):
    for f in filenames:
        if f.endswith('.cmake') or f == 'CTestTestfile.cmake':
            p = os.path.join(dirpath, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            if 'snippet' in s.lower():
                print('%s: has snippet' % os.path.relpath(p, ROOT))

