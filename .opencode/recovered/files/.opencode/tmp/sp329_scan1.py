#!/usr/bin/env python3
# SP329: D-492 analysis -- is the ctest RESOURCE_LOCK observable? Can it be used by the matrix?
import io, os, re
ROOT = '/mnt/f/AEAD'
print('=== RESOURCE_LOCK in tests/ ===')
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'tests')):
    for f in filenames:
        if f == 'CMakeLists.txt':
            p = os.path.join(dirpath, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            for m in re.finditer(r'.*RESOURCE_LOCK.*', s):
                print('  %s:%d: %s' % (os.path.relpath(p, ROOT), s[:m.start()].count('\n')+1, m.group(0).strip()[:100]))
print()
print('=== qemu-matrix.sh RESOURCE_LOCK / lock / flock ===')
p = os.path.join(ROOT, 'scripts/qemu-matrix.sh')
if os.path.isfile(p):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'.*(RESOURCE_LOCK|flock|lock).*', s, re.I):
        line_no = s[:m.start()].count('\n') + 1
        print('  %d: %s' % (line_no, m.group(0).strip()[:100]))

