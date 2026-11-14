#!/usr/bin/env python3
# SP307: inspect the doc_snippets CTest registration.
import io, os, re
ROOT = '/mnt/f/AEAD'
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build')):
    if 'CTestTestfile.cmake' in filenames:
        p = os.path.join(dirpath, 'CTestTestfile.cmake')
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'doc_snippets' in s:
            for i, line in enumerate(s.splitlines()):
                if 'doc_snippets' in line:
                    print('%s:%d: %s' % (os.path.relpath(p, ROOT), i + 1, line.strip()[:140]))
            break

