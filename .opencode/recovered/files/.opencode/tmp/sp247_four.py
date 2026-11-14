#!/usr/bin/env python3
# SP247: the gate reports 36 trees; 4 configured candidates lack CTestTestfile.cmake.
# Determine whether each genuinely has no tests, or whether it is a gate blind spot.
import os, re, subprocess

ROOT = '/mnt/f/AEAD'
B = os.path.join(ROOT, 'build')

targets = ['build-bench', 'build/async-usability-off', 'build/install-consume',
           'build/wsl-release-native-shipped']

for t in targets:
    p = os.path.join(ROOT, t)
    cache = os.path.join(p, 'CMakeCache.txt')
    print('=== %s ===' % t)
    print('  CMakeCache.txt: %s' % os.path.isfile(cache))
    # find CTestTestfile.cmake anywhere under the tree (may be in a subdir)
    found = []
    for dirpath, dirnames, filenames in os.walk(p):
        dirnames[:] = [d for d in dirnames if d != 'CMakeFiles']
        if 'CTestTestfile.cmake' in filenames:
            found.append(os.path.relpath(dirpath, ROOT))
    print('  CTestTestfile.cmake at: %s' % (found if found else 'NONE'))
    # does the cache say tests are enabled?
    if os.path.isfile(cache):
        txt = open(cache, errors='replace').read()
        m = re.search(r'BUILD_TESTING:STRING=(\w+)', txt)
        print('  BUILD_TESTING=%s' % (m.group(1) if m else '(unset)'))
    # does the tree have a Testing/ dir with a LastTest.log?
    lt = os.path.join(p, 'Testing/Temporary/LastTest.log')
    print('  LastTest.log: %s (%d bytes)' % (os.path.isfile(lt),
          os.path.getsize(lt) if os.path.isfile(lt) else -1))
    print()

