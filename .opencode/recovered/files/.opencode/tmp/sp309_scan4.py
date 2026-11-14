#!/usr/bin/env python3
# SP309: find the tests/ CTestTestfile with the 124 tests.
import io, os, re
ROOT = '/mnt/f/AEAD'
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build/wsl-release-native')):
    if 'CTestTestfile.cmake' in filenames:
        p = os.path.join(dirpath, 'CTestTestfile.cmake')
        s = io.open(p, encoding='utf-8', errors='replace').read()
        names = re.findall(r'^add_test\(([a-z0-9_]+)', s, re.M)
        if len(names) >= 50:
            print('=== %s (%d tests) ===' % (os.path.relpath(dirpath, ROOT), len(names)))
            for n in names[:30]:
                print('  ' + n)
            break

