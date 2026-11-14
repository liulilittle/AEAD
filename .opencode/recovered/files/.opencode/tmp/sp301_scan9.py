#!/usr/bin/env python3
# SP301: check-doc-snippets.sh is not in GATES and not in CMakeLists.
# Is it registered as a CTest test?  Search all CTestTestfile.cmake.
import io, os
ROOT = '/mnt/f/AEAD'
for dirpath, dirnames, filenames in os.walk(ROOT):
    if 'CTestTestfile.cmake' in filenames:
        p = os.path.join(dirpath, 'CTestTestfile.cmake')
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'snippet' in s.lower():
            print('%s: has snippet' % os.path.relpath(p, ROOT))
            for i, line in enumerate(s.splitlines()):
                if 'snippet' in line.lower():
                    print('  %d: %s' % (i + 1, line.strip()[:110]))
print('done')

