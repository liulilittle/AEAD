#!/usr/bin/env python3
# SP328: check if examples are built and tested.
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== examples/CMakeLists.txt ===')
p = os.path.join(ROOT, 'examples/CMakeLists.txt')
if os.path.isfile(p):
    print(io.open(p, encoding='utf-8', errors='replace').read()[:1500])
print()
print('=== is examples/ built in the main tree? ===')
main = io.open(os.path.join(ROOT, 'CMakeLists.txt'), encoding='utf-8', errors='replace').read()
for m in re.finditer(r'.*example.*', main, re.I):
    print('  ' + m.group(0).strip()[:100])

