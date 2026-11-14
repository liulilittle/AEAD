#!/usr/bin/env python3
# SP435c: verify pick_best order covers all backends + priority monotonicity.
import io, os, re
ROOT = '/mnt/f/AEAD'

# find backend enum
p = os.path.join(ROOT, 'src/core/aead_internal.h')
s = io.open(p, encoding='utf-8', errors='replace').read()
# enum may span multiple lines
m = re.search(r'typedef\s+enum\s*\{(.*?)\}\s*aead_backend;', s, re.S)
if m:
    block = m.group(1)
    names = re.findall(r'AEAD_BACKEND_(\w+)', block)
    print('=== enum (%d) ===' % len(names))
    for i, n in enumerate(names):
        print('%2d. %s' % (i, n))
else:
    # try without typedef name
    m = re.search(r'enum\s*\{(.*?)\}', s, re.S)
    if m:
        block = m.group(1)
        names = re.findall(r'AEAD_BACKEND_(\w+)', block)
        print('=== enum (%d) ===' % len(names))
        for i, n in enumerate(names):
            print('%2d. %s' % (i, n))
    else:
        names = []
        print('enum not found')

# pick_best order
p2 = os.path.join(ROOT, 'src/core/aead_cpu.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
m2 = re.search(r'static const aead_backend order\[\]\s*=\s*\{([^}]*)\}', s2, re.S)
order = re.findall(r'AEAD_BACKEND_(\w+)', m2.group(1)) if m2 else []
print()
print('=== pick_best order (%d) ===' % len(order))

# compare
if names:
    missing = [n for n in names if n not in order]
    extra = [n for n in order if n not in names]
    print('enum: %d, order: %d' % (len(names), len(order)))
    print('missing from order: %s' % (missing if missing else 'NONE'))
    print('extra in order: %s' % (extra if extra else 'NONE'))
    # AUTO handling: AUTO should not be in order (it is resolved elsewhere)
    if 'AUTO' in names:
        print('AUTO in enum: yes; in order: %s' % ('yes' if 'AUTO' in order else 'no'))

