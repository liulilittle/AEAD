#!/usr/bin/env python3
# SP288: the match END can be past the last line (trailing \n).  Guard it.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
FIELD = re.compile(
    r'^[ \t]*(?:AEAD_ALIGN\([^)]*\)\s*)?'
    r'(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)
bad = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(text):
        body = m.group(2)
        lines = body.splitlines()
        for mm in FIELD.finditer(body):
            start = body.count('\n', 0, mm.start())
            end = body.count('\n', 0, mm.end())
            name = mm.group('name')
            start_line = lines[start] if start < len(lines) else ''
            end_line = lines[end] if end < len(lines) else ''
            if name not in start_line and name not in end_line:
                bad.append((fn, m.group(3), start, name, start_line.strip()[:50]))
print('=== matches whose name is not on the start/end line: %d ===' % len(bad))
for fn, st, ln, name, s in bad[:10]:
    print('  %-22s %-28s %-4d %s :: %s' % (fn, st, ln, name, s))

