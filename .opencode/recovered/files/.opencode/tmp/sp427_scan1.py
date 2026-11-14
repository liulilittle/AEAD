#!/usr/bin/env python3
# SP427: locate AEAD_*_TABLE macro definitions and their arch guards.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# find all AEAD_*_TABLE definitions with surrounding context
for m in re.finditer(r'#\s*define\s+(AEAD_\w+_TABLE)\b', s):
    name = m.group(1)
    line = s[:m.start()].count('\n') + 1
    # capture the full define (may span lines with backslash)
    start = m.start()
    end = s.find('\n', m.end())
    while end != -1 and s[end - 1] == '\\':
        end = s.find('\n', end + 1)
    print('%-24s :%-5d %s' % (name, line, s[start:end].replace('\n', ' ')[:100]))

print()
print('=== #if guards around each define ===')
lines = s.split('\n')
for i, ln in enumerate(lines):
    if re.search(r'#\s*define\s+AEAD_\w+_TABLE\b', ln):
        # walk back to nearest #if
        for j in range(i, max(i - 15, 0), -1):
            if re.search(r'#\s*if', lines[j]):
                print('  %-24s guarded by %s (line %d)' % (
                    re.search(r'(AEAD_\w+_TABLE)', ln).group(1),
                    lines[j].strip(), j + 1))
                break

