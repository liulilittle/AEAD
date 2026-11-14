#!/usr/bin/env python3
# SP391c: parse aead_status enum from known line range.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'include/aead/aead_common.h')
lines = io.open(p, encoding='utf-8', errors='replace').read().split('\n')

# find the line with 'typedef enum' immediately preceding AEAD_OK
start = None
for i, ln in enumerate(lines):
    if 'AEAD_OK' in ln and '=' in ln:
        # walk back to typedef enum
        for j in range(i, max(i - 10, 0), -1):
            if 'typedef enum' in lines[j]:
                start = j
                break
        break
# find closing '} aead_status;'
end = None
for i in range(start, min(start + 60, len(lines))):
    if 'aead_status' in lines[i] and '}' in lines[i]:
        end = i
        break

print('enum lines %d..%d' % (start + 1, end + 1))
entries = []
cur = 0
for i in range(start, end + 1):
    m = re.search(r'(AEAD_\w+)\s*(?:=\s*(-?\d+))?', lines[i])
    if not m:
        continue
    name = m.group(1)
    if name == 'aead_status':
        continue
    val = m.group(2)
    if val is not None:
        cur = int(val)
    entries.append((name, cur))
    cur += 1

for name, val in entries:
    print('  %-32s = %3d' % (name, val))
print('  count: %d' % len(entries))

# switch cases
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
            end2 = i + 1
            break
switch_body = s2[brace:end2]
cases = re.findall(r'case\s+(AEAD_\w+)\s*:', switch_body)
case_set = set(cases)
enum_names = set(n for n, _ in entries)

print()
print('=== correspondence ===')
print('  enum count: %d, case count: %d' % (len(enum_names), len(cases)))
print('  missing from switch: %s' % (enum_names - case_set or 'none'))
print('  extra in switch: %s' % (case_set - enum_names or 'none'))
print('  duplicate cases: %s' % (len(cases) != len(case_set)))
print('  has default: %s' % ('default:' in switch_body))

