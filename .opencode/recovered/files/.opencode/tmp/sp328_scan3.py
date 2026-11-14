#!/usr/bin/env python3
# SP328: is AEAD_BUILD_ASYNC=ON in the main build?  Are async examples built?
import io, os, re
ROOT = '/mnt/f/AEAD'
cache = os.path.join(ROOT, 'build/wsl-release-native/CMakeCache.txt')
if os.path.isfile(cache):
    s = io.open(cache, encoding='utf-8', errors='replace').read()
    for line in s.splitlines():
        if 'AEAD_BUILD_ASYNC' in line:
            print('  ' + line.strip())
# are async example binaries present?
print()
print('=== async example binaries ===')
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'build/wsl-release-native')):
    for f in filenames:
        if 'async' in f and (f.startswith('async_') or 'example' in f):
            print('  ' + os.path.relpath(os.path.join(dirpath, f), ROOT))

