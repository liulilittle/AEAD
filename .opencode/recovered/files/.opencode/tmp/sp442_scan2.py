#!/usr/bin/env python3
# SP442b: extract full status enum + verify switch coverage.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'include/aead/aead_common.h')
s = io.open(p, encoding='utf-8', errors='replace').read()

# find status enum block
m = re.search(r'typedef\s+enum\s*\{(.*?)\}\s*aead_status\s*;', s, re.S)
if m:
    block = m.group(1)
    statuses = re.findall(r'(AEAD_\w+)\s*=\s*(\d+)', block)
    print('=== aead_status enum (%d) ===' % len(statuses))
    for i, (n, v) in enumerate(statuses):
        print('%2d. %-32s = %s' % (i, n, v))
else:
    # try without typedef
    statuses = re.findall(r'(AEAD_(?:OK|ERR_\w+))\s*=\s*(\d+)', s)
    print('=== status constants (%d) ===' % len(statuses))
    for i, (n, v) in enumerate(statuses):
        print('%2d. %-32s = %s' % (i, n, v))

# switch cases
p2 = os.path.join(ROOT, 'src/core/aead_core.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
m2 = re.search(r'\baead_status_str\s*\([^)]*\)\s*\{(.*?)\n\}', s2, re.S)
cases = re.findall(r'case\s+(AEAD_\w+):', m2.group(1)) if m2 else []
print()
print('=== switch cases (%d) ===' % len(cases))
for c in cases:
    print('  %s' % c)

if statuses:
    names = [n for n, v in statuses]
    missing = [n for n in names if n not in cases]
    print()
    print('missing from switch: %s' % (missing if missing else 'NONE'))

