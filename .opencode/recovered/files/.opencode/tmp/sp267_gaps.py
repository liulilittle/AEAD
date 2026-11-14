#!/usr/bin/env python3
# SP267: struct fields with no comment -- documentation gaps.
# A public struct field with no comment is an undocumented part of the API.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

FIELD = re.compile(
    r'^[ \t]*(?:(?P<type>[A-Za-z_][A-Za-z0-9_]*)\s+)?(?P<ptr>\*?\s*)?(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

gaps = []
total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(t):
        st = m.group(3)
        body = m.group(2)
        for mm in FIELD.finditer(body):
            name, comment = mm.group('name'), mm.group('comment')
            total += 1
            if not comment:
                gaps.append((fn, st, name))

print('=== struct fields total: %d ===' % total)
print('=== fields with NO comment: %d ===' % len(gaps))
for fn, st, name in gaps:
    print('  %-22s %-28s %s' % (fn, st, name))

