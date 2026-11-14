#!/usr/bin/env python3
# SP282: does FIELD miss any field shapes in the real headers?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
FIELD = re.compile(
    r'^[ \t]*(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

missed = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    t = re.sub(r'/\*.*?\*/', '', t, flags=re.S)
    for m in STRUCT.finditer(t):
        body = m.group(2)
        lines = body.splitlines()
        for line in lines:
            s = line.strip()
            if not s or s.startswith(('/*', '*', '//')):
                continue
            # A field line ends with ';' and is not a nested struct/enum.
            if s.endswith(';') and not s.startswith(('struct', 'enum', 'union')):
                if not FIELD.match(line):
                    missed.append((fn, m.group(3), s[:70]))

print('field-like lines NOT matched by FIELD: %d' % len(missed))
for fn, st, s in missed[:20]:
    print('  %s :: %s :: %s' % (fn, st, s))

