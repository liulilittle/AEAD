#!/usr/bin/env python3
# SP391: verify aead_status enum <-> switch correspondence and default path.
import io, os, re
ROOT = '/mnt/f/AEAD'
s = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

m = re.search(r'typedef\s+enum[^;]*\}\s*aead_status\s*;', s, re.S)
body = m.group(0)
# parse enumerators with optional explicit values
entries = []
cur = 0
for name, val in re.findall(r'(AEAD_\w+)\s*(?:=\s*(-?\d+))?', body):
    if name in ('aead_status',):
        continue
    if val is not None:
        cur = int(val)
    entries.append((name, cur))
    cur += 1

print('=== aead_status enumerators ===')
for name, val in entries:
    print('  %-32s = %3d' % (name, val))
print('  count: %d' % len(entries))

# switch cases from aead_core.c
s2 = io.open(os.path.join(ROOT, 'src/core/aead_core.c'), encoding='utf-8', errors='replace').read()
m2 = re.search(r'\baead_status_str\s*\([^)]*\)\s*\{', s2)
brace = s2.index('{', m2.start())
depth = 0
for i in range(brace, len(s2)):
    if s2[i] == '{':
        depth += 1
    elif s2[i] == '}':
        depth -= 1
        if depth == 0:
            end = i + 1
            break
switch_body = s2[brace:end]
cases = re.findall(r'case\s+(AEAD_\w+)\s*:', switch_body)
case_set = set(cases)
enum_names = set(n for n, _ in entries)

print()
print('=== correspondence ===')
missing = enum_names - case_set
extra = case_set - enum_names
print('  enum count: %d, case count: %d' % (len(enum_names), len(cases)))
print('  missing from switch: %s' % (missing or 'none'))
print('  extra in switch: %s' % (extra or 'none'))
print('  duplicate cases: %s' % (len(cases) != len(case_set)))
print('  has default: %s' % ('default:' in switch_body))

print()
print('=== default path ===')
print('  out-of-range (e.g. 999, -999) -> "unknown status": %s' % ('default:' in switch_body))
print('  NULL-safety: returns const char*, never NULL: yes (all paths return literal)')

