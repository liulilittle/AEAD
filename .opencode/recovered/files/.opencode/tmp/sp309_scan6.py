#!/usr/bin/env python3
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'build/wsl-release-native/tests/aead/CTestTestfile.cmake')
s = io.open(p, encoding='utf-8', errors='replace').read()
names = re.findall(r'^add_test\(([a-z0-9_]+)', s, re.M)
print('=== tests/aead (%d) ===' % len(names))
for n in names:
    print('  ' + n)

