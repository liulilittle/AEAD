#!/usr/bin/env python3
# SP309: list all CTestTestfile.cmake and their test counts.
import io, os, re
ROOT = '/mnt/f/AEAD'
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build/wsl-release-native')):
    if 'CTestTestfile.cmake' in filenames:
        p = os.path.join(dirpath, 'CTestTestfile.cmake')
        s = io.open(p, encoding='utf-8', errors='replace').read()
        names = re.findall(r'^add_test\(([a-z0-9_]+)', s, re.M)
        print('%-50s %d' % (os.path.relpath(dirpath, ROOT), len(names)))

