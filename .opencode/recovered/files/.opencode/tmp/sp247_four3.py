#!/usr/bin/env python3
import os, re

ROOT = '/mnt/f/AEAD'
# Does build-bench's cache enable testing?
for t in ['build-bench', 'build/async-usability-off', 'build/install-consume',
          'build/wsl-release-native-shipped']:
    cache = os.path.join(ROOT, t, 'CMakeCache.txt')
    txt = open(cache, errors='replace').read()
    keys = re.findall(r'^(\w*TEST\w*|\w*BENCH\w*):', txt, re.M)
    print('%-32s cache keys: %s' % (t, keys[:8]))

# Does the repo's CMakeLists guard tests behind an option that these trees lack?
p = os.path.join(ROOT, 'CMakeLists.txt')
txt = open(p, errors='replace').read()
for m in re.finditer(r'(enable_testing|BUILD_TESTING|include\(CTest\)|add_subdirectory\(tests)[^\n]*', txt):
    line_no = txt[:m.start()].count('\n') + 1
    print('CMakeLists.txt:%d: %s' % (line_no, m.group(0).strip()))

