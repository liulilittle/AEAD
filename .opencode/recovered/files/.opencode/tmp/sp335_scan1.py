#!/usr/bin/env python3
# SP335: do the KAT header counts match vectors_index.md's recorded counts?
import io, os, re
ROOT = '/mnt/f/AEAD'
idx = io.open(os.path.join(ROOT, 'tests/vectors/vectors_index.md'), encoding='utf-8', errors='replace').read()
# parse the table: | `kat_x.h` | N | ...
recorded = {}
for m in re.finditer(r'\|\s*`(kat_[a-z0-9_]+\.h)`\s*\|\s*(\d+)\s*\|', idx):
    recorded[m.group(1)] = int(m.group(2))
print('=== recorded in vectors_index.md ===')
for k, v in sorted(recorded.items()):
    print('  %-24s %d' % (k, v))
print()
print('=== actual COUNT macros ===')
for name in sorted(recorded):
    p = os.path.join(ROOT, 'tests/vectors', name)
    s = io.open(p, encoding='utf-8', errors='replace').read()
    m = re.search(r'#define\s+([A-Z0-9_]+_COUNT)\s+(\d+)', s)
    if m:
        actual = int(m.group(2))
        status = 'OK' if actual == recorded[name] else 'MISMATCH'
        print('  %-24s %4d (recorded %4d) %s' % (name, actual, recorded[name], status))
    else:
        print('  %-24s NO COUNT MACRO' % name)

