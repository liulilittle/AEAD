#!/usr/bin/env python3
# SP288: FIELD misses multi-field lines.  Does the real tree have any?
# Scan all struct bodies for lines with a field pattern followed by a comma
# and another identifier (not a comment).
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
# A multi-field line: a field-ish token, then a comma, then another name.
MULTI = re.compile(r'^[ \t]*(?:AEAD_ALIGN\([^)]*\)\s*)?(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*\s+\*?\s*[A-Za-z_][A-Za-z0-9_]*\s*(\[[^\]]*\])?\s*,\s*[A-Za-z_]')
found = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(text):
        body = m.group(2)
        for ln, line in enumerate(body.splitlines()):
            if MULTI.match(line):
                found.append((fn, m.group(3), ln, line.strip()[:70]))
print('=== multi-field lines in structs: %d ===' % len(found))
for fn, st, ln, s in found[:20]:
    print('  %-22s %-28s %-4d %s' % (fn, st, ln, s))

