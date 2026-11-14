#!/usr/bin/env python3
import os, subprocess

ROOT = '/mnt/f/AEAD'
for t in ['build/verify-isa-flags', 'build/verify-isa-flags-sp213',
          'build/verify-isa-flags-sp213-clang', 'build/verify-isa-flags-sp214']:
    nested = os.path.join(ROOT, t, 'empty/build')
    has_cache = os.path.isfile(os.path.join(nested, 'CMakeCache.txt'))
    has_ctest = os.path.isfile(os.path.join(nested, 'CTestTestfile.cmake'))
    lt = os.path.join(nested, 'Testing/Temporary/LastTest.log')
    print('%-34s nested CMakeCache=%-5s CTestTestfile=%-5s LastTest=%s' %
          (t, has_cache, has_ctest, os.path.getsize(lt) if os.path.isfile(lt) else 'NONE'))

print()
print('=== is any nested tree in the gate log? ===')
log = open(os.path.join(ROOT, 'build/tree-coverage.log'), errors='replace').read()
for line in log.splitlines():
    if 'verify-isa-flags' in line or 'empty' in line:
        print('  ' + line[:110])
print('  (none above = gate does not see them)')

