#!/usr/bin/env python3
# SP267: struct field comments must be on the SAME LINE as the field.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

# A field line: [type words] [*] name [array] ; [optional trailing comment]
FIELD = re.compile(
    r'^[ \t]*(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

detached = []
total = 0
fields_total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(t):
        body = m.group(2)
        field_comment_lines = set()
        for mm in FIELD.finditer(body):
            fields_total += 1
            if mm.group('comment'):
                field_comment_lines.add(body.count('\n', 0, mm.start()))
        for ln, line in enumerate(body.splitlines()):
            if '/*' in line and ln not in field_comment_lines:
                detached.append((fn, m.group(3), line.strip()[:70]))
        total += 1

print('=== structs scanned: %d, fields: %d ===' % (total, fields_total))
print('=== comment lines NOT on a field line: %d ===' % len(detached))
for fn, st, s in detached:
    print('  %-22s %-28s %s' % (fn, st, s))

