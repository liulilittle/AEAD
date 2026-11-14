#!/usr/bin/env python3
# SP363: audit aead_cpu_supports coverage + aead_cpu_pick_best order.
import io, os, re
ROOT = '/mnt/f/AEAD'
cpu = io.open(os.path.join(ROOT, 'src/core/aead_cpu.c'), encoding='utf-8', errors='replace').read()
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

# enum backends
eb = re.search(r'typedef enum aead_backend\s*\{(.*?)\}\s*aead_backend;', hdr, re.S)
enum = re.findall(r'(AEAD_BACKEND_\w+)\s*=\s*(-?\d+)', eb.group(1))
print('enum backends: %d' % len(enum))
for n, v in enum:
    print('  %-28s = %s' % (n, v))

# aead_cpu_supports cases
sup = re.search(r'aead_cpu_supports\(uint32_t features, aead_backend backend\)\s*\{(.*?)\n\}', cpu, re.S)
cases = re.findall(r'case\s+(AEAD_BACKEND_\w+)\s*:', sup.group(1))
has_def = 'default:' in sup.group(1)
print()
print('aead_cpu_supports cases: %d (default=%s)' % (len(cases), has_def))
real = [n for n, v in enum if not n.endswith('_COUNT')]
missing = [n for n in real if n not in cases]
extra = [c for c in cases if c not in real]
dupes = [c for c in set(cases) if cases.count(c) > 1]
print('missing: %s' % missing)
print('extra: %s' % extra)
print('dupes: %s' % dupes)

# pick_best order
pb = re.search(r'aead_cpu_pick_best.*?order\[\]\s*=\s*\{(.*?)\};', cpu, re.S)
order = re.findall(r'(AEAD_BACKEND_\w+)', pb.group(1))
print()
print('pick_best order (%d): %s' % (len(order), order))
not_in_order = [n for n in real if n not in order]
print('enum backends NOT in pick_best order: %s' % not_in_order)
dupes2 = [c for c in set(order) if order.count(c) > 1]
print('order dupes: %s' % dupes2)

