#!/usr/bin/env python3
# SP435d: find backend enum + verify pick_best covers all backends.
import io, os, re
ROOT = '/mnt/f/AEAD'

# search only src/core and src/api headers
cands = []
for d in ['src/core', 'src/api', 'src/aead']:
    dp = os.path.join(ROOT, d)
    if not os.path.isdir(dp):
        continue
    for f in os.listdir(dp):
        if f.endswith('.h'):
            cands.append(os.path.join(dp, f))

enum_names = []
enum_file = None
for p in cands:
    s = io.open(p, encoding='utf-8', errors='replace').read()
    m = re.search(r'typedef\s+enum\s*\{(.*?)\}\s*aead_backend\s*;', s, re.S)
    if m:
        enum_file = p
        block = m.group(1)
        # strip comments
        block = re.sub(r'/\*.*?\*/', '', block, flags=re.S)
        enum_names = re.findall(r'AEAD_BACKEND_(\w+)', block)
        break

print('=== enum file: %s ===' % (enum_file.replace(ROOT + '/', '') if enum_file else 'NOT FOUND'))
print('=== enum (%d) ===' % len(enum_names))
for i, n in enumerate(enum_names):
    print('%2d. %s' % (i, n))

# pick_best order
p2 = os.path.join(ROOT, 'src/core/aead_cpu.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
m2 = re.search(r'static const aead_backend order\[\]\s*=\s*\{([^}]*)\}', s2, re.S)
order = re.findall(r'AEAD_BACKEND_(\w+)', m2.group(1)) if m2 else []
print()
print('=== pick_best order (%d) ===' % len(order))
for i, b in enumerate(order):
    print('%2d. %s' % (i, b))

if enum_names:
    print()
    missing = [n for n in enum_names if n not in order]
    extra = [n for n in order if n not in enum_names]
    print('enum: %d, order: %d' % (len(enum_names), len(order)))
    print('missing from order: %s' % (missing if missing else 'NONE'))
    print('extra in order: %s' % (extra if extra else 'NONE'))
    # AUTO should be in enum but not in order (resolved elsewhere)
    print('AUTO in enum: %s; AUTO in order: %s' % ('AUTO' in enum_names, 'AUTO' in order))
    # every non-AUTO enum member should be in order
    non_auto = [n for n in enum_names if n != 'AUTO']
    miss2 = [n for n in non_auto if n not in order]
    print('non-AUTO missing from order: %s' % (miss2 if miss2 else 'NONE'))

