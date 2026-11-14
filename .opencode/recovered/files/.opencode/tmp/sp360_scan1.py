#!/usr/bin/env python3
# SP360: verify aead_status_str switch covers every aead_status enum value.
import io, os, re
ROOT = '/mnt/f/AEAD'
# enum values from header
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()
enum_block = re.search(r'typedef enum aead_status\s*\{(.*?)\}\s*aead_status;', hdr, re.S)
enum_vals = re.findall(r'(AEAD_\w+)\s*=\s*(-?\d+)', enum_block.group(1))
print('enum values: %d' % len(enum_vals))
for n, v in enum_vals:
    print('  %-32s = %s' % (n, v))
# switch cases from implementation
core = io.open(os.path.join(ROOT, 'src/core/aead_core.c'), encoding='utf-8', errors='replace').read()
sw = re.search(r'aead_status_str\(aead_status status\)\s*\{(.*?)\n\}', core, re.S)
cases = re.findall(r'case\s+(AEAD_\w+)\s*:', sw.group(1))
has_default = 'default:' in sw.group(1)
print()
print('switch cases: %d (default: %s)' % (len(cases), has_default))
missing = [n for n, v in enum_vals if n not in cases]
extra = [c for c in cases if c not in [n for n, v in enum_vals]]
print('missing from switch: %d %s' % (len(missing), missing))
print('extra in switch (not in enum): %d %s' % (len(extra), extra))
# duplicates
dupes = [c for c in set(cases) if cases.count(c) > 1]
print('duplicate cases: %d %s' % (len(dupes), dupes))

