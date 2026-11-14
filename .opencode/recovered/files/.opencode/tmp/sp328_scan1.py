#!/usr/bin/env python3
# SP328: application-layer examples -- are they compiled/tested?
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== examples/ ===')
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'examples')):
    for f in sorted(filenames):
        print('  ' + os.path.relpath(os.path.join(dirpath, f), ROOT))
print()
# are they referenced in CMake?
print('=== examples in CMakeLists ===')
for p in glob.glob(os.path.join(ROOT, '**/CMakeLists.txt'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'example' in s.lower():
        print('  ' + os.path.relpath(p, ROOT))

