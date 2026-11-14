#!/usr/bin/env python3
# SP328: check the async-usability ctest test list and whether pq_slhdsa exists.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'build/async-usability/CTestTestfile.cmake')
if not os.path.isfile(p):
    # search subdirs
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build/async-usability')):
        if 'CTestTestfile.cmake' in filenames:
            s = io.open(os.path.join(dirpath, 'CTestTestfile.cmake'), encoding='utf-8', errors='replace').read()
            names = re.findall(r'^add_test\(([a-z0-9_]+)', s, re.M)
            if 'pq_slhdsa' in names:
                print('found in ' + os.path.relpath(dirpath, ROOT))
                break
else:
    s = io.open(p, encoding='utf-8', errors='replace').read()
    names = re.findall(r'^add_test\(([a-z0-9_]+)', s, re.M)
    print('tests: %d' % len(names))
    print('pq_slhdsa present: %s' % ('pq_slhdsa' in names))

