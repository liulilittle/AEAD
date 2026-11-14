#!/usr/bin/env python3
# SP321: enumerate TLS tests and their version coverage.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
# TLS test files
print('=== TLS test files ===')
for p in glob.glob(os.path.join(ROOT, 'tests/**/*tls*'), recursive=True):
    if p.endswith('.c'):
        print('  ' + os.path.relpath(p, ROOT))
print()
# TLS test names in CTest
print('=== TLS test names ===')
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build/wsl-release-native')):
    if 'CTestTestfile.cmake' in filenames:
        s = io.open(os.path.join(dirpath, 'CTestTestfile.cmake'), encoding='utf-8', errors='replace').read()
        names = re.findall(r'^add_test\(([a-z0-9_]*tls[a-z0-9_]*)', s, re.M)
        if names:
            print('  ' + ', '.join(names))

