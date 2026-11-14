#!/usr/bin/env python3
# SP325: X.509 and TLS integration -- find X.509 tests and their TLS linkage.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== X.509 test files ===')
for p in glob.glob(os.path.join(ROOT, 'tests/**/*x509*'), recursive=True):
    print('  ' + os.path.relpath(p, ROOT))
print()
print('=== X.509 test names ===')
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build/wsl-release-native')):
    if 'CTestTestfile.cmake' in filenames:
        s = io.open(os.path.join(dirpath, 'CTestTestfile.cmake'), encoding='utf-8', errors='replace').read()
        names = re.findall(r'^add_test\(([a-z0-9_]*x509[a-z0-9_]*)', s, re.M)
        if names:
            print('  ' + ', '.join(sorted(set(names))))
            break

