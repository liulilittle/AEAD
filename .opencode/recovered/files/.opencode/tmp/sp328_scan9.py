#!/usr/bin/env python3
# SP328: find the test definitions in async-usability tree.
import io, os, re
ROOT = '/mnt/f/AEAD'
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build/async-usability')):
    if 'CTestTestfile.cmake' in filenames:
        s = io.open(os.path.join(dirpath, 'CTestTestfile.cmake'), encoding='utf-8', errors='replace').read()
        names = re.findall(r'^add_test\(([a-z0-9_]+)', s, re.M)
        if names:
            print('%-50s %d tests' % (os.path.relpath(dirpath, ROOT), len(names)))
            if 'pq_slhdsa' in names:
                print('   has pq_slhdsa')

