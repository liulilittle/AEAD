#!/usr/bin/env python3
# SP267: struct field comments must be on the SAME LINE as the field.
# The codebase convention (verified across include/aead) is a trailing comment
# on the field's line.  A comment on its own line inside a struct is either
# detached (a drift waiting to happen) or documents the whole struct.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

FIELD = re.compile(
    r'^[ \t]*(?:(?P<type>[A-Za-z_][A-Za-z0-9_]*)\s+)?(?P<ptr>\*?\s*)?(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

detached = []
total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(t):
        body = m.group(2)
        # Any comment line that is NOT on a field line is detached.
        field_lines = set()
        for mm in FIELD.finditer(body):
            line_start = body.rfind('\n', 0, mm.start()) + 1
            field_lines.add(body[line_start:mm.end()].strip())
        for line in body.splitlines():
            s = line.strip()
            if '/*' in s and s not in field_lines and not s.startswith('/* ---'):
                detached.append((fn, m.group(3), s[:70]))
        total += 1

print('=== structs scanned: %d ===' % total)
print('=== detached comment lines inside structs: %d ===' % len(detached))
for fn, st, s in detached:
    print('  %-22s %-28s %s' % (fn, st, s))

