#!/usr/bin/env python3
# SP328: compare build configs of the two trees.
import io, os
ROOT = '/mnt/f/AEAD'
for d in ['build/wsl-release-native', 'build/async-usability']:
    cache = os.path.join(ROOT, d, 'CMakeCache.txt')
    print('=== %s ===' % d)
    if os.path.isfile(cache):
        s = io.open(cache, encoding='utf-8', errors='replace').read()
        for line in s.splitlines():
            if any(k in line for k in ['CMAKE_BUILD_TYPE', 'AEAD_BUILD_ASYNC', 'CMAKE_CXX_FLAGS:', 'CMAKE_C_FLAGS:', 'AEAD_SANITIZE', 'CMAKE_CXX_COMPILER:']):
                print('  ' + line.strip()[:100])
    print()

