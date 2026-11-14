#!/usr/bin/env python3
import os

ROOT = '/mnt/f/AEAD'
for t in ['build-bench', 'build/async-usability-off', 'build/install-consume',
          'build/wsl-release-native-shipped']:
    lt = os.path.join(ROOT, t, 'Testing/Temporary/LastTest.log')
    print('=== %s ===' % t)
    print(repr(open(lt, errors='replace').read()[:200]))
    print()

# Does build-bench have a CTestTestfile anywhere (maybe in a subproject)?
p = os.path.join(ROOT, 'build-bench')
hits = []
for dirpath, dirnames, filenames in os.walk(p):
    if 'CTestTestfile.cmake' in filenames:
        hits.append(dirpath)
print('build-bench CTestTestfile hits: %s' % hits)
print('build-bench top-level entries: %s' % sorted(os.listdir(p))[:20])

