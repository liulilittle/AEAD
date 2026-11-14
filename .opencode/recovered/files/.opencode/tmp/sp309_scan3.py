#!/usr/bin/env python3
# SP309: find which test names exist and pick a fast one.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
# list test names from CTestTestfile
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build/wsl-release-native')):
    if 'CTestTestfile.cmake' in filenames:
        p = os.path.join(dirpath, 'CTestTestfile.cmake')
        s = io.open(p, encoding='utf-8', errors='replace').read()
        names = re.findall(r'^add_test\(([a-z0-9_]+)', s, re.M)
        if names:
            print('=== %s (%d tests) ===' % (os.path.relpath(dirpath, ROOT), len(names)))
            for n in names[:20]:
                print('  ' + n)
            break

