#!/usr/bin/env python3
import os, re

ROOT = '/mnt/f/AEAD'
for t in ['build-bench', 'build/async-usability-off', 'build/install-consume',
          'build/wsl-release-native-shipped', 'build-deliver']:
    cache = os.path.join(ROOT, t, 'CMakeCache.txt')
    txt = open(cache, errors='replace').read()
    vals = {}
    for k in ['AEAD_BUILD_TESTS', 'AEAD_BUILD_BENCH', 'BUILD_TESTING']:
        m = re.search(r'^%s:STRING=(\S+)' % k, txt, re.M)
        vals[k] = m.group(1) if m else '(unset)'
    has = os.path.isfile(os.path.join(ROOT, t, 'CTestTestfile.cmake'))
    print('%-32s CTestTestfile=%-5s %s' % (t, has, vals))

