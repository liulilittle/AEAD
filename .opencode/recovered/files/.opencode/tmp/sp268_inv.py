#!/usr/bin/env python3
# SP268: enum member comments must be on the member's own line.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

# An enum member line: NAME [= value] [,] [/* comment */]
MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*,?\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

detached = []
total = 0
members_total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(t):
        body = m.group(2)
        total += 1
        member_lines = set()
        for mm in MEMBER.finditer(body):
            members_total += 1
            if mm.group('comment'):
                member_lines.add(body.count('\n', 0, mm.start()))
        for ln, line in enumerate(body.splitlines()):
            if '/*' in line and ln not in member_lines:
                detached.append((fn, m.group(3), line.strip()[:70]))

print('=== enums scanned: %d, members: %d ===' % (total, members_total))
print('=== comment lines NOT on a member line: %d ===' % len(detached))
for fn, st, s in detached:
    print('  %-22s %-28s %s' % (fn, st, s))

